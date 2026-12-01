/* Fake X server backing the stub Xlib used by the rzwm test harness.
   It keeps just enough state for the window manager: window geometry,
   map state, properties and the pointer position. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <X11/Xlib.h>
#include <X11/extensions/Xinerama.h>
#include <X11/Xcursor/Xcursor.h>

#define MAX_WINDOWS   64
#define MAX_PROPS     128
#define MAX_ATOMS     64
#define MAX_CHILDREN  MAX_WINDOWS

typedef struct {
	Window id;
	int x, y, w, h;
	int border;
	Bool mapped;
	Bool override_redirect;
	Bool button1_grab;
	Bool attributes_fail;
} StubWindow;

typedef struct {
	Window win;
	Atom atom;
	Atom type;
	int format;
	int nitems;
	unsigned long data[8];
} StubProp;

static StubWindow windows[MAX_WINDOWS];
static int n_windows = 0;

static StubProp props[MAX_PROPS];
static int n_props = 0;

static char* atom_names[MAX_ATOMS];
static int n_atoms = 0;

static int pointer_x = 0, pointer_y = 0;
static Window focused_window = None;

static Display display = { 0 };

static int num_monitors = 2;
static int monitor_width = 1920;
static int monitor_height = 1080;

static Bool fail_modifier_mapping = False;
static Bool fail_xinerama = False;
static Bool empty_xinerama = False;
static KeySym unmapped_keysym = 0;

/* ------------------------------------------------------------------ */

static StubWindow* win_find(Window w)
{
	for (int i = 0; i < n_windows; i++)
		if (windows[i].id == w)
			return &windows[i];
	return NULL;
}

static StubProp* prop_find(Window w, Atom a)
{
	for (int i = 0; i < n_props; i++)
		if (props[i].win == w && props[i].atom == a)
			return &props[i];
	return NULL;
}

/* ------------------------------------------------------------------ */

void stub_reset(void)
{
	memset(windows, 0, sizeof(windows));
	memset(props, 0, sizeof(props));
	memset(atom_names, 0, sizeof(atom_names));
	n_windows = 0;
	n_props = 0;
	n_atoms = 0;
	pointer_x = pointer_y = 0;
	focused_window = None;
	num_monitors = 2;
	fail_modifier_mapping = False;
	fail_xinerama = False;
	empty_xinerama = False;
	unmapped_keysym = 0;
}

Window stub_new_window(int x, int y, int width, int height)
{
	if (n_windows >= MAX_WINDOWS)
		return None;

	StubWindow* w = &windows[n_windows++];
	w->id = 0x1000 + n_windows;
	w->x = x;
	w->y = y;
	w->w = width;
	w->h = height;
	w->border = 0;
	w->mapped = False;
	w->override_redirect = False;
	return w->id;
}

void stub_fail_window_attributes(Window w)
{
	StubWindow* sw = win_find(w);
	if (sw)
		sw->attributes_fail = True;
}

void stub_fail_modifier_mapping(Bool fail)
{
	fail_modifier_mapping = fail;
}

void stub_fail_xinerama(Bool fail)
{
	fail_xinerama = fail;
}

void stub_empty_xinerama(Bool empty)
{
	empty_xinerama = empty;
}

void stub_unmap_keysym(KeySym sym)
{
	unmapped_keysym = sym;
}

void stub_set_pointer(int x, int y)
{
	pointer_x = x;
	pointer_y = y;
}

void stub_get_pointer(int* x, int* y)
{
	*x = pointer_x;
	*y = pointer_y;
}

Bool stub_window_mapped(Window w)
{
	StubWindow* sw = win_find(w);
	return sw ? sw->mapped : False;
}

void stub_window_geometry(Window w, int* x, int* y, int* width, int* height)
{
	StubWindow* sw = win_find(w);
	if (!sw)
		return;
	if (x) *x = sw->x;
	if (y) *y = sw->y;
	if (width) *width = sw->w;
	if (height) *height = sw->h;
}

long stub_root_desktop(void)
{
	StubProp* p = prop_find(1, stub_atom("_NET_CURRENT_DESKTOP"));
	return p ? (long)p->data[0] : -1;
}

int stub_atom(const char* name)
{
	for (int i = 0; i < n_atoms; i++)
		if (!strcmp(atom_names[i], name))
			return 100 + i;

	if (n_atoms >= MAX_ATOMS)
		return 999;

	atom_names[n_atoms] = strdup(name);
	return 100 + n_atoms++;
}

void stub_set_num_monitors(int count)
{
	num_monitors = count;
}

int stub_num_monitors(void)
{
	return num_monitors;
}

/* ------------------------------------------------------------------ */

Display* XOpenDisplay(const char* name)
{
	(void)name;
	display.screen_count = 1;
	display.default_screen = 0;
	display.screens[0].root = 1;
	display.screens[0].width = monitor_width * num_monitors;
	display.screens[0].height = monitor_height;
	display.width = monitor_width * num_monitors;
	display.height = monitor_height;
	return &display;
}

int XCloseDisplay(Display* d)
{
	(void)d;
	return 0;
}

Window XDefaultRootWindow(Display* d)
{
	return d->screens[d->default_screen].root;
}

int XDisplayWidth(Display* d, int screen)
{
	return d->screens[screen].width;
}

int XDisplayHeight(Display* d, int screen)
{
	return d->screens[screen].height;
}

int XDefaultScreen(Display* d)
{
	return d->default_screen;
}

Colormap XDefaultColormap(Display* d, int screen)
{
	(void)screen;
	return d->screens[d->default_screen].root;
}

unsigned long XWhitePixel(Display* d, int screen)
{
	(void)d;
	(void)screen;
	return 0x00ffffff;
}

Atom XInternAtom(Display* d, const char* name, Bool only_if_exists)
{
	(void)d;
	(void)only_if_exists;
	return (Atom)stub_atom(name);
}

int XChangeProperty(Display* d, Window w, Atom property, Atom type, int format, int mode,
                    const unsigned char* data, int nelements)
{
	(void)d;
	(void)mode;

	StubProp* p = prop_find(w, property);
	if (!p) {
		if (n_props >= MAX_PROPS)
			return 0;
		p = &props[n_props++];
		p->win = w;
		p->atom = property;
	}

	p->type = type;
	p->format = format;
	p->nitems = nelements;

	for (int i = 0; i < nelements && i < 8; i++) {
		if (format == 32)
			p->data[i] = ((unsigned long*)data)[i];
		else if (format == 16)
			p->data[i] = ((unsigned short*)data)[i];
		else
			p->data[i] = data[i];
	}
	return 1;
}

int XDeleteProperty(Display* d, Window w, Atom property)
{
	(void)d;
	for (int i = 0; i < n_props; i++)
		if (props[i].win == w && props[i].atom == property) {
			props[i] = props[--n_props];
			return 1;
		}
	return 0;
}

int XGetWindowProperty(Display* d, Window w, Atom property, long offset, long length,
                       Bool delete, Atom req_type, Atom* actual_type, int* actual_format,
                       unsigned long* nitems, unsigned long* bytes_after,
                       unsigned char** prop_return)
{
	(void)d;
	(void)delete;
	(void)req_type;
	(void)offset;
	(void)length;

	StubProp* p = prop_find(w, property);
	if (!p) {
		*actual_type = None;
		*actual_format = 0;
		*nitems = 0;
		*bytes_after = 0;
		*prop_return = NULL;
		return Success;
	}

	*actual_type = p->type;
	*actual_format = p->format;
	*nitems = p->nitems;
	*bytes_after = 0;

	unsigned long* out = calloc(p->nitems ? p->nitems : 1, sizeof(unsigned long));
	for (int i = 0; i < p->nitems && i < 8; i++)
		out[i] = p->data[i];

	*prop_return = (unsigned char*)out;
	return Success;
}

Status XGetWindowAttributes(Display* d, Window w, XWindowAttributes* wa)
{
	(void)d;
	memset(wa, 0, sizeof(*wa));

	StubWindow* sw = win_find(w);
	if (sw && sw->attributes_fail)
		return 0;
	wa->x = sw ? sw->x : 0;
	wa->y = sw ? sw->y : 0;
	wa->width = sw ? sw->w : 0;
	wa->height = sw ? sw->h : 0;
	wa->border_width = sw ? sw->border : 0;
	wa->map_state = (sw && sw->mapped) ? IsViewable : IsUnmapped;
	wa->override_redirect = sw ? sw->override_redirect : False;
	wa->root = 1;
	wa->screen = 0;
	return 1;
}

int XMapWindow(Display* d, Window w)
{
	(void)d;
	StubWindow* sw = win_find(w);
	if (sw)
		sw->mapped = True;
	return 0;
}

int XUnmapWindow(Display* d, Window w)
{
	(void)d;
	StubWindow* sw = win_find(w);
	if (sw)
		sw->mapped = False;
	return 0;
}

void XRaiseWindow(Display* d, Window w)
{
	(void)d;
	(void)w;
}

int XMoveWindow(Display* d, Window w, int x, int y)
{
	(void)d;
	StubWindow* sw = win_find(w);
	if (sw) {
		sw->x = x;
		sw->y = y;
	}
	return 0;
}

int XResizeWindow(Display* d, Window w, int width, int height)
{
	(void)d;
	StubWindow* sw = win_find(w);
	if (sw) {
		sw->w = width;
		sw->h = height;
	}
	return 0;
}

int XMoveResizeWindow(Display* d, Window w, int x, int y, int width, int height)
{
	(void)d;
	StubWindow* sw = win_find(w);
	if (sw) {
		sw->x = x;
		sw->y = y;
		sw->w = width;
		sw->h = height;
	}
	return 0;
}

void XSetWindowBorderWidth(Display* d, Window w, int width)
{
	(void)d;
	StubWindow* sw = win_find(w);
	if (sw)
		sw->border = width;
}

void XSetWindowBorder(Display* d, Window w, unsigned long pixel)
{
	(void)d;
	(void)w;
	(void)pixel;
}

int XConfigureWindow(Display* d, Window w, unsigned int mask, XWindowChanges* wc)
{
	(void)d;
	StubWindow* sw = win_find(w);
	if (!sw)
		return 0;

	if (mask & CWX) sw->x = wc->x;
	if (mask & CWY) sw->y = wc->y;
	if (mask & CWWidth) sw->w = wc->width;
	if (mask & CWHeight) sw->h = wc->height;
	if (mask & CWBorderWidth) sw->border = wc->border_width;
	return 0;
}

int XChangeWindowAttributes(Display* d, Window w, unsigned int mask, XSetWindowAttributes* attrs)
{
	(void)d;
	(void)w;
	(void)mask;
	(void)attrs;
	return 0;
}

void XSetInputFocus(Display* d, Window w, int revert_to, Time time)
{
	(void)d;
	(void)revert_to;
	(void)time;
	focused_window = w;
}

Bool XQueryPointer(Display* d, Window w, Window* root_ret, Window* child_ret, int* x, int* y,
                   int* win_x, int* win_y, unsigned int* mask)
{
	(void)d;
	(void)w;
	if (root_ret) *root_ret = 1;
	if (child_ret) *child_ret = None;
	if (x) *x = pointer_x;
	if (y) *y = pointer_y;
	if (win_x) *win_x = pointer_x;
	if (win_y) *win_y = pointer_y;
	if (mask) *mask = 0;
	return True;
}

Status XQueryTree(Display* d, Window w, Window* root_ret, Window* parent_ret, Window** children,
                  unsigned int* nchildren)
{
	(void)d;

	if (w != 1)
		return 0;

	if (root_ret) *root_ret = 1;
	if (parent_ret) *parent_ret = 0;

	Window* kids = calloc(n_windows ? n_windows : 1, sizeof(Window));
	for (int i = 0; i < n_windows; i++)
		kids[i] = windows[i].id;

	*children = kids;
	*nchildren = n_windows;
	return 1;
}

int XGrabKey(Display* d, int keycode, unsigned int modifiers, Window grab_window,
              Bool owner_events, int pointer_mode, int keyboard_mode)
{
	(void)d; (void)keycode; (void)modifiers; (void)grab_window; (void)owner_events;
	(void)pointer_mode; (void)keyboard_mode;
	return 0;
}

int XUngrabKey(Display* d, int keycode, unsigned int modifiers, Window grab_window)
{
	(void)d; (void)keycode; (void)modifiers; (void)grab_window;
	return 0;
}

int XGrabButton(Display* d, unsigned int button, unsigned int modifiers, Window grab_window,
                Bool owner_events, unsigned int event_mask, int pointer_mode, int keyboard_mode,
                Window confine_to, Cursor cursor)
{
	(void)d; (void)owner_events; (void)event_mask; (void)pointer_mode; (void)keyboard_mode;
	(void)confine_to; (void)cursor;
	StubWindow* w = win_find(grab_window);
	if (w && button == Button1 && modifiers == None)
		w->button1_grab = True;
	return 0;
}

int XUngrabButton(Display* d, unsigned int button, unsigned int modifiers, Window grab_window)
{
	(void)d; (void)modifiers;
	StubWindow* w = win_find(grab_window);
	if (w && (button == Button1 || button == AnyButton))
		w->button1_grab = False;
	return 0;
}

Bool stub_button1_grabbed(Window w)
{
	StubWindow* sw = win_find(w);
	return sw && sw->button1_grab;
}

int XGrabPointer(Display* d, Window grab_window, Bool owner_events, unsigned int event_mask,
                 int pointer_mode, int keyboard_mode, Window confine_to, Cursor cursor, Time time)
{
	(void)d; (void)grab_window; (void)owner_events; (void)event_mask; (void)pointer_mode;
	(void)keyboard_mode; (void)confine_to; (void)cursor; (void)time;
	return GrabSuccess;
}

int XUngrabPointer(Display* d, Time time)
{
	(void)d; (void)time;
	return 0;
}

int XSendEvent(Display* d, Window w, Bool propagate, long event_mask, XEvent* ev)
{
	(void)d; (void)w; (void)propagate; (void)event_mask; (void)ev;
	return 0;
}

int XSelectInput(Display* d, Window w, long mask)
{
	(void)d; (void)w; (void)mask;
	return 0;
}

XErrorHandler XSetErrorHandler(XErrorHandler handler)
{
	(void)handler;
	return NULL;
}

int XSync(Display* d, Bool discard)
{
	(void)d; (void)discard;
	return 0;
}

int XFlush(Display* d)
{
	(void)d;
	return 0;
}

int XNextEvent(Display* d, XEvent* ev)
{
	(void)d; (void)ev;
	return 0;
}

Bool XIfEvent(Display* d, XEvent* ev, XEventPredicate predicate, XPointer arg)
{
	(void)d;

	memset(ev, 0, sizeof(*ev));
	ev->type = PropertyNotify;
	ev->xproperty.window = 1;
	ev->xproperty.atom = *(Atom*)arg;
	ev->xproperty.time = 1;

	if (predicate && !predicate(d, ev, arg))
		return False;
	return True;
}

Status XGetClassHint(Display* d, Window w, XClassHint* ch)
{
	(void)d; (void)w;
	ch->res_name = NULL;
	ch->res_class = NULL;
	return 0;
}

Status XGetWMNormalHints(Display* d, Window w, XSizeHints* hints, long* supplied)
{
	(void)d; (void)w;
	memset(hints, 0, sizeof(*hints));
	*supplied = 0;
	return 0;
}

XWMHints* XGetWMHints(Display* d, Window w)
{
	(void)d; (void)w;
	return NULL;
}

Status XGetWMProtocols(Display* d, Window w, Atom** protocols, int* count)
{
	(void)d; (void)w;
	*protocols = NULL;
	*count = 0;
	return 0;
}

Status XGetTransientForHint(Display* d, Window w, Window* transient)
{
	(void)d; (void)w;
	*transient = None;
	return 0;
}

XModifierKeymap* XGetModifierMapping(Display* d)
{
	(void)d;
	if (fail_modifier_mapping)
		return NULL;

	XModifierKeymap* map = calloc(1, sizeof(*map));
	map->max_keypermod = 8;
	map->modifiermap = calloc(8 * map->max_keypermod, sizeof(KeyCode));
	return map;
}

int XFreeModifiermap(XModifierKeymap* map)
{
	if (!map)
		return 0;
	free(map->modifiermap);
	free(map);
	return 0;
}

int XFree(void* data)
{
	free(data);
	return 0;
}

int XRefreshKeyboardMapping(XMappingEvent* ev)
{
	(void)ev;
	return 0;
}

KeyCode XKeysymToKeycode(Display* d, KeySym sym)
{
	(void)d;
	if (!sym || sym == unmapped_keysym)
		return 0;
	return (KeyCode)(10 + (sym % 200));
}

KeySym XStringToKeysym(const char* name)
{
	if (!name || !*name)
		return 0;

	/* stable, non zero hash so the harness can compare keysyms */
	unsigned long h = 5381;
	for (const char* p = name; *p; p++)
		h = ((h << 5) + h) + (unsigned char)*p;
	return (KeySym)(h | 0x100);
}

Bool XParseColor(Display* d, Colormap cmap, const char* spec, XColor* color)
{
	(void)d; (void)cmap; (void)spec;
	color->pixel = 0x00c0cbff;
	color->red = color->green = color->blue = 0;
	color->flags = 0;
	color->name = NULL;
	return True;
}

Status XAllocColor(Display* d, Colormap cmap, XColor* color)
{
	(void)d; (void)cmap;
	color->pixel = 0x00c0cbff;
	return 1;
}

void XWarpPointer(Display* d, Window src, Window dest, int src_x, int src_y, unsigned int src_w,
                  unsigned int src_h, int dest_x, int dest_y)
{
	(void)d; (void)src; (void)dest; (void)src_x; (void)src_y; (void)src_w; (void)src_h;
	pointer_x = dest_x;
	pointer_y = dest_y;
}

int XKillClient(Display* d, XID resource)
{
	(void)d; (void)resource;
	return 0;
}

void XAllowEvents(Display* d, int mode, Time time)
{
	(void)d; (void)mode; (void)time;
}

int XFreeCursor(Display* d, Cursor cursor)
{
	(void)d; (void)cursor;
	return 0;
}

int XDefineCursor(Display* d, Window w, Cursor cursor)
{
	(void)d; (void)w; (void)cursor;
	return 0;
}

Window XCreateSimpleWindow(Display* d, Window parent, int x, int y, unsigned int width,
                           unsigned int height, unsigned int border_width, unsigned long border,
                           unsigned long background)
{
	(void)d; (void)parent; (void)x; (void)y; (void)width; (void)height;
	(void)border_width; (void)border; (void)background;
	return stub_new_window(0, 0, 1, 1);
}

/* --------------------------------------------------------------- */

Bool XineramaIsActive(Display* dpy)
{
	(void)dpy;
	return True;
}

XineramaScreenInfo* XineramaQueryScreens(Display* dpy, int* number)
{
	(void)dpy;
	if (fail_xinerama) {
		*number = 0;
		return NULL;
	}
	if (empty_xinerama) {
		*number = 0;
		return calloc(1, sizeof(XineramaScreenInfo));
	}
	XineramaScreenInfo* info = calloc(num_monitors, sizeof(*info));
	for (int i = 0; i < num_monitors; i++) {
		info[i].screen_number = i;
		info[i].x_org = i * monitor_width;
		info[i].y_org = 0;
		info[i].width = monitor_width;
		info[i].height = monitor_height;
	}
	*number = num_monitors;
	return info;
}

Cursor XcursorLibraryLoadCursor(Display* dpy, const char* name)
{
	(void)dpy; (void)name;
	return 1;
}
