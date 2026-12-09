#include "platform.h"
#include "warpd.h"
#include "smart_hint/hint_state.h"
#include "smart_hint/hint_filter.h"
#include "smart_hint/hint_label_generator.h"
#include "smart_hint/hint_sorter.h"
#include "smart_hint/hint_renderer.h"
#include "smart_hint/hint_input_handler.h"
#include "smart_hint/detector_thread.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

/* Last selected hint (for external use) */
char s_last_selected_hint[32] = {0};

/**
 * Get hint size based on screen dimensions
 */
static void get_hint_size(screen_t scr, int *w, int *h)
{
	int sw, sh;

	platform->screen_get_dimensions(scr, &sw, &sh);

	/* Normalize to landscape orientation for consistent sizing */
	if (sw < sh) {
		int tmp = sw;
		sw = sh;
		sh = tmp;
	}

	*w = (sw * config_get_int("hint_size")) / 1000;
	*h = (sh * config_get_int("hint_size")) / 1000;
}

/**
 * Convert detected UI elements to hint structures
 * 
 * Note: UI elements have absolute screen coordinates, but hints need
 * screen-relative coordinates for proper rendering and mouse movement.
 * The screen_x and screen_y parameters are the screen's origin in
 * virtual screen space.
 */
static struct hint *convert_elements_to_hints(struct ui_detection_result *result,
                                                int hint_w, int hint_h,
                                                int screen_x, int screen_y,
                                                int screen_w, int screen_h,
                                                size_t *out_count,
                                                int *out_is_opencv)
{
	if (!result || result->error != 0 || result->count == 0) {
		*out_count = 0;
		*out_is_opencv = 0;
		return NULL;
	}

	struct hint *hints = calloc(result->count, sizeof(struct hint));
	if (!hints) {
		*out_count = 0;
		*out_is_opencv = 0;
		return NULL;
	}

	const char *mode = config_get("smart_hint_mode");
	int is_numeric_mode = strcmp(mode, "numeric") == 0;

	/* Check if this is an OpenCV result (all elements have no names) */
	int all_no_names = 1;
	for (size_t i = 0; i < result->count; i++) {
		if (result->elements[i].name != NULL) {
			all_no_names = 0;
			break;
		}
	}
	*out_is_opencv = all_no_names;

	/* Convert UI elements to hints */
	size_t valid_count = 0;
	for (size_t i = 0; i < result->count; i++) {
		struct ui_element *element = &result->elements[i];

		/* Convert absolute coordinates to screen-relative coordinates */
		int rel_x = element->x - screen_x;
		int rel_y = element->y - screen_y;
		int elem_w = element->w > 0 ? element->w : hint_w;
		int elem_h = element->h > 0 ? element->h : hint_h;

		/* Skip elements completely outside the current screen bounds */
		if (rel_x + elem_w <= 0 || rel_y + elem_h <= 0 ||
		    rel_x >= screen_w || rel_y >= screen_h) {
			continue;
		}

		/* Compute visible clipped bounds and target the element center */
		int vis_left = rel_x < 0 ? 0 : rel_x;
		int vis_top = rel_y < 0 ? 0 : rel_y;
		int vis_right = (rel_x + elem_w) > screen_w ? screen_w : (rel_x + elem_w);
		int vis_bottom = (rel_y + elem_h) > screen_h ? screen_h : (rel_y + elem_h);
		int target_x = (vis_left + vis_right) / 2;
		int target_y = (vis_top + vis_bottom) / 2;

		/* Clamp hint label box inside screen bounds */
		int label_x = vis_left;
		int label_y = vis_top;
		if (label_x + hint_w > screen_w)
			label_x = screen_w - hint_w;
		if (label_y + hint_h > screen_h)
			label_y = screen_h - hint_h;
		if (label_x < 0)
			label_x = 0;
		if (label_y < 0)
			label_y = 0;

		hints[valid_count].x = label_x;
		hints[valid_count].y = label_y;
		hints[valid_count].w = hint_w;
		hints[valid_count].h = hint_h;
		hints[valid_count].target_x = target_x;
		hints[valid_count].target_y = target_y;
		hints[valid_count].has_target = 1;
		hints[valid_count].original_index = i;
		hints[valid_count].highlighted = 0;

		if (element->name) {
			hints[valid_count].element_name = strdup(element->name);
		} else if (element->role) {
			hints[valid_count].element_name = strdup(element->role);
		} else {
			hints[valid_count].element_name = NULL;
		}
		valid_count++;
	}

	/* Generate labels based on mode */
	if (is_numeric_mode) {
		hint_label_generate_numeric(hints, valid_count);
		fprintf(stderr, "DEBUG: Created %zu hints in numeric mode%s (screen offset: %d,%d):\n",
			valid_count, all_no_names ? " (OpenCV - text filtering disabled)" : "",
			screen_x, screen_y);
		for (size_t i = 0; i < valid_count && i < 10; i++) {
			fprintf(stderr, "  Hint %zu: label='%s' name='%s' pos=(%d,%d)\n",
				i, hints[i].label,
				hints[i].element_name ? hints[i].element_name : "(null)",
				hints[i].x, hints[i].y);
		}
		if (valid_count > 10) {
			fprintf(stderr, "  ... and %zu more hints\n", valid_count - 10);
		}
	} else {
		hint_label_generate_alphabetic(hints, valid_count);
	}

	*out_count = valid_count;

	return hints;
}

/**
 * Move mouse to hint position
 */
static void get_hint_target_point(const struct hint *h, int *out_x, int *out_y)
{
	*out_x = h->has_target ? h->target_x : (h->x + h->w / 2);
	*out_y = h->has_target ? h->target_y : (h->y + h->h / 2);
}

static void sleep_ms(int ms)
{
#ifdef _WIN32
	Sleep((DWORD)ms);
#else
	usleep((useconds_t)ms * 1000);
#endif
}

static void navigate_to_hint(struct hint *h, screen_t scr)
{
	if (!h) {
		return;
	}

	hint_renderer_clear(scr);

	int nx, ny;
	get_hint_target_point(h, &nx, &ny);

	platform->mouse_move(scr, nx + 1, ny + 1);
	platform->mouse_move(scr, nx, ny);
}

static void perform_smooth_drag(screen_t scr, const struct hint *start, const struct hint *end)
{
	if (!start || !end)
		return;

	int sx, sy, ex, ey;
	get_hint_target_point(start, &sx, &sy);
	get_hint_target_point(end, &ex, &ey);

	platform->mouse_move(scr, sx + 1, sy + 1);
	platform->mouse_move(scr, sx, sy);

	if (sx == ex && sy == ey)
		return;

	int drag_btn = config_get_int("drag_button");
	if (drag_btn <= 0)
		drag_btn = 1;

	sleep_ms(20);
	platform->mouse_down(drag_btn);
	sleep_ms(40);

	const int steps = 12;
	for (int i = 1; i <= steps; i++) {
		int cx = sx + ((ex - sx) * i) / steps;
		int cy = sy + ((ey - sy) * i) / steps;
		platform->mouse_move(scr, cx, cy);
		sleep_ms(12);
	}

	sleep_ms(60);
	platform->mouse_up(drag_btn);
}

/**
 * Interactive hint selection loop
 */
enum {
	HINT_LOOP_CANCEL = -1,
	HINT_LOOP_MOVE = 0,
	HINT_LOOP_LEFT_CLICK = 1,
	HINT_LOOP_RIGHT_CLICK = 2,
	HINT_LOOP_CLICK_REHINT = 3,
	HINT_LOOP_MIDDLE_CLICK = 6,
	HINT_LOOP_DOUBLE_CLICK = 7,
	HINT_LOOP_TRIPLE_CLICK = 8,
	HINT_LOOP_DRAG = 9,
	HINT_LOOP_TOGGLE_ENGINE = 4,
	HINT_LOOP_REFRESH = 5,
};

static void record_last_selected_hint(struct hint *h, hint_mode_type_t hint_mode, const hint_state_t *state)
{
	if (hint_mode == HINT_MODE_NUMERIC) {
		snprintf(s_last_selected_hint, sizeof(s_last_selected_hint),
		         "%d", h->original_index + 1);
	} else {
		strncpy(s_last_selected_hint, state->num_filter,
		        sizeof(s_last_selected_hint) - 1);
		s_last_selected_hint[sizeof(s_last_selected_hint) - 1] = '\0';
	}
}

int smart_hint_suppress_click = 0;

static int wait_mods_release(uint8_t mods)
{
	if (!mods)
		return 1;

	for (int i = 0; i < 100; i++) {
		struct input_event *ev = platform->input_next_event(20);
		if (!ev)
			continue;
		if (ev->pressed && config_input_match(ev, "exit"))
			return 0;
		if (!ev->pressed && ev->mods == 0)
			return 1;
	}

	return 0;
}

static int hint_selection_loop(screen_t scr, struct hint *hints, size_t nr_hints, int is_opencv)
{
	if (nr_hints == 0) {
		fprintf(stderr, "No hints available\n");
		return HINT_LOOP_CANCEL;
	}

	/* Determine mode */
	const char *mode = config_get("smart_hint_mode");
	hint_mode_type_t hint_mode = (strcmp(mode, "numeric") == 0) ?
	                              HINT_MODE_NUMERIC : HINT_MODE_ALPHABETIC;
	int auto_click = config_get_int("smart_hint_auto_click");

	/* Create state */
	hint_state_t *state = hint_state_create(hints, nr_hints, hint_mode, is_opencv, scr);
	if (!state) {
		fprintf(stderr, "Failed to create hint state\n");
		return HINT_LOOP_CANCEL;
	}

	/* Apply initial filter (shows all hints) */
	hint_filter_apply(state);
	hint_renderer_draw_state(state);

	int rc = HINT_LOOP_MOVE;
	int last_input_was_letter = 0;
	struct hint selected_copy = {0};
	int has_selected_copy = 0;
	struct hint drag_start_copy = {0};
	int has_drag_start = 0;
	uint8_t action_mods = 0;

	/* Setup input */
	platform->input_grab_keyboard();
	platform->mouse_hide();

	const char *keys[] = {
		"exit",
		"smart_hint_select",
		"smart_hint_left_click",
		"smart_hint_right_click",
		"smart_hint_click_rehint",
		"smart_hint_middle_click",
		"smart_hint_double_click",
		"smart_hint_triple_click",
		"smart_hint_drag",
		"smart_hint_next",
		"smart_hint_prev",
		"smart_hint_toggle_engine",
		"smart_hint_refresh",
		"hint_undo_all",
		"hint_undo",
	};
	config_input_whitelist(keys, sizeof keys / sizeof keys[0]);

	/* Main input loop */
	while (1) {
		struct input_event *ev = platform->input_next_event(0);

		if (!ev->pressed)
			continue;

		/* Parse input to command */
		hint_command_t cmd = hint_input_parse(ev, state);

		/* Handle special case: filter character input */
		if (cmd.type == HINT_CMD_FILTER_CHAR) {
			int append_success = hint_state_append_filter(state, cmd.filter_char, cmd.is_letter);
			if (!append_success)
				continue;
			last_input_was_letter = cmd.is_letter;

			int filter_result = hint_filter_apply(state);
			if (filter_result == -1)
				continue;

			if (filter_result == 1) {
				hint_state_reset_num_filter(state);
				fprintf(stderr, "DEBUG: Labels regenerated, cleared num_buf\n");
			}

			hint_renderer_draw_state(state);

			/* Auto-select if single match (but not during text filtering in numeric mode) */
			if (state->nr_matched == 1 &&
			    !(hint_mode == HINT_MODE_NUMERIC && last_input_was_letter)) {
				selected_copy = state->matched[0];
				has_selected_copy = 1;
				action_mods = cmd.mods;
				record_last_selected_hint(&state->matched[0], hint_mode, state);
				if (has_drag_start)
					rc = HINT_LOOP_DRAG;
				else
					rc = auto_click ? HINT_LOOP_LEFT_CLICK : HINT_LOOP_MOVE;
				break;
			}

			continue;
		}

		/* Undo with empty filters while picking drag target cancels drag-start selection */
		if (has_drag_start &&
		    (cmd.type == HINT_CMD_UNDO || cmd.type == HINT_CMD_UNDO_ALL) &&
		    !hint_state_has_filters(state)) {
			has_drag_start = 0;
			state->drag_picking_target = 0;
			hint_renderer_draw_state(state);
			continue;
		}

		/* Execute command */
		struct hint *selected = NULL;
		int should_exit = hint_input_execute(cmd, state, &selected);

		if (should_exit) {
			if (cmd.type == HINT_CMD_TOGGLE_ENGINE) {
				rc = HINT_LOOP_TOGGLE_ENGINE;
			} else if (cmd.type == HINT_CMD_REFRESH) {
				rc = HINT_LOOP_REFRESH;
			} else if (selected) {
				if (cmd.type == HINT_CMD_DRAG && !has_drag_start) {
					drag_start_copy = *selected;
					has_drag_start = 1;
					state->drag_picking_target = 1;
					last_input_was_letter = 0;
					hint_state_reset_filters(state);
					hint_filter_apply(state);
					hint_renderer_draw_state(state);
					continue;
				}

				if (has_drag_start &&
				    cmd.type != HINT_CMD_DRAG &&
				    cmd.type != HINT_CMD_LEFT_CLICK &&
				    cmd.type != HINT_CMD_SELECT) {
					continue;
				}

				selected_copy = *selected;
				has_selected_copy = 1;
				action_mods = cmd.mods;
				record_last_selected_hint(selected, hint_mode, state);

				if (has_drag_start)
					rc = HINT_LOOP_DRAG;
				else if (cmd.type == HINT_CMD_LEFT_CLICK)
					rc = HINT_LOOP_LEFT_CLICK;
				else if (cmd.type == HINT_CMD_RIGHT_CLICK)
					rc = HINT_LOOP_RIGHT_CLICK;
				else if (cmd.type == HINT_CMD_CLICK_REHINT)
					rc = HINT_LOOP_CLICK_REHINT;
				else if (cmd.type == HINT_CMD_MIDDLE_CLICK)
					rc = HINT_LOOP_MIDDLE_CLICK;
				else if (cmd.type == HINT_CMD_DOUBLE_CLICK)
					rc = HINT_LOOP_DOUBLE_CLICK;
				else if (cmd.type == HINT_CMD_TRIPLE_CLICK)
					rc = HINT_LOOP_TRIPLE_CLICK;
				else
					rc = HINT_LOOP_MOVE;
			} else {
				rc = HINT_LOOP_CANCEL;
			}
			break;
		}

		/* Re-render after highlight navigation */
		if (cmd.type == HINT_CMD_NEXT || cmd.type == HINT_CMD_PREV) {
			hint_renderer_draw_state(state);
			continue;
		}

		/* Re-filter and render after undo operations */
		if (cmd.type == HINT_CMD_UNDO || cmd.type == HINT_CMD_UNDO_ALL) {
			hint_filter_apply(state);
			hint_renderer_draw_state(state);

			if (!has_drag_start &&
			    state->nr_matched == 1 &&
			    !(hint_mode == HINT_MODE_NUMERIC && last_input_was_letter)) {
				selected_copy = state->matched[0];
				has_selected_copy = 1;
				action_mods = cmd.mods;
				record_last_selected_hint(&state->matched[0], hint_mode, state);
				rc = auto_click ? HINT_LOOP_LEFT_CLICK : HINT_LOOP_MOVE;
				break;
			}
		}
	}

	int allow_click = 1;
	if (rc == HINT_LOOP_LEFT_CLICK || rc == HINT_LOOP_RIGHT_CLICK ||
	    rc == HINT_LOOP_MIDDLE_CLICK || rc == HINT_LOOP_DOUBLE_CLICK ||
	    rc == HINT_LOOP_TRIPLE_CLICK || rc == HINT_LOOP_DRAG ||
	    rc == HINT_LOOP_CLICK_REHINT) {
		allow_click = wait_mods_release(action_mods);
		if (!allow_click) {
			smart_hint_suppress_click = 1;
			rc = HINT_LOOP_MOVE;
		}
	}

	/* Cleanup overlay and release keyboard before sending synthetic mouse click */
	platform->input_ungrab_keyboard();
	hint_renderer_clear(scr);
	platform->mouse_show();
	platform->commit();

	if (has_selected_copy && rc == HINT_LOOP_DRAG && has_drag_start && allow_click) {
		hint_renderer_clear(scr);
		perform_smooth_drag(scr, &drag_start_copy, &selected_copy);
		smart_hint_suppress_click = 1;
	} else if (has_selected_copy) {
		navigate_to_hint(&selected_copy, scr);
		if (allow_click && (rc == HINT_LOOP_LEFT_CLICK || rc == HINT_LOOP_CLICK_REHINT)) {
#ifdef _WIN32
			Sleep(10);
#else
			usleep(10000);
#endif
			platform->mouse_down(1);
			platform->mouse_up(1);
			smart_hint_suppress_click = 1;
		} else if (allow_click && rc == HINT_LOOP_RIGHT_CLICK) {
#ifdef _WIN32
			Sleep(10);
#else
			usleep(10000);
#endif
			platform->mouse_down(3);
			platform->mouse_up(3);
			smart_hint_suppress_click = 1;
		} else if (allow_click && rc == HINT_LOOP_MIDDLE_CLICK) {
#ifdef _WIN32
			Sleep(10);
#else
			usleep(10000);
#endif
			platform->mouse_down(2);
			platform->mouse_up(2);
			smart_hint_suppress_click = 1;
		} else if (allow_click && rc == HINT_LOOP_DOUBLE_CLICK) {
			sleep_ms(10);
			platform->mouse_down(1);
			platform->mouse_up(1);
			sleep_ms(40);
			platform->mouse_down(1);
			platform->mouse_up(1);
			smart_hint_suppress_click = 1;
		} else if (allow_click && rc == HINT_LOOP_TRIPLE_CLICK) {
			sleep_ms(10);
			platform->mouse_down(1);
			platform->mouse_up(1);
			sleep_ms(40);
			platform->mouse_down(1);
			platform->mouse_up(1);
			sleep_ms(40);
			platform->mouse_down(1);
			platform->mouse_up(1);
			smart_hint_suppress_click = 1;
		}
	}

	hint_state_destroy(state);

	return rc;
}

/**
 * Main smart hint mode entry point
 */
int smart_hint_mode(void)
{
	/* Check if platform supports UI element detection */
	if (!platform->detect_ui_elements) {
		fprintf(stderr, "Smart hint mode not supported on this platform\n");
		smart_hint_suppress_click = 1;
		return -1;
	}

	smart_hint_suppress_click = 0;
	int detector_mode = 0; /* 0 = Auto (AT-SPI -> OpenCV), 1 = OpenCV */
	if (platform->set_ui_detector_mode)
		platform->set_ui_detector_mode(detector_mode);

	int final_rc = 0;

	while (1) {
		/* Get current screen info */
		screen_t scr;
		platform->mouse_get_position(&scr, NULL, NULL);

		int hint_w, hint_h;
		get_hint_size(scr, &hint_w, &hint_h);

		const char *detect_msg = (detector_mode == 1) ? "Detecting (OpenCV)..." : "Detecting...";

		platform->mouse_hide();
		show_message(scr, detect_msg, hint_h);

		int mx, my;
		platform->mouse_get_position(&scr, &mx, &my);
		draw_loading_cursor(scr, mx, my);
		platform->commit();

		/* Lock keyboard during detection */
		platform->input_grab_keyboard();

		detector_thread_t *thread = detector_thread_create();
		if (!thread) {
			fprintf(stderr, "Failed to create detection thread\n");
			platform->input_ungrab_keyboard();
			platform->mouse_show();
			final_rc = -1;
			break;
		}

		if (detector_thread_start(thread) != 0) {
			fprintf(stderr, "Failed to start detection thread\n");
			detector_thread_destroy(thread);
			platform->input_ungrab_keyboard();
			platform->mouse_show();
			final_rc = -1;
			break;
		}

		const char *loading_cursor_path = config_get("cursor_image_loading");
		int animate_loading = (loading_cursor_path && loading_cursor_path[0] != '\0');

		while (!detector_thread_is_done(thread)) {
			if (animate_loading) {
				platform->mouse_get_position(&scr, &mx, &my);
				show_message(scr, detect_msg, hint_h);
				draw_loading_cursor(scr, mx, my);
				platform->commit();
			}

#ifdef _WIN32
			Sleep(16);
#else
			usleep(16000);
#endif
		}

		struct ui_detection_result *result = detector_thread_join(thread);

		platform->input_ungrab_keyboard();
		platform->screen_clear(scr);
		platform->commit();
		platform->mouse_show();

		if (!result) {
			fprintf(stderr, "Failed to detect UI elements\n");
			final_rc = -1;
			break;
		}

		if (result->error != 0) {
			fprintf(stderr, "Detection error: %s\n", result->error_msg);
			platform->free_ui_elements(result);
			final_rc = -1;
			break;
		}

		int screen_x = 0, screen_y = 0;
		int screen_w, screen_h;
		if (platform->screen_get_offset)
			platform->screen_get_offset(scr, &screen_x, &screen_y);
		platform->screen_get_dimensions(scr, &screen_w, &screen_h);

		size_t hint_count = 0;
		int is_opencv = 0;
		struct hint *hint_array = convert_elements_to_hints(result, hint_w, hint_h,
		                                                      screen_x, screen_y,
		                                                      screen_w, screen_h,
		                                                      &hint_count, &is_opencv);

		platform->free_ui_elements(result);

		if (!hint_array || hint_count == 0) {
			fprintf(stderr, "No interactive elements found\n");
			show_message(scr, "No elements found", hint_h);

#ifdef _WIN32
			Sleep(1000);
#else
			usleep(1000000);
#endif

			platform->screen_clear(scr);
			platform->commit();

			if (hint_array)
				free(hint_array);
			final_rc = -1;
			break;
		}

		int rc = hint_selection_loop(scr, hint_array, hint_count, is_opencv);

		for (size_t i = 0; i < hint_count; i++) {
			if (hint_array[i].element_name)
				free(hint_array[i].element_name);
		}
		free(hint_array);

		if (rc == HINT_LOOP_TOGGLE_ENGINE) {
			detector_mode = (detector_mode == 1) ? 0 : 1;
			if (platform->set_ui_detector_mode)
				platform->set_ui_detector_mode(detector_mode);
			continue;
		}

		if (rc == HINT_LOOP_REFRESH) {
			continue;
		}

		if (rc == HINT_LOOP_CLICK_REHINT) {
#ifdef _WIN32
			Sleep(120);
#else
			usleep(120000);
#endif
			continue;
		}

		if (rc == HINT_LOOP_LEFT_CLICK || rc == HINT_LOOP_RIGHT_CLICK ||
		    rc == HINT_LOOP_MIDDLE_CLICK || rc == HINT_LOOP_DOUBLE_CLICK ||
		    rc == HINT_LOOP_TRIPLE_CLICK || rc == HINT_LOOP_DRAG) {
			external_shortcut_exit_requested = 1;
			final_rc = 0;
			break;
		}

		final_rc = (rc == HINT_LOOP_CANCEL) ? -1 : 0;
		break;
	}

	if (final_rc != 0)
		smart_hint_suppress_click = 1;

	if (platform->set_ui_detector_mode)
		platform->set_ui_detector_mode(0);

	return final_rc;
}

int smart_hint_debug(void)
{
	if (!platform->detect_ui_elements) {
		fprintf(stderr, "Smart hint mode not supported on this platform\n");
		return 1;
	}

	struct ui_detection_result *result = platform->detect_ui_elements();
	if (!result) {
		fprintf(stderr, "Detection returned NULL\n");
		return 1;
	}

	if (result->error != 0) {
		fprintf(stderr, "Detection error (%d): %s\n", result->error, result->error_msg);
		platform->free_ui_elements(result);
		return 1;
	}

	int is_opencv = 1;
	for (size_t i = 0; i < result->count; i++) {
		if (result->elements[i].name != NULL) {
			is_opencv = 0;
			break;
		}
	}

	printf("engine=%s count=%zu\n", is_opencv ? "opencv" : "atspi", result->count);
	for (size_t i = 0; i < result->count; i++) {
		const struct ui_element *el = &result->elements[i];
		printf("[%zu] x=%d y=%d w=%d h=%d role='%s' name='%s'\n",
		       i, el->x, el->y, el->w, el->h,
		       el->role ? el->role : "",
		       el->name ? el->name : "");
	}

	platform->free_ui_elements(result);
	return 0;
}
