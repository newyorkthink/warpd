/*
 * warpd - A modal keyboard-driven pointing system.
 *
 * © 2019 Raheman Vaiya (see: LICENSE).
 */

#include "X.h"

static int border_radius;
static const char *font_family;
static const char *fgcolor;
static const char *bgcolor;

extern int grid_label_overlay_active;

static void set_hint_opacity(Window win, uint8_t opacity)
{
	Atom atom = XInternAtom(dpy, "_NET_WM_WINDOW_OPACITY", False);
	unsigned int value =
	    (unsigned int)(((double)opacity / 255) * (double)0xffffffff);

	XChangeProperty(dpy, win, atom, XA_CARDINAL, 32, PropModeReplace,
			(unsigned char *)&value, 1L);
}

static XftColor parse_xft_color(const char *s)
{
	uint8_t r, g, b, a;
	XftColor color;
	XRenderColor rc;

	int scr = DefaultScreen(dpy);

	hex_to_rgba(s, &r, &g, &b, &a);

	rc.red = r * 257;
	rc.green = g * 257;
	rc.blue = b * 257;
	rc.alpha = ~0;

	XftColorAllocValue(dpy, DefaultVisual(dpy, scr),
			   DefaultColormap(dpy, scr), &rc, &color);
	return color;
}

static XftFont *get_font(const char *name, int height)
{
	static XftFont *font;
	static char cached_name[256];
	static int cached_height;

	char xftname[256];
	int h;

	if (!name)
		return NULL;

	if (font && !strcmp(cached_name, name) &&
		    cached_height == height)
		return font;

	if (font) {
		XftFontClose(dpy, font);
		font = NULL;
	}

	snprintf(cached_name, sizeof cached_name, "%s", name);
	cached_height = height;

	h = height > 0 ? height : 1;
	while (h >= 1) {
		XftFont *candidate;

		snprintf(xftname, sizeof xftname, "%s:pixelsize=%d", name, h);
		candidate = XftFontOpenName(dpy, DefaultScreen(dpy), xftname);
		if (!candidate)
			break;

		if (candidate->height <= height || h == 1) {
			font = candidate;
			break;
		}

		XftFontClose(dpy, candidate);
		h--;
	}

	return font;
}

static int draw_text(Drawable drw, int x, int y, int w, int h,
		     const char *fontname, const char *text_color, const char *s)
{
	XftDraw *xftdrw;
	XftColor col;

	XftFont *font;

	XGlyphInfo e;
	int font_height;

	font = get_font(fontname, h - 3);
	if (!font)
		return -1;
	col = parse_xft_color(text_color);

	xftdrw = XftDrawCreate(dpy, drw, DefaultVisual(dpy, DefaultScreen(dpy)),
			       DefaultColormap(dpy, DefaultScreen(dpy)));

	XftTextExtentsUtf8(dpy, font, (FcChar8 *)s, strlen(s), &e);
	font_height = font->ascent + font->descent;

	x += (w - e.width) / 2;
	y += (h-font_height) / 2 + font->ascent;

	XftDrawStringUtf8(xftdrw, &col, font, x, y, (FcChar8 *)s,
			  strlen(s));

	XftDrawDestroy(xftdrw);
	XftColorFree(dpy, DefaultVisual(dpy, DefaultScreen(dpy)),
		     DefaultColormap(dpy, DefaultScreen(dpy)), &col);

	return 0;
}

static void draw_rounded_rectangle(Drawable drw, GC gc, unsigned int x,
				   unsigned int y, unsigned int w,
				   unsigned int h, unsigned int r)
{

	XFillArc(dpy, drw, gc, x, y, 2 * r, 2 * r, 64 * 90 * 1, 64 * 90);
	XFillArc(dpy, drw, gc, x + w - 2 * r, y, 2 * r, 2 * r, 64 * 90 * 0,
		 64 * 90);
	XFillArc(dpy, drw, gc, x + w - 2 * r, y + h - 2 * r, 2 * r, 2 * r,
		 64 * 90 * 3, 64 * 90);
	XFillArc(dpy, drw, gc, x, y + h - 2 * r, 2 * r, 2 * r, 64 * 90 * 2,
		 64 * 90);

	XFillRectangle(dpy, drw, gc, x + r, y, w - 2 * r, h);
	XFillRectangle(dpy, drw, gc, x, y + r, w, h - 2 * r);
}

/* Draw the hints. */
void do_hint_draw(struct screen *scr, Window win, struct hint *hints, size_t n, Pixmap buf)
{
	size_t i = 0;

	Pixmap mask = XCreatePixmap(dpy, win, scr->w, scr->h, 1);
	GC gc = XCreateGC(dpy, mask, 0, NULL);
	GC mgc = XCreateGC(dpy, DefaultRootWindow(dpy),
			   GCForeground | GCFillStyle,
			   &(XGCValues){
			   .foreground = parse_xcolor(bgcolor, NULL),
			   .fill_style = FillSolid,
			   });
	GC hgc = XCreateGC(dpy, DefaultRootWindow(dpy),
			   GCForeground | GCFillStyle,
			   &(XGCValues){
			   .foreground = parse_xcolor(fgcolor, NULL),
			   .fill_style = FillSolid,
			   });

	XSetForeground(dpy, gc, 0);
	XFillRectangle(dpy, mask, gc, 0, 0, scr->w, scr->h);
	XSetForeground(dpy, gc, 1);

	XFillRectangle(dpy, buf, mgc, 0, 0, scr->w, scr->h);

	/* Draw non-highlighted hints first, then highlighted hints on top with inverted colors. */
	for (int pass = 0; pass < 2; pass++) {
		for (i = 0; i < n; i++) {
			struct hint *h = &hints[i];
			struct hint grid_hint;
			struct hint *draw_hint = h;
			int is_hl = h->highlighted ? 1 : 0;

			if (is_hl != pass)
				continue;

			/*
			 * Grid labels keep the existing relative sizing from grid.c, but draw
			 * slightly larger than ordinary hint boxes so a single key remains easy
			 * to read on both light and dark application backgrounds.
			 */
			if (grid_label_overlay_active) {
				int enlarged_w = (h->w * 4) / 3;
				int enlarged_h = (h->h * 4) / 3;

				grid_hint = *h;
				grid_hint.x -= (enlarged_w - h->w) / 2;
				grid_hint.y -= (enlarged_h - h->h) / 2;
				grid_hint.w = enlarged_w;
				grid_hint.h = enlarged_h;
				draw_hint = &grid_hint;
			}

			draw_rounded_rectangle(mask, gc,
					       draw_hint->x, draw_hint->y,
					       draw_hint->w, draw_hint->h,
					       border_radius);

			XFillRectangle(dpy, buf, is_hl ? hgc : mgc,
				       draw_hint->x, draw_hint->y,
				       draw_hint->w, draw_hint->h);

			draw_text(buf, draw_hint->x, draw_hint->y,
				  draw_hint->w, draw_hint->h,
				  font_family, is_hl ? bgcolor : fgcolor,
				  draw_hint->label);
		}
	}

	/* Expensive for large masks. */
	XShapeCombineMask(dpy, win, ShapeBounding, 0, 0, mask, ShapeSet);

	XMoveWindow(dpy, win, scr->x, scr->y);
	XCopyArea(dpy, buf, win, mgc, 0, 0, scr->w, scr->h, 0, 0);
	XRaiseWindow(dpy, win);

	XFreePixmap(dpy, mask);
	XFreeGC(dpy, gc);
	XFreeGC(dpy, mgc);
	XFreeGC(dpy, hgc);
}

void x_hint_draw(struct screen *scr, struct hint *hints, size_t n)
{
	Window win = scr->hintwin;
	Pixmap buf = scr->buf;
	uint8_t r, g, b, base_opacity;
	uint8_t opacity;

	hex_to_rgba(bgcolor, &r, &g, &b, &base_opacity);

	/*
	 * Grid labels use the proven normal hint renderer. Limit only their window
	 * opacity to 200/255 (~78%) so the background remains translucent while the
	 * key is still readable. Ordinary Hint/Smart Hint keeps its configured
	 * opacity unchanged.
	 */
	opacity = base_opacity;
	if (grid_label_overlay_active && opacity > 200)
		opacity = 200;

	set_hint_opacity(scr->hintwin, opacity);
	set_hint_opacity(scr->cached_hintwin, opacity);

	XMoveWindow(dpy, scr->hintwin, -1E6, -1E6);
	XMoveWindow(dpy, scr->cached_hintwin, -1E6, -1E6);

	/* Use the cached window, if it exists. */
	if (n == scr->nr_cached_hints &&
	    !memcmp(scr->cached_hints, hints, sizeof(struct hint) * n)) {
		GC gc = XCreateGC(dpy, DefaultRootWindow(dpy),
				   GCForeground | GCFillStyle,
				   &(XGCValues){
				   .foreground = parse_xcolor(bgcolor, NULL),
				   .fill_style = FillSolid,
				   });

		XMoveWindow(dpy, scr->cached_hintwin, scr->x, scr->y);
		XCopyArea(dpy, scr->cached_hintbuf, scr->cached_hintwin,
			  gc, 0, 0, scr->w, scr->h, 0, 0);
		XRaiseWindow(dpy, scr->cached_hintwin);

		XFreeGC(dpy, gc);
		return;
	}

	/*
	 * OPT: Cache large hint sets to avoid expensive shape calls. Note that
	 * using a single cached window makes assumptions about the
	 * call pattern, namely that it will consist of intermittent
	 * large, and identical hint sets, with successive calls below
	 * the caching threshold.
	 */

	if (n > 50) {
		win = scr->cached_hintwin;
		buf = scr->cached_hintbuf;

		memcpy(scr->cached_hints, hints, n*sizeof(struct hint));
		scr->nr_cached_hints = n;
	}


	do_hint_draw(scr, win, hints, n, buf);
}

void x_init_hint(const char *bgcol, const char *fgcol, int _border_radius,
		 const char *_font_family)
{
	static int init = 0;
	size_t i;

	bgcolor = bgcol;
	fgcolor = fgcol;
	border_radius = _border_radius;
	font_family = _font_family;


	if (!init) {
		for (i = 0; i < nr_xscreens; i++) {
			struct screen *scr = &xscreens[i];

			scr->hintwin = create_window(bgcol);
			scr->cached_hintwin = create_window(bgcol);

			scr->buf =
			    XCreatePixmap(dpy, DefaultRootWindow(dpy), scr->w, scr->h,
					  DefaultDepth(dpy, DefaultScreen(dpy)));
			scr->cached_hintbuf =
			    XCreatePixmap(dpy, DefaultRootWindow(dpy), scr->w, scr->h,
					  DefaultDepth(dpy, DefaultScreen(dpy)));


			XMoveResizeWindow(dpy, scr->hintwin, -1E6, -1E6, scr->w, scr->h);
			XMoveResizeWindow(dpy, scr->cached_hintwin, -1E6, -1E6, scr->w, scr->h);

			XMapWindow(dpy, scr->hintwin);
			XMapWindow(dpy, scr->cached_hintwin);
		}
	}

	for (i = 0; i < nr_xscreens; i++)
		xscreens[i].nr_cached_hints = 0;
}
