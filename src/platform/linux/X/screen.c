#include "X.h"

struct screen xscreens[32];
size_t nr_xscreens;

struct screen *get_screen(int index)
{
	if (index < 0 || index >= 32) {
		return NULL; // Safety check
	}
	return &xscreens[index];
}

size_t get_nr_screens() { return nr_xscreens; }

static void window_set_color(Window w, const char *color)
{
	uint32_t col = parse_xcolor(color, NULL);

	XSetWindowAttributes attr = {0};
	attr.background_pixel = col;
	XChangeWindowAttributes(dpy,w,CWBackPixel,&attr);

	XClearWindow(dpy, w);
}

void init_xscreens()
{
	Window chld, root;
	int n, x, y, _;
	unsigned int _u;
	XineramaScreenInfo *screens;

	/* Obtain absolute pointer coordinates */
	XQueryPointer(dpy, DefaultRootWindow(dpy), &root, &chld, &x, &y, &_, &_,
		      &_u);

	screens = XineramaQueryScreens(dpy, &n);
	for (int i = 0; i < n; i++) {
		size_t j;

		struct screen *scr = &xscreens[nr_xscreens++];

		scr->y = screens[i].y_org;
		scr->x = screens[i].x_org;

		scr->w = screens[i].width;
		scr->h = screens[i].height;

		for (j = 0; j < MAX_BOXES; j++) {
			scr->boxes[j].win = create_window("#000000");
			XMapWindow(dpy, scr->boxes[j].win);
		}
	}

	XFree(screens);
}

void x_screen_list(struct screen *rscreens[MAX_SCREENS], size_t *n)
{
	size_t i;

	for (i = 0; i < nr_xscreens; i++)
		rscreens[i] = &xscreens[i];

	*n = nr_xscreens;
}

void x_screen_get_dimensions(struct screen *scr, int *w, int *h)
{
	*w = scr->w;
	*h = scr->h;
}

void x_screen_get_offset(struct screen *scr, int *x, int *y)
{
	if (x) *x = scr->x;
	if (y) *y = scr->y;
}

static int ignore_screen_xerr(Display *display, XErrorEvent *event)
{
	(void)display;
	(void)event;
	return 0;
}

int x_get_active_window_rect(struct screen *scr, int *x, int *y, int *w, int *h)
{
	if (!dpy || !scr || !x || !y || !w || !h)
		return 0;

	Window root = DefaultRootWindow(dpy);
	Window active = None;
	Atom prop = XInternAtom(dpy, "_NET_ACTIVE_WINDOW", True);
	if (prop != None) {
		Atom actual_type = None;
		int actual_format = 0;
		unsigned long nitems = 0, bytes_after = 0;
		unsigned char *data = NULL;

		if (XGetWindowProperty(dpy, root, prop, 0, 1, False, XA_WINDOW,
		                       &actual_type, &actual_format, &nitems,
		                       &bytes_after, &data) == Success && data) {
			if (nitems >= 1)
				active = *(Window *)data;
			XFree(data);
		}
	}

	if (active == None || active == root) {
		int revert = 0;
		XGetInputFocus(dpy, &active, &revert);
		if (active == None || active == PointerRoot || active == root)
			return 0;
	}

	int (*old_handler)(Display *, XErrorEvent *) = XSetErrorHandler(ignore_screen_xerr);
	XWindowAttributes attr;
	Window child = None;
	int abs_x = 0, abs_y = 0;
	int ok = XGetWindowAttributes(dpy, active, &attr) &&
	         attr.map_state == IsViewable &&
	         XTranslateCoordinates(dpy, active, root, 0, 0, &abs_x, &abs_y, &child);
	XSync(dpy, False);
	XSetErrorHandler(old_handler);

	if (!ok || attr.width <= 0 || attr.height <= 0)
		return 0;

	int rx1 = abs_x - scr->x;
	int ry1 = abs_y - scr->y;
	int rx2 = rx1 + attr.width;
	int ry2 = ry1 + attr.height;

	if (rx1 < 0) rx1 = 0;
	if (ry1 < 0) ry1 = 0;
	if (rx2 > scr->w) rx2 = scr->w;
	if (ry2 > scr->h) ry2 = scr->h;

	if (rx2 <= rx1 || ry2 <= ry1)
		return 0;

	*x = rx1;
	*y = ry1;
	*w = rx2 - rx1;
	*h = ry2 - ry1;
	return 1;
}

void x_screen_clear(struct screen *scr)
{
	size_t i;

	for (i = 0; i < scr->nr_boxes; i++)
		XMoveWindow(dpy, scr->boxes[i].win, -1E6, -1E6);

	XMoveWindow(dpy, scr->hintwin, -1E6, -1E6);
	XMoveWindow(dpy, scr->cached_hintwin, -1E6, -1E6);

	scr->nr_boxes = 0;
}

void x_screen_draw_box(struct screen *scr, int x, int y, int w, int h, const char *color)
{
	assert(scr->nr_boxes < MAX_BOXES);

	struct box *box = &scr->boxes[scr->nr_boxes++];

	if (strcmp(box->color, color)) {
		window_set_color(box->win, color);
		strcpy(box->color, color);
	};

	XMoveResizeWindow(dpy, box->win, scr->x + x, scr->y + y, w, h);
	XRaiseWindow(dpy, box->win);
}
