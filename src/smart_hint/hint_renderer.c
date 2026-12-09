/*
 * warpd - A modal keyboard-driven pointing system.
 *
 * Smart Hint - Rendering Module Implementation
 */

#include "hint_renderer.h"
#include "../warpd.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern struct platform *platform;

static int boxes_overlap(int ax, int ay, int aw, int ah,
                         int bx, int by, int bw, int bh, int gap)
{
	return !(ax + aw + gap <= bx || bx + bw + gap <= ax ||
	         ay + ah + gap <= by || by + bh + gap <= ay);
}

static size_t count_overlaps(const struct hint *hints, size_t limit,
                             int x, int y, int w, int h, int gap)
{
	size_t hits = 0;
	for (size_t j = 0; j < limit; j++) {
		if (boxes_overlap(x, y, w, h,
		                  hints[j].x, hints[j].y, hints[j].w, hints[j].h, gap)) {
			hits++;
		}
	}
	return hits;
}

static int overlaps_any(const struct hint *hints, size_t limit,
                        int x, int y, int w, int h, int gap)
{
	return count_overlaps(hints, limit, x, y, w, h, gap) > 0;
}

/*
 * Nudge overlapping hint label boxes slightly apart for readability.
 * Click targeting uses target_x/target_y independently, so precision is unchanged.
 */
static void resolve_hint_label_overlaps(struct hint *hints, size_t count,
                                        int sw, int sh)
{
	const int gap = 2;

	if (!hints || count <= 1 || sw <= 0 || sh <= 0)
		return;

	for (size_t i = 1; i < count; i++) {
		int orig_x = hints[i].x;
		int orig_y = hints[i].y;
		int w = hints[i].w;
		int h = hints[i].h;
		int max_shift = 2 * (w + h);

		size_t hit = count;
		for (size_t j = 0; j < i; j++) {
			if (boxes_overlap(orig_x, orig_y, w, h,
			                  hints[j].x, hints[j].y, hints[j].w, hints[j].h, gap)) {
				hit = j;
				break;
			}
		}
		if (hit == count)
			continue;

		int cand[4][2] = {
			{ hints[hit].x + hints[hit].w + gap, orig_y },
			{ orig_x, hints[hit].y + hints[hit].h + gap },
			{ orig_x, hints[hit].y - h - gap },
			{ hints[hit].x - w - gap, orig_y },
		};

		for (int c = 0; c < 4; c++) {
			int cx = cand[c][0];
			int cy = cand[c][1];

			if (cx < 0 || cy < 0 || cx + w > sw || cy + h > sh)
				continue;
			if (abs(cx - orig_x) + abs(cy - orig_y) > max_shift)
				continue;
			if (!overlaps_any(hints, i, cx, cy, w, h, gap)) {
				hints[i].x = cx;
				hints[i].y = cy;
				break;
			}
		}
	}
}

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

		int sw = 0, sh = 0;
		if (platform && state->screen) {
			platform->screen_get_dimensions(state->screen, &sw, &sh);
			resolve_hint_label_overlaps(draw_buf, count, sw, sh);
		}

		if (count < MAX_HINTS && platform && state->screen) {
			struct hint badge;
			memset(&badge, 0, sizeof(badge));

			const char *eng = state->drag_picking_target
				? "DRAG"
				: (state->is_opencv_result ? "OpenCV" : "AT-SPI");
			const char *eng_short = state->drag_picking_target
				? "D"
				: (state->is_opencv_result ? "O" : "A");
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

			int bh = (sh > 0) ? (sh * config_get_int("hint_size")) / 1000 : 20;
			if (bh < 18)
				bh = 18;
			int len = (int)strlen(badge.label);
			int bw = (len * bh * 6) / 10 + 14;
			if (bw < bh * 2)
				bw = bh * 2;

			/* Pick the first non-overlapping edge anchor (or fewest overlaps if all collide). */
			int cx = (sw > bw) ? (sw - bw) / 2 : 12;
			int rx = (sw > bw + 12) ? (sw - bw - 12) : 12;
			int lx = 12;
			int by_bot = (sh > bh + 8) ? (sh - bh - 8) : 12;
			int by_top = 8;
			int anchors[6][2] = {
				{ cx, by_bot },
				{ cx, by_top },
				{ rx, by_bot },
				{ lx, by_bot },
				{ rx, by_top },
				{ lx, by_top },
			};
			int bx = anchors[0][0];
			int by = anchors[0][1];
			if (sw > 0 && sh > 0) {
				size_t best_hits = count + 1;
				for (int a = 0; a < 6; a++) {
					size_t hits = count_overlaps(draw_buf, count,
					                             anchors[a][0], anchors[a][1],
					                             bw, bh, 2);
					if (hits < best_hits) {
						best_hits = hits;
						bx = anchors[a][0];
						by = anchors[a][1];
						if (hits == 0)
							break;
					}
				}
			}

			badge.x = bx;
			badge.y = by;
			badge.w = bw;
			badge.h = bh;
			badge.highlighted = 0;
			draw_buf[count++] = badge;
		}

		hint_renderer_draw(state->screen, draw_buf, count);
	}

	hint_renderer_commit();
}
