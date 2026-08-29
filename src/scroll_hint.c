/*
 * warpd - A modal keyboard-driven pointing system.
 *
 * Scroll Hint selects an AT-SPI scrollable region, temporarily routes wheel
 * events through that region, and restores the pointer to its original place.
 */

#include "warpd.h"
#include "smart_hint/hint_filter.h"
#include "smart_hint/hint_input_handler.h"
#include "smart_hint/hint_label_generator.h"
#include "smart_hint/hint_renderer.h"
#include "smart_hint/hint_state.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

static void pause_for_message(void)
{
#ifdef _WIN32
	Sleep(600);
#else
	usleep(600000);
#endif
}

static void get_hint_size(screen_t scr, int *w, int *h)
{
	int sw, sh;

	platform->screen_get_dimensions(scr, &sw, &sh);
	if (sw < sh) {
		int tmp = sw;
		sw = sh;
		sh = tmp;
	}

	*w = (sw * config_get_int("hint_size")) / 1000;
	*h = (sh * config_get_int("hint_size")) / 1000;
	if (*w < 1)
		*w = 1;
	if (*h < 1)
		*h = 1;
}

static int hint_position_compare(const void *left, const void *right)
{
	const struct hint *a = left;
	const struct hint *b = right;
	int ay = a->y + a->h / 2;
	int by = b->y + b->h / 2;

	if (ay != by)
		return ay < by ? -1 : 1;
	if (a->x != b->x)
		return a->x < b->x ? -1 : 1;
	return a->original_index - b->original_index;
}

static int clipped_region(
	const struct ui_element *element,
	screen_t scr,
	int *x, int *y, int *w, int *h)
{
	int sx = 0;
	int sy = 0;
	int sw;
	int sh;
	int left;
	int top;
	int right;
	int bottom;

	platform->screen_get_dimensions(scr, &sw, &sh);
	if (platform->screen_get_offset)
		platform->screen_get_offset(scr, &sx, &sy);

	left = element->x > sx ? element->x : sx;
	top = element->y > sy ? element->y : sy;
	right = MIN(element->x + element->w, sx + sw);
	bottom = MIN(element->y + element->h, sy + sh);
	if (right <= left || bottom <= top)
		return 0;

	*x = left - sx;
	*y = top - sy;
	*w = right - left;
	*h = bottom - top;
	return 1;
}

static screen_t choose_region_screen(
	const struct ui_detection_result *result,
	screen_t fallback)
{
	screen_t screens[MAX_SCREENS];
	screen_t best = fallback;
	size_t count = 0;
	int64_t best_area = -1;

	platform->screen_list(screens, &count);
	for (size_t i = 0; i < count; i++) {
		int64_t area = 0;

		for (size_t j = 0; j < result->count; j++) {
			int x, y, w, h;

			if (clipped_region(&result->elements[j], screens[i],
			                   &x, &y, &w, &h))
				area += (int64_t)w * h;
		}

		if (area > 0 && area > best_area) {
			best_area = area;
			best = screens[i];
		}
	}

	return best;
}

static struct hint *build_region_hints(
	const struct ui_detection_result *result,
	screen_t scr,
	size_t *out_count)
{
	struct hint *hints;
	int hint_w;
	int hint_h;
	int sw;
	int sh;
	size_t count = 0;

	*out_count = 0;
	if (!result || result->error != 0 || result->count == 0)
		return NULL;

	hints = calloc(result->count, sizeof(*hints));
	if (!hints)
		return NULL;

	get_hint_size(scr, &hint_w, &hint_h);
	platform->screen_get_dimensions(scr, &sw, &sh);
	hint_w = MIN(hint_w, sw);
	hint_h = MIN(hint_h, sh);

	for (size_t i = 0; i < result->count; i++) {
		int x, y, w, h;
		int center_x;
		int center_y;

		if (!clipped_region(&result->elements[i], scr, &x, &y, &w, &h))
			continue;
		center_x = x + w / 2;
		center_y = y + h / 2;

		hints[count].x = MIN(center_x - hint_w / 2, sw - hint_w);
		hints[count].y = MIN(center_y - hint_h / 2, sh - hint_h);
		if (hints[count].x < 0)
			hints[count].x = 0;
		if (hints[count].y < 0)
			hints[count].y = 0;
		hints[count].w = hint_w;
		hints[count].h = hint_h;
		hints[count].element_name = result->elements[i].name;
		hints[count].original_index = (int)i;
		count++;
	}

	if (count == 0) {
		free(hints);
		return NULL;
	}

	qsort(hints, count, sizeof(*hints), hint_position_compare);
	hint_label_generate_alphabetic(hints, count);
	*out_count = count;
	return hints;
}

static int select_region(screen_t scr, struct hint *hints, size_t count)
{
	hint_state_t *state;
	int selected_index = -1;
	const char *keys[] = {
		"exit",
		"hint_undo",
		"hint_undo_all",
		"smart_hint_select",
	};

	if (count == 1)
		return hints[0].original_index;

	state = hint_state_create(
	    hints, count, HINT_MODE_ALPHABETIC, 1, scr);
	if (!state)
		return -1;

	config_input_whitelist(keys, sizeof(keys) / sizeof(keys[0]));
	hint_filter_apply(state);
	hint_renderer_draw_state(state);

	while (1) {
		struct input_event *ev = platform->input_next_event(0);
		hint_command_t command;
		struct hint *selected = NULL;

		if (!ev || !ev->pressed)
			continue;
		command = hint_input_parse(ev, state);

		if (command.type == HINT_CMD_FILTER_CHAR) {
			if (!hint_state_append_filter(
			        state, command.filter_char, command.is_letter))
				continue;
			if (hint_filter_apply(state) == -1)
				continue;
			hint_renderer_draw_state(state);
			if (state->nr_matched == 1) {
				selected_index = state->matched[0].original_index;
				break;
			}
			continue;
		}

		if (hint_input_execute(command, state, &selected)) {
			if (selected)
				selected_index = selected->original_index;
			break;
		}

		if (command.type == HINT_CMD_UNDO ||
		    command.type == HINT_CMD_UNDO_ALL) {
			hint_filter_apply(state);
			hint_renderer_draw_state(state);
		}
	}

	hint_renderer_clear(scr);
	hint_renderer_commit();
	hint_state_destroy(state);
	return selected_index;
}

static int scroll_direction(struct input_event *ev)
{
	if (config_input_match(ev, "scroll_hint_up"))
		return SCROLL_UP;
	if (config_input_match(ev, "scroll_hint_down"))
		return SCROLL_DOWN;
	if (config_input_match(ev, "scroll_hint_left"))
		return SCROLL_LEFT;
	if (config_input_match(ev, "scroll_hint_right"))
		return SCROLL_RIGHT;
	return 0;
}

static void scroll_selected_region(
	screen_t target_scr,
	int target_x,
	int target_y,
	screen_t original_scr,
	int original_x,
	int original_y)
{
	const char *keys[] = {
		"exit",
		"scroll_hint_up",
		"scroll_hint_down",
		"scroll_hint_left",
		"scroll_hint_right",
	};
	int pointer_at_target = 0;
	int active_direction = 0;

	config_input_whitelist(keys, sizeof(keys) / sizeof(keys[0]));
	scroll_stop();

	while (1) {
		struct input_event *ev = platform->input_next_event(10);
		int direction;

		if (pointer_at_target)
			scroll_tick();
		if (!ev)
			continue;

		direction = scroll_direction(ev);
		if (direction) {
			if (ev->pressed) {
				if (!pointer_at_target) {
					platform->mouse_move(
					    target_scr, target_x, target_y);
					pointer_at_target = 1;
				}

				/* A tap must always emit at least one wheel event. */
				platform->scroll(direction);
				scroll_stop();
				scroll_accelerate(direction);
				active_direction = direction;
			} else if (direction == active_direction) {
				scroll_stop();
				platform->mouse_move(
				    original_scr, original_x, original_y);
				pointer_at_target = 0;
				active_direction = 0;
			}
			continue;
		}

		if (ev->pressed && config_input_match(ev, "exit"))
			break;
	}

	scroll_stop();
	platform->mouse_move(original_scr, original_x, original_y);
}

int scroll_hint_mode(void)
{
	struct ui_detection_result *result = NULL;
	struct hint *hints = NULL;
	screen_t original_scr;
	screen_t region_scr;
	int original_x;
	int original_y;
	int target_x = 0;
	int target_y = 0;
	int selected_index = -1;
	size_t hint_count = 0;
	int rc = -1;

	if (!platform->detect_scrollable_elements || !platform->free_ui_elements) {
		fprintf(stderr, "Scroll hint mode is not supported on this platform\n");
		return -1;
	}

	platform->mouse_get_position(&original_scr, &original_x, &original_y);
	region_scr = original_scr;
	platform->mouse_hide();
	platform->input_grab_keyboard();
	show_message(original_scr, "Detect scroll", 24);

	result = platform->detect_scrollable_elements();
	platform->screen_clear(original_scr);
	platform->commit();

	if (!result || result->error != 0 || result->count == 0) {
		if (result)
			fprintf(stderr, "Scroll detection error: %s\n", result->error_msg);
		else
			fprintf(stderr, "Scroll detection failed\n");
		show_message(original_scr, "No scroll area", 24);
		pause_for_message();
		goto cleanup;
	}

	region_scr = choose_region_screen(result, original_scr);
	hints = build_region_hints(result, region_scr, &hint_count);
	if (!hints || hint_count == 0) {
		show_message(original_scr, "No scroll area", 24);
		pause_for_message();
		goto cleanup;
	}

	selected_index = select_region(region_scr, hints, hint_count);
	if (selected_index < 0 || (size_t)selected_index >= result->count)
		goto cleanup;

	{
		int x, y, w, h;

		if (!clipped_region(
		        &result->elements[selected_index], region_scr,
		        &x, &y, &w, &h))
			goto cleanup;
		target_x = x + w / 2;
		target_y = y + h / 2;
	}

	platform->screen_clear(region_scr);
	platform->commit();
	scroll_selected_region(
	    region_scr, target_x, target_y,
	    original_scr, original_x, original_y);
	rc = 0;

cleanup:
	scroll_stop();
	platform->mouse_move(original_scr, original_x, original_y);
	platform->screen_clear(region_scr);
	if (region_scr != original_scr)
		platform->screen_clear(original_scr);
	platform->input_ungrab_keyboard();
	platform->mouse_show();
	platform->commit();
	free(hints);
	if (result)
		platform->free_ui_elements(result);
	return rc;
}
