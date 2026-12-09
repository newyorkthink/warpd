/*
 * warpd - A modal keyboard-driven pointing system.
 *
 * Smart Hint - Rendering Module Implementation
 */

#include "hint_renderer.h"
#include "../warpd.h"
#include <stdio.h>
#include <string.h>

extern struct platform *platform;

void hint_renderer_clear(screen_t scr)
{
	if (!scr || !platform) {
		return;
	}

	platform->screen_clear(scr);
}

void hint_renderer_draw(screen_t scr, struct hint *hints, size_t count)
{
	if (!scr || !hints || count == 0 || !platform) {
		return;
	}

	platform->hint_draw(scr, hints, count);
}

void hint_renderer_commit(void)
{
	if (!platform) {
		return;
	}

	platform->commit();
}

void hint_renderer_draw_state(hint_state_t *state)
{
	if (!state) {
		return;
	}

	hint_renderer_clear(state->screen);

	if (state->nr_matched > 0) {
		static struct hint draw_buf[MAX_HINTS];
		size_t count = state->nr_matched;
		if (count > MAX_HINTS)
			count = MAX_HINTS;

		memcpy(draw_buf, state->matched, count * sizeof(struct hint));

		if (count < MAX_HINTS && platform && state->screen) {
			struct hint badge;
			memset(&badge, 0, sizeof(badge));

			const char *eng = state->is_opencv_result ? "OpenCV" : "AT-SPI";
			const char *eng_short = state->is_opencv_result ? "O" : "A";
			if (state->text_filter[0] && state->num_filter[0]) {
				snprintf(badge.label, sizeof(badge.label), "%.1s:%.8s#%.4s",
				         eng_short, state->text_filter, state->num_filter);
			} else if (state->text_filter[0]) {
				snprintf(badge.label, sizeof(badge.label), "%.1s:%.13s",
				         eng_short, state->text_filter);
			} else if (state->num_filter[0]) {
				snprintf(badge.label, sizeof(badge.label), "%.1s:#%.12s",
				         eng_short, state->num_filter);
			} else {
				snprintf(badge.label, sizeof(badge.label), "%.15s", eng);
			}

			int sw = 0, sh = 0;
			platform->screen_get_dimensions(state->screen, &sw, &sh);
			int bh = (sh > 0) ? (sh * config_get_int("hint_size")) / 1000 : 20;
			if (bh < 18)
				bh = 18;
			int len = (int)strlen(badge.label);
			int bw = (len * bh * 6) / 10 + 14;
			if (bw < bh * 2)
				bw = bh * 2;

			badge.x = 12;
			badge.y = 12;
			badge.w = bw;
			badge.h = bh;
			badge.highlighted = 1;
			draw_buf[count++] = badge;
		}

		hint_renderer_draw(state->screen, draw_buf, count);
	}

	hint_renderer_commit();
}
