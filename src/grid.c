/*
 * warpd - A modal keyboard-driven pointing system.
 *
 * © 2019 Raheman Vaiya (see: LICENSE).
 */

#include "warpd.h"

#define GRID_HISTORY_MAX 64
#define GRID_LABEL_MAX 64

/* Runtime Grid geometry. */
static int grid_width;
static int grid_height;
static screen_t scr;

/*
 * Set only while Grid selection labels are rendered. The X11 hint renderer
 * uses this flag to apply the Grid-specific translucent label presentation.
 */
int grid_label_overlay_active;

/* Selection history ------------------------------------------------------- */

struct grid_state {
	int mx;
	int my;
	int width;
	int height;
};

static struct grid_state grid_history[GRID_HISTORY_MAX];
static size_t grid_history_len;

static void grid_history_reset(void)
{
	grid_history_len = 0;
}

static void grid_history_push(int mx, int my)
{
	struct grid_state *state;

	if (grid_history_len == GRID_HISTORY_MAX) {
		memmove(&grid_history[0], &grid_history[1],
			sizeof grid_history[0] * (GRID_HISTORY_MAX - 1));
		grid_history_len--;
	}

	state = &grid_history[grid_history_len++];
	state->mx = mx;
	state->my = my;
	state->width = grid_width;
	state->height = grid_height;
}

static int grid_history_pop(int *mx, int *my)
{
	struct grid_state *state;

	if (!grid_history_len)
		return 0;

	state = &grid_history[--grid_history_len];
	*mx = state->mx;
	*my = state->my;
	grid_width = state->width;
	grid_height = state->height;

	return 1;
}

/* Grid key labels --------------------------------------------------------- */

static size_t make_grid_labels(struct hint labels[GRID_LABEL_MAX],
			       int x, int y, int w, int h, int nc, int nr)
{
	char keys[64];
	char *key;
	size_t n = 0;
	int sw, sh;
	int cell_w, cell_h;
	int label_w, label_h;
	int drawn_w, drawn_h;

	if (nc <= 0 || nr <= 0)
		return 0;

	platform->screen_get_dimensions(scr, &sw, &sh);
	(void)sw;

	cell_w = w / nc;
	cell_h = h / nr;

	/*
	 * Keep the Grid key label at one fixed readable size. Do not scale the
	 * label/font down as the Grid shrinks. Hide it only when the current cell
	 * can no longer contain the complete rendered label with a small margin.
	 */
	label_h = (sh * config_get_int("hint_size")) / 1000;
	if (label_h < 10)
		return 0;

	label_w = (label_h * 3) / 2;
	if (label_w < label_h)
		label_w = label_h;

	/* Grid labels are enlarged by 4/3 in the X11 hint renderer. */
	drawn_w = (label_w * 4) / 3;
	drawn_h = (label_h * 4) / 3;
	if (cell_w < drawn_w + 8 || cell_h < drawn_h + 8)
		return 0;

	snprintf(keys, sizeof keys, "%s", config_get("grid_keys"));

	for (key = strtok(keys, " ");
	     key && n < GRID_LABEL_MAX && n < (size_t)(nc * nr);
	     key = strtok(NULL, " ")) {
		int row = (int)n / nc;
		int col = (int)n % nc;
		int cx = x + ((2 * col + 1) * w) / (2 * nc);
		int cy = y + ((2 * row + 1) * h) / (2 * nr);

		memset(&labels[n], 0, sizeof labels[n]);
		labels[n].x = cx - label_w / 2;
		labels[n].y = cy - label_h / 2;
		labels[n].w = label_w;
		labels[n].h = label_h;
		snprintf(labels[n].label, sizeof labels[n].label, "%s", key);
		n++;
	}

	return n;
}

/* Grid drawing ------------------------------------------------------------ */

static void draw_grid(screen_t scr,
		      const char *color, int sz,
		      int nc, int nr,
		      int x, int y, int w, int h)
{
	int i;

	const int ygap = (h - ((nr+1)*sz))/nr;
	const int xgap = (w - ((nc+1)*sz))/nc;

	if (xgap < 0 || ygap < 0)
		return;

	for (i = 0; i < nr+1; i++)
		platform->screen_draw_box(scr, x, y+(ygap+sz)*i, w, sz, color);

	for (i = 0; i < nc+1; i++)
		platform->screen_draw_box(scr, x+(xgap+sz)*i, y, sz, h, color);
}

static void redraw(int mx, int my, int force)
{
	const int x = mx - grid_width/2;
	const int y = my - grid_height/2;

	const int nc = config_get_int("grid_nc");
	const int nr = config_get_int("grid_nr");
	const int cursz = config_get_int("cursor_size");
	const int gsz = config_get_int("grid_size");
	const int gbsz = config_get_int("grid_border_size");
	const char *gbcol = config_get("grid_border_color");
	const char *gcol = config_get("grid_color");

	const int gh = grid_height;
	const int gw = grid_width;

	struct hint labels[GRID_LABEL_MAX];
	size_t nr_labels;
	static int omx, omy;

	/* Avoid unnecessary redraws. */
	if (!force && omx == mx && omy == my)
		return;

	omx = mx;
	omy = my;

	platform->screen_clear(scr);

	/* Draw the border. */
	draw_grid(scr, gbcol,
		  gsz+gbsz*2,
		  nc, nr,
		  x, y, gw, gh);

	/* Draw the grid. */
	draw_grid(scr, gcol,
		  gsz, nc, nr,
		  x+gbsz, y+gbsz,
		  gw-gbsz*2, gh-gbsz*2);

	platform->screen_draw_box(scr,
			x+gw/2-cursz/2, y+gh/2-cursz/2,
			cursz, cursz,
			config_get("cursor_color"));

	/* Show the actual configured selection key in the center of each cell. */
	nr_labels = make_grid_labels(labels, x, y, gw, gh, nc, nr);
	if (nr_labels) {
		grid_label_overlay_active = 1;
		platform->hint_draw(scr, labels, nr_labels);
		grid_label_overlay_active = 0;
	}

	platform->commit();
}

/* Main Grid mode ---------------------------------------------------------- */

/* Returns the terminating input event. */
struct input_event *grid_mode()
{
	int mx, my;
	struct input_event *ev;

	const int nc = config_get_int("grid_nc");
	const int nr = config_get_int("grid_nr");

	platform->input_grab_keyboard();
	platform->mouse_hide();
	mouse_reset();

	platform->mouse_get_position(&scr, NULL, NULL);
	platform->screen_get_dimensions(scr, &grid_width, &grid_height);
	grid_history_reset();

	mx = grid_width / 2;
	my = grid_height / 2;
	platform->mouse_move(scr, mx, my);
	redraw(mx, my, 1);

	const char *keys[] = {
		"grid_up",
		"grid_down",
		"grid_right",
		"grid_left",
		"grid_cut_up",
		"grid_cut_down",
		"grid_cut_right",
		"grid_cut_left",
		"grid_keys",
		"hint_undo",

		"buttons",
		"oneshot_buttons",

		"grid",
		"hint",
		"exit",
		"drag",
	};

	config_input_whitelist(keys, sizeof keys / sizeof keys[0]);

	while (1) {
		int idx;

		ev = platform->input_next_event(10);
		platform->mouse_get_position(NULL, &mx, &my);

		if (mouse_process_key(ev, "grid_up", "grid_down", "grid_left", "grid_right")) {
			redraw(mx, my, 0);
			continue;
		}

		/* Timeout */
		if (!ev || !ev->pressed)
			continue;

		if ((idx = config_input_match(ev, "grid_keys")) && idx <= nc * nr) {
			grid_history_push(mx, my);

			my = (my - grid_height / 2) + (grid_height / nr) * ((idx-1) / nc);
			mx = (mx - grid_width / 2) + (grid_width / nc) * ((idx-1) % nc);

			grid_height /= nr;
			grid_width /= nc;
			mx += grid_width / 2;
			my += grid_height / 2;

			platform->mouse_move(scr, mx, my);
			redraw(mx, my, 0);
		}

		if (config_input_match(ev, "hint_undo")) {
			if (grid_history_pop(&mx, &my)) {
				platform->mouse_move(scr, mx, my);
				redraw(mx, my, 1);
			}
			continue;
		}

		if (config_input_match(ev, "grid_cut_up")) {
			grid_history_push(mx, my);
			my -= grid_height/4;
			grid_height /= 2;

			platform->mouse_move(scr, mx, my);
			redraw(mx, my, 0);
		}

		if (config_input_match(ev, "grid_cut_down")) {
			grid_history_push(mx, my);
			my += grid_height/4;
			grid_height /= 2;

			platform->mouse_move(scr, mx, my);
			redraw(mx, my, 0);
		}

		if (config_input_match(ev, "grid_cut_left")) {
			grid_history_push(mx, my);
			mx -= grid_width/4;
			grid_width /= 2;

			platform->mouse_move(scr, mx, my);
			redraw(mx, my, 0);
		}

		if (config_input_match(ev, "grid_cut_right")) {
			grid_history_push(mx, my);
			mx += grid_width/4;
			grid_width /= 2;

			platform->mouse_move(scr, mx, my);
			redraw(mx, my, 0);
		}

		if (config_input_match(ev, "buttons") ||
			config_input_match(ev, "oneshot_buttons")) {
			goto exit;
		}

		if (config_input_match(ev, "grid") ||
		    config_input_match(ev, "hint") ||
		    config_input_match(ev, "exit") ||
		    config_input_match(ev, "drag"))
			goto exit;

		redraw(mx, my, 0);
	}

exit:
	config_input_whitelist(NULL, 0);
	platform->screen_clear(scr);
	platform->mouse_show();

	platform->input_ungrab_keyboard();

	platform->commit();
	return ev;
}
