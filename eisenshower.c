/* See LICENSE file for copyright and license details. */
#define _DEFAULT_SOURCE
#include <X11/Xlib.h>
#include <X11/Xft/Xft.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include "config.h"

enum { VIEW_MATRIX, VIEW_QUAD };

typedef struct {
	char name[MAX_TASK_LEN];
} Task;

typedef struct {
	const char *label;
	const char *action;
	Task tasks[MAX_TASKS];
	int ntasks;
} Quadrant;

/* X11 globals */
static Display *dpy;
static Window win;
static int screen;
static GC gc;
static XftFont *font;
static XftFont *font_small;
static XftDraw *xftdraw;
static unsigned int width, height;

/* app state */
static int view = VIEW_MATRIX;
static int current_quad = -1;
static int adding_task = 0;
static char input_buf[MAX_TASK_LEN] = "";
static int input_len = 0;

/* notes from directory */
static char notes[MAX_NOTES][MAX_TASK_LEN];
static int nnotes = 0;
static int filtered[MAX_NOTES];
static int nfiltered = 0;
static int selected_idx = 0;

/* paths */
static char notes_dir[1024];
static char data_file[1024];

static Quadrant quads[4];

static const char *colors[4];

static void
expand_path(char *dest, const char *src, size_t n)
{
	if (src[0] == '~' && src[1] == '/') {
		const char *home = getenv("HOME");
		if (home)
			snprintf(dest, n, "%s%s", home, src + 1);
		else
			snprintf(dest, n, "%s", src);
	} else {
		snprintf(dest, n, "%s", src);
	}
}

static void
mkdir_p(const char *path)
{
	char tmp[1024];
	char *p = NULL;
	size_t len;

	snprintf(tmp, sizeof(tmp), "%s", path);
	len = strlen(tmp);
	if (tmp[len - 1] == '/')
		tmp[len - 1] = 0;
	for (p = tmp + 1; *p; p++) {
		if (*p == '/') {
			*p = 0;
			mkdir(tmp, 0755);
			*p = '/';
		}
	}
	mkdir(tmp, 0755);
}

static void
load_tasks(void)
{
	FILE *f;
	char line[MAX_TASK_LEN + 16];
	int q;
	char *name;

	f = fopen(data_file, "r");
	if (!f)
		return;

	while (fgets(line, sizeof(line), f)) {
		line[strcspn(line, "\n")] = 0;
		if (sscanf(line, "%d:", &q) != 1 || q < 0 || q > 3)
			continue;
		name = strchr(line, ':');
		if (!name || !*(name + 1))
			continue;
		name++;
		if (quads[q].ntasks < MAX_TASKS) {
			strncpy(quads[q].tasks[quads[q].ntasks].name, name, MAX_TASK_LEN - 1);
			quads[q].tasks[quads[q].ntasks].name[MAX_TASK_LEN - 1] = 0;
			quads[q].ntasks++;
		}
	}
	fclose(f);
}

static void
save_tasks(void)
{
	FILE *f;
	int i, j;
	char dir[1024];
	char *slash;

	/* ensure directory exists */
	strncpy(dir, data_file, sizeof(dir) - 1);
	dir[sizeof(dir) - 1] = 0;
	slash = strrchr(dir, '/');
	if (slash) {
		*slash = 0;
		mkdir_p(dir);
	}

	f = fopen(data_file, "w");
	if (!f) {
		fprintf(stderr, "eisenshower: cannot save to %s\n", data_file);
		return;
	}

	for (i = 0; i < 4; i++) {
		for (j = 0; j < quads[i].ntasks; j++) {
			fprintf(f, "%d:%s\n", i, quads[i].tasks[j].name);
		}
	}
	fclose(f);
}

static void
load_notes(void)
{
	DIR *d;
	struct dirent *ent;
	char *dot;

	nnotes = 0;
	d = opendir(notes_dir);
	if (!d)
		return;

	while ((ent = readdir(d)) && nnotes < MAX_NOTES) {
		if (ent->d_name[0] == '.')
			continue;
		/* store without extension for cleaner display */
		strncpy(notes[nnotes], ent->d_name, MAX_TASK_LEN - 1);
		notes[nnotes][MAX_TASK_LEN - 1] = 0;
		dot = strrchr(notes[nnotes], '.');
		if (dot)
			*dot = 0;
		nnotes++;
	}
	closedir(d);
}

static int
strcasestr_exists(const char *haystack, const char *needle)
{
	size_t hlen = strlen(haystack);
	size_t nlen = strlen(needle);
	size_t i;

	if (nlen == 0)
		return 1;
	if (nlen > hlen)
		return 0;

	for (i = 0; i <= hlen - nlen; i++) {
		if (strncasecmp(haystack + i, needle, nlen) == 0)
			return 1;
	}
	return 0;
}

static void
filter_notes(void)
{
	int i;

	nfiltered = 0;
	for (i = 0; i < nnotes && nfiltered < MAX_NOTES; i++) {
		if (input_len == 0 || strcasestr_exists(notes[i], input_buf)) {
			filtered[nfiltered++] = i;
		}
	}
	if (selected_idx >= nfiltered)
		selected_idx = nfiltered > 0 ? nfiltered - 1 : 0;
}

static unsigned long
hex2color(const char *hex)
{
	unsigned long color = 0;
	unsigned int r, g, b;

	if (hex[0] == '#')
		hex++;

	sscanf(hex, "%02x%02x%02x", &r, &g, &b);
	color = (r << 16) | (g << 8) | b;
	return color;
}

static void
drawtext(XftFont *f, const char *text, int x, int y, const char *colorhex)
{
	XftColor color;
	XRenderColor rc;
	unsigned int r, g, b;
	const char *hex = colorhex;

	if (hex[0] == '#')
		hex++;

	sscanf(hex, "%02x%02x%02x", &r, &g, &b);
	rc.red = r * 257;
	rc.green = g * 257;
	rc.blue = b * 257;
	rc.alpha = 0xffff;

	XftColorAllocValue(dpy, DefaultVisual(dpy, screen),
	                   DefaultColormap(dpy, screen), &rc, &color);

	XftDrawStringUtf8(xftdraw, &color, f, x, y,
	                  (const FcChar8 *)text, strlen(text));

	XftColorFree(dpy, DefaultVisual(dpy, screen),
	             DefaultColormap(dpy, screen), &color);
}

static int
textwidth(XftFont *f, const char *text)
{
	XGlyphInfo ext;
	XftTextExtentsUtf8(dpy, f, (const FcChar8 *)text, strlen(text), &ext);
	return ext.xOff;
}

static void
draw_matrix(void)
{
	unsigned int qw = width / 2;
	unsigned int qh = height / 2;
	int i, x, y, tx, ty;
	char count[16];

	for (i = 0; i < 4; i++) {
		x = (i % 2) * qw;
		y = (i / 2) * qh;

		XSetForeground(dpy, gc, hex2color(colors[i]));
		XFillRectangle(dpy, win, gc, x, y, qw, qh);

		/* draw action text centered */
		tx = x + (qw - textwidth(font, quads[i].action)) / 2;
		ty = y + qh / 2 + font->ascent / 2;
		drawtext(font, quads[i].action, tx, ty, col_text);

		/* draw label text at top */
		tx = x + (qw - textwidth(font_small, quads[i].label)) / 2;
		ty = y + font_small->ascent + 10;
		drawtext(font_small, quads[i].label, tx, ty, col_text);

		/* draw task count at bottom */
		snprintf(count, sizeof(count), "[%d tasks]", quads[i].ntasks);
		tx = x + (qw - textwidth(font_small, count)) / 2;
		ty = y + qh - 10;
		drawtext(font_small, count, tx, ty, col_text);
	}
}

static void
draw_quad_view(void)
{
	int i, y, tx;
	int line_height;
	int padding = 20;
	int btn_w = 40, btn_h = 30;
	Quadrant *q = &quads[current_quad];

	/* fill background with quadrant color */
	XSetForeground(dpy, gc, hex2color(colors[current_quad]));
	XFillRectangle(dpy, win, gc, 0, 0, width, height);

	/* draw title */
	tx = (width - textwidth(font, q->label)) / 2;
	drawtext(font, q->label, tx, font->ascent + padding, col_text);

	/* draw + button */
	XSetForeground(dpy, gc, hex2color(col_button));
	XFillRectangle(dpy, win, gc, width - btn_w - padding, padding, btn_w, btn_h);
	tx = width - btn_w - padding + (btn_w - textwidth(font, "+")) / 2;
	drawtext(font, "+", tx, padding + btn_h / 2 + font->ascent / 2, col_text);

	/* draw tasks */
	line_height = font_small->ascent + font_small->descent + 5;
	y = font->ascent + padding + 30;

	for (i = 0; i < q->ntasks && y < (int)height - 60; i++) {
		drawtext(font_small, q->tasks[i].name, padding, y + font_small->ascent, col_text);
		y += line_height;
	}

	/* if adding task, show input and filtered list */
	if (adding_task) {
		int input_y = height - 150;
		int input_h = 30;
		int list_y = input_y + input_h + 5;

		/* input background */
		XSetForeground(dpy, gc, hex2color(col_input_bg));
		XFillRectangle(dpy, win, gc, padding, input_y, width - 2 * padding, input_h);

		/* input text */
		drawtext(font, input_buf, padding + 5, input_y + input_h / 2 + font->ascent / 2, col_text);

		/* cursor */
		{
			int cursor_x = padding + 5 + textwidth(font, input_buf);
			XSetForeground(dpy, gc, hex2color(col_text));
			XFillRectangle(dpy, win, gc, cursor_x, input_y + 5, 2, input_h - 10);
		}

		/* filtered notes list */
		line_height = font_small->ascent + font_small->descent + 3;
		for (i = 0; i < nfiltered && i < 5 && list_y + line_height < (int)height; i++) {
			if (i == selected_idx) {
				XSetForeground(dpy, gc, hex2color(col_button));
				XFillRectangle(dpy, win, gc, padding, list_y, width - 2 * padding, line_height);
			}
			drawtext(font_small, notes[filtered[i]], padding + 5, list_y + font_small->ascent, col_text);
			list_y += line_height;
		}
	}

	/* draw hint at bottom */
	{
		const char *hint = adding_task ? "Type to filter, Up/Down to select, Enter to add, Esc to cancel"
		                               : "Press + or 'a' to add task, Esc to go back";
		tx = (width - textwidth(font_small, hint)) / 2;
		drawtext(font_small, hint, tx, height - 10, col_text);
	}
}

static void
draw(void)
{
	XClearWindow(dpy, win);

	if (view == VIEW_MATRIX)
		draw_matrix();
	else
		draw_quad_view();
}

static int
get_clicked_quad(int x, int y)
{
	int col = x / (width / 2);
	int row = y / (height / 2);
	return row * 2 + col;
}

static int
is_plus_button_clicked(int x, int y)
{
	int btn_w = 40, btn_h = 30, padding = 20;
	return (x >= (int)width - btn_w - padding && x <= (int)width - padding &&
	        y >= padding && y <= padding + btn_h);
}

static void
add_task(const char *name)
{
	Quadrant *q = &quads[current_quad];
	if (q->ntasks >= MAX_TASKS)
		return;
	strncpy(q->tasks[q->ntasks].name, name, MAX_TASK_LEN - 1);
	q->tasks[q->ntasks].name[MAX_TASK_LEN - 1] = 0;
	q->ntasks++;
	save_tasks();
}

static void
start_adding(void)
{
	adding_task = 1;
	input_buf[0] = 0;
	input_len = 0;
	selected_idx = 0;
	load_notes();
	filter_notes();
}

static void
stop_adding(void)
{
	adding_task = 0;
	input_buf[0] = 0;
	input_len = 0;
}

static void
handle_key(XKeyEvent *ev)
{
	KeySym ksym;
	char buf[32];
	int len;

	len = XLookupString(ev, buf, sizeof(buf) - 1, &ksym, NULL);
	buf[len] = 0;

	if (view == VIEW_MATRIX) {
		if (ksym == XK_q || ksym == XK_Escape) {
			save_tasks();
			exit(0);
		}
		return;
	}

	/* in quad view */
	if (adding_task) {
		switch (ksym) {
		case XK_Escape:
			stop_adding();
			break;
		case XK_Return:
			if (nfiltered > 0 && selected_idx < nfiltered) {
				add_task(notes[filtered[selected_idx]]);
			} else if (input_len > 0) {
				add_task(input_buf);
			}
			stop_adding();
			break;
		case XK_BackSpace:
			if (input_len > 0) {
				input_buf[--input_len] = 0;
				filter_notes();
			}
			break;
		case XK_Up:
			if (selected_idx > 0)
				selected_idx--;
			break;
		case XK_Down:
			if (selected_idx < nfiltered - 1)
				selected_idx++;
			break;
		case XK_Tab:
			/* autocomplete with selected */
			if (nfiltered > 0 && selected_idx < nfiltered) {
				strncpy(input_buf, notes[filtered[selected_idx]], MAX_TASK_LEN - 1);
				input_buf[MAX_TASK_LEN - 1] = 0;
				input_len = strlen(input_buf);
				filter_notes();
			}
			break;
		default:
			if (len == 1 && isprint((unsigned char)buf[0]) && input_len < MAX_TASK_LEN - 1) {
				input_buf[input_len++] = buf[0];
				input_buf[input_len] = 0;
				filter_notes();
				selected_idx = 0;
			}
			break;
		}
	} else {
		switch (ksym) {
		case XK_Escape:
		case XK_q:
			view = VIEW_MATRIX;
			current_quad = -1;
			break;
		case XK_a:
		case XK_plus:
			start_adding();
			break;
		}
	}

	draw();
}

static void
handle_click(XButtonEvent *ev)
{
	if (view == VIEW_MATRIX) {
		current_quad = get_clicked_quad(ev->x, ev->y);
		view = VIEW_QUAD;
	} else {
		if (is_plus_button_clicked(ev->x, ev->y)) {
			start_adding();
		}
	}
	draw();
}

static void
setup(void)
{
	XSetWindowAttributes wa;
	const char *env;

	/* init paths */
	env = getenv("EISENSHOWER_NOTES_DIR");
	if (env)
		expand_path(notes_dir, env, sizeof(notes_dir));
	else
		expand_path(notes_dir, default_notes_dir, sizeof(notes_dir));

	env = getenv("EISENSHOWER_DATA_FILE");
	if (env)
		expand_path(data_file, env, sizeof(data_file));
	else
		expand_path(data_file, default_data_file, sizeof(data_file));

	/* init quadrants */
	quads[0].label = "URGENT + IMPORTANT";
	quads[0].action = "DO IT";
	quads[1].label = "NOT URGENT + IMPORTANT";
	quads[1].action = "SCHEDULE IT";
	quads[2].label = "URGENT + NOT IMPORTANT";
	quads[2].action = "DELEGATE IT";
	quads[3].label = "NOT URGENT + NOT IMPORTANT";
	quads[3].action = "DELETE IT";

	/* init colors array */
	colors[0] = col_do;
	colors[1] = col_schedule;
	colors[2] = col_delegate;
	colors[3] = col_delete;

	/* load saved tasks */
	load_tasks();

	if (!(dpy = XOpenDisplay(NULL))) {
		fprintf(stderr, "eisenshower: cannot open display\n");
		exit(1);
	}

	screen = DefaultScreen(dpy);
	width = default_width;
	height = default_height;

	wa.background_pixel = BlackPixel(dpy, screen);
	wa.event_mask = ExposureMask | KeyPressMask | StructureNotifyMask | ButtonPressMask;

	win = XCreateWindow(dpy, RootWindow(dpy, screen),
	                    0, 0, width, height, 0,
	                    CopyFromParent, InputOutput,
	                    CopyFromParent,
	                    CWBackPixel | CWEventMask, &wa);

	XStoreName(dpy, win, "EisenShower");
	gc = XCreateGC(dpy, win, 0, NULL);

	font = XftFontOpenName(dpy, screen, fontname);
	if (!font) {
		fprintf(stderr, "eisenshower: cannot load font\n");
		exit(1);
	}

	font_small = XftFontOpenName(dpy, screen, fontname_small);
	if (!font_small) {
		font_small = font;
	}

	xftdraw = XftDrawCreate(dpy, win,
	                        DefaultVisual(dpy, screen),
	                        DefaultColormap(dpy, screen));

	XMapWindow(dpy, win);
}

static void
run(void)
{
	XEvent ev;

	while (1) {
		XNextEvent(dpy, &ev);

		switch (ev.type) {
		case Expose:
			if (ev.xexpose.count == 0)
				draw();
			break;
		case ConfigureNotify:
			if (ev.xconfigure.width != (int)width ||
			    ev.xconfigure.height != (int)height) {
				width = ev.xconfigure.width;
				height = ev.xconfigure.height;
				XftDrawChange(xftdraw, win);
				draw();
			}
			break;
		case KeyPress:
			handle_key(&ev.xkey);
			break;
		case ButtonPress:
			if (ev.xbutton.button == Button1)
				handle_click(&ev.xbutton);
			break;
		}
	}
}

static void
cleanup(void)
{
	save_tasks();
	XftDrawDestroy(xftdraw);
	if (font_small != font)
		XftFontClose(dpy, font_small);
	XftFontClose(dpy, font);
	XFreeGC(dpy, gc);
	XDestroyWindow(dpy, win);
	XCloseDisplay(dpy);
}

static void
usage(void)
{
	fprintf(stderr, "usage: eisenshower [-d notes_dir]\n");
	exit(1);
}

int
main(int argc, char *argv[])
{
	int i;

	for (i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "-d") && i + 1 < argc) {
			setenv("EISENSHOWER_NOTES_DIR", argv[++i], 1);
		} else if (!strcmp(argv[i], "-h")) {
			usage();
		} else {
			usage();
		}
	}

	setup();
	run();
	cleanup();
	return 0;
}
