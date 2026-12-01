/* Minimal Xlib stand-in used to run rzwm without a real X server.
   It only implements the handful of calls rzwm makes, backed by a tiny
   fake server that keeps track of windows, geometry and properties. */

#ifndef STUB_XLIB_H
#define STUB_XLIB_H

#include <stddef.h>

#include <X11/X.h>

#define NoSymbol          0L

typedef int Bool;
#define True 1
#define False 0

typedef unsigned long Atom;
typedef unsigned long Time;
typedef unsigned long KeySym;
typedef unsigned char KeyCode;
typedef unsigned long Mask;
typedef unsigned long Window;
typedef unsigned long Cursor;
typedef unsigned long Colormap;
typedef unsigned long Visual;
typedef unsigned long Pixmap;
typedef unsigned long XID;
typedef int Status;
#define Success           0
#define Success2          0
#define BadRequest        2
#define BadWindow         3
#define BadDrawable       4
#define BadMatch          5

#define NormalState       1
#define IconicState       3
#define WithdrawnState    0

typedef struct _XDisplay Display;
typedef struct _XPrivate Screen;
typedef struct { Visual* visual; Visual* default_visual; int default_depth; int ndepths; int root; } VisualScreen;

typedef char* XPointer;

#define None            0L
#define NoneMask        0L
#define NoEventMask     0L
#define AnyKey          0
#define AnyModifier     0
#define AnyButton       0
#define CurrentTime     0L
#define PropertyChangeMask        (1L << 22)
#define ColormapChangeMask        (1L << 23)
#define ExposureMask              (1L << 15)
#define VisibilityChangeMask      (1L << 16)
#define StructureNotifyMask       (1L << 17)
#define ResizeRedirectMask        (1L << 18)
#define SubstructureNotifyMask    (1L << 19)
#define SubstructureRedirectMask  (1L << 20)
#define FocusChangeMask           (1L << 21)
#define PointerMotionMask         (1L << 6)
#define ButtonPressMask           (1L << 2)
#define ButtonReleaseMask         (1L << 3)
#define KeyPressMask              (1L << 0)
#define KeyReleaseMask            (1L << 1)
#define EnterWindowMask           (1L << 4)
#define LeaveWindowMask           (1L << 5)
#define ExposureMask              (1L << 15)
#define NoEventMask2              0L

#define ShiftMask       (1 << 0)
#define LockMask        (1 << 1)
#define ControlMask     (1 << 2)
#define Mod1Mask        (1 << 3)
#define Mod2Mask        (1 << 4)
#define Mod3Mask        (1 << 5)
#define Mod4Mask        (1 << 6)
#define Mod5Mask        (1 << 7)

#define Button1         1
#define Button2         2
#define Button3         3

#define CWBackPixmap        (1L << 0)
#define CWBackPixel         (1L << 1)
#define CWBorderPixel       (1L << 3)
#define CWBitGravity        (1L << 4)
#define CWWinGravity        (1L << 5)
#define CWBackingStore      (1L << 6)
#define CWBackingPlanes     (1L << 7)
#define CWBackingPixel      (1L << 8)
#define CWOverrideRedirect  (1L << 9)
#define CWSaveUnder         (1L << 10)
#define CWEventMask         (1L << 11)
#define CWDontPropagate     (1L << 12)
#define CWColormap          (1L << 13)
#define CWCursor            (1L << 14)
#define CWX                 (1L << 0)
#define CWY                 (1L << 1)
#define CWWidth             (1L << 2)
#define CWHeight            (1L << 3)
#define CWBorderWidth       (1L << 4)
#define CWSibling           (1L << 5)
#define CWStackMode         (1L << 6)

#define PropModeReplace     0
#define PropModePrepend     1
#define PropModeAppend      2

#define IsUnmapped          0
#define IsUnviewable        1
#define IsViewable          2

#define InputHint           (1L << 0)
#define StateHint           (1L << 1)
#define PMinSize            (1L << 4)
#define PMaxSize            (1L << 5)

#define GrabModeSync        0
#define GrabModeAsync       1
#define GrabSuccess         0
#define RevertToPointerRoot 1
#define RevertToNone        2
#define AsyncPointer        1
#define ReplayPointer       2
#define SyncPointer         0

#define Above               0
#define Below               1
#define TopIf               2
#define BottomIf            3
#define Opposite            4

typedef struct {
	int x, y;
	int width, height;
	int border_width;
	int depth;
	Visual* visual;
	Window root;
	int class;
	int bit_gravity;
	int win_gravity;
	int backing_store;
	unsigned long backing_planes;
	unsigned long backing_pixel;
	Bool save_under;
	Colormap colormap;
	Bool map_installed;
	int map_state;
	Bool override_redirect;
	long your_event_mask;
	long do_not_propagate_mask;
	Bool do_not_propagate;
	int screen;
} XWindowAttributes;

typedef struct {
	long flags;
	Bool input;
	int initial_state;
	Pixmap icon_pixmap;
	Window icon_window;
	int icon_x, icon_y;
	Pixmap icon_mask;
	XID window_group;
} XWMHints;

typedef struct {
	long flags;
	int x, y;
	int width, height;
	int min_width, min_height;
	int max_width, max_height;
	int width_aspect, height_aspect;
	int base_width, base_height;
	int win_gravity;
	int min_aspect_x, min_aspect_y;
	int max_aspect_x, max_aspect_y;
} XSizeHints;

typedef struct {
	char* res_name;
	char* res_class;
} XClassHint;

typedef struct {
	unsigned long pixel;
	unsigned short red, green, blue;
	char flags;
	char* name;
} XColor;

typedef struct {
	int max_keypermod;
	int min_keycode, max_keycode;
	KeyCode* modifiermap;
} XModifierKeymap;

typedef struct {
	int type;
	Display* display;
	XID resourceid;
	unsigned long serial;
	unsigned char error_code;
	unsigned char request_code;
	unsigned char minor_code;
} XErrorEvent;

typedef struct {
	int type;
	Display* display;
	Window window;
	Window root;
	Window subwindow;
	Time time;
	int x, y;
	int x_root, y_root;
	unsigned int state;
	unsigned int keycode;
	Bool same_screen;
} XKeyEvent;

typedef struct {
	int type;
	unsigned int serial;
	Bool send_event;
	Display* display;
	Window window;
	Window root;
	Window subwindow;
	Time time;
	int x, y;
	int x_root, y_root;
	unsigned int state;
	unsigned int button;
	Bool same_screen;
} XButtonEvent;

typedef struct {
	int type;
	unsigned int serial;
	Bool send_event;
	Display* display;
	Window window;
	Window root;
	Window subwindow;
	Time time;
	int x, y;
	int x_root, y_root;
	unsigned int state;
	char is_hint;
	Bool same_screen;
} XMotionEvent;

typedef struct {
	int type;
	unsigned int serial;
	Bool send_event;
	Display* display;
	Window event;
	Window window;
	Window root;
	Window subwindow;
	Time time;
	int x, y;
	int width, height;
	int border_width;
	Window above;
	Bool override_redirect;
} XConfigureEvent;

typedef struct {
	int type;
	unsigned int serial;
	Bool send_event;
	Display* display;
	Window event;
	Window window;
	int x, y;
	int width, height;
	int border_width;
	Window sibling;
	Window above;
	int detail;
	unsigned int value_mask;
} XConfigureRequestEvent;

typedef struct {
	int type;
	unsigned int serial;
	Bool send_event;
	Display* display;
	Window event;
	Window window;
} XDestroyWindowEvent;

typedef struct {
	int type;
	unsigned int serial;
	Bool send_event;
	Display* display;
	Window parent;
	Window window;
	int x, y;
	int width, height;
	int border_width;
	Bool override_redirect;
} XMapRequestEvent;

typedef struct {
	int type;
	unsigned int serial;
	Bool send_event;
	Display* display;
	Window event;
	Window window;
	Bool from_configure;
} XUnmapEvent;

typedef struct {
	int type;
	unsigned int serial;
	Bool send_event;
	Display* display;
	Window window;
	Atom atom;
	Time time;
	int state;
} XPropertyEvent;

typedef struct {
	int type;
	unsigned int serial;
	Bool send_event;
	Display* display;
	Window window;
	Atom message_type;
	int format;
	union {
		char b[20];
		short s[10];
		long l[5];
	} data;
} XClientMessageEvent;

typedef struct {
	int type;
	Display* display;
	int request;
	int first_keycode;
	int count;
} XMappingEvent;

typedef union _XEvent {
	int type;
	XKeyEvent xkey;
	XButtonEvent xbutton;
	XMotionEvent xmotion;
	XConfigureEvent xconfigure;
	XConfigureRequestEvent xconfigurerequest;
	XDestroyWindowEvent xdestroywindow;
	XMapRequestEvent xmaprequest;
	XUnmapEvent xunmap;
	XPropertyEvent xproperty;
	XClientMessageEvent xclient;
	XMappingEvent xmapping;
} XEvent;

typedef struct {
	Pixmap background_pixmap;
	unsigned long background_pixel;
	Pixmap border_pixmap;
	unsigned long border_pixel;
	int bit_gravity;
	int win_gravity;
	int backing_store;
	unsigned long backing_planes;
	unsigned long backing_pixel;
	Bool save_under;
	long event_mask;
	long do_not_propagate_mask;
	Bool override_redirect;
	Colormap colormap;
	Cursor cursor;
} XSetWindowAttributes;

typedef struct {
	int x, y;
	int width, height;
	int border_width;
	Window sibling;
	Window above;
	int stack_mode;
} XWindowChanges;

typedef int (*XErrorHandler)(Display*, XErrorEvent*);
typedef Bool (*XEventPredicate)(Display*, XEvent*, XPointer);

#define ScreenCount(d)      ((d)->screen_count)
#define DefaultScreen(d)    ((d)->default_screen)
#define RootWindow(d, s)    ((d)->screens[s].root)
#define DefaultRootWindow(d) RootWindow((d), (d)->default_screen)
#define DefaultColormap(d, s) ((d)->screens[s].root)
#define DefaultDepth(d, s)  24
#define WhitePixel(d, s)    0x00ffffff
#define BlackPixel(d, s)    0x00000000
#define DisplayWidth(d, s)  ((d)->screens[s].width)
#define DisplayHeight(d, s) ((d)->screens[s].height)
#define ConnectionNumber(d) 1

typedef struct {
	Window root;
	int width;
	int height;
} StubScreen;

struct _XDisplay {
	int screen_count;
	int default_screen;
	StubScreen screens[8];
	int width, height;
};

Display* XOpenDisplay(const char* name);
int XCloseDisplay(Display* d);
Window XDefaultRootWindow(Display* d);
int XDisplayWidth(Display* d, int screen);
int XDisplayHeight(Display* d, int screen);
int XDefaultScreen(Display* d);
Colormap XDefaultColormap(Display* d, int screen);
unsigned long XWhitePixel(Display* d, int screen);
Atom XInternAtom(Display* d, const char* name, Bool only_if_exists);
int XChangeProperty(Display* d, Window w, Atom property, Atom type, int format, int mode,
                    const unsigned char* data, int nelements);
int XDeleteProperty(Display* d, Window w, Atom property);
int XGetWindowProperty(Display* d, Window w, Atom property, long offset, long length,
                       Bool delete, Atom req_type, Atom* actual_type, int* actual_format,
                       unsigned long* nitems, unsigned long* bytes_after,
                       unsigned char** prop_return);
Status XGetWindowAttributes(Display* d, Window w, XWindowAttributes* wa);
int XMapWindow(Display* d, Window w);
int XUnmapWindow(Display* d, Window w);
void XRaiseWindow(Display* d, Window w);
int XMoveWindow(Display* d, Window w, int x, int y);
int XResizeWindow(Display* d, Window w, int width, int height);
int XMoveResizeWindow(Display* d, Window w, int x, int y, int width, int height);
void XSetWindowBorderWidth(Display* d, Window w, int width);
void XSetWindowBorder(Display* d, Window w, unsigned long pixel);
int XConfigureWindow(Display* d, Window w, unsigned int mask, XWindowChanges* wc);
int XChangeWindowAttributes(Display* d, Window w, unsigned int mask, XSetWindowAttributes* attrs);
void XSetInputFocus(Display* d, Window w, int revert_to, Time time);
Bool XQueryPointer(Display* d, Window w, Window* root_ret, Window* child_ret, int* x, int* y,
                   int* win_x, int* win_y, unsigned int* mask);
Status XQueryTree(Display* d, Window w, Window* root_ret, Window* parent_ret, Window** children,
                  unsigned int* nchildren);
int XGrabKey(Display* d, int keycode, unsigned int modifiers, Window grab_window,
              Bool owner_events, int pointer_mode, int keyboard_mode);
int XUngrabKey(Display* d, int keycode, unsigned int modifiers, Window grab_window);
int XGrabButton(Display* d, unsigned int button, unsigned int modifiers, Window grab_window,
                Bool owner_events, unsigned int event_mask, int pointer_mode, int keyboard_mode,
                Window confine_to, Cursor cursor);
int XUngrabButton(Display* d, unsigned int button, unsigned int modifiers, Window grab_window);
int XGrabPointer(Display* d, Window grab_window, Bool owner_events, unsigned int event_mask,
                 int pointer_mode, int keyboard_mode, Window confine_to, Cursor cursor, Time time);
int XUngrabPointer(Display* d, Time time);
int XSendEvent(Display* d, Window w, Bool propagate, long event_mask, XEvent* ev);
int XSelectInput(Display* d, Window w, long mask);
XErrorHandler XSetErrorHandler(XErrorHandler handler);
int XSync(Display* d, Bool discard);
int XFlush(Display* d);
int XNextEvent(Display* d, XEvent* ev);
Bool XIfEvent(Display* d, XEvent* ev, XEventPredicate predicate, XPointer arg);
Status XGetClassHint(Display* d, Window w, XClassHint* ch);
Status XGetWMNormalHints(Display* d, Window w, XSizeHints* hints, long* supplied);
XWMHints* XGetWMHints(Display* d, Window w);
Status XGetWMProtocols(Display* d, Window w, Atom** protocols, int* count);
Status XGetTransientForHint(Display* d, Window w, Window* transient);
XModifierKeymap* XGetModifierMapping(Display* d);
int XFreeModifiermap(XModifierKeymap* map);
int XFree(void* data);
int XRefreshKeyboardMapping(XMappingEvent* ev);
KeyCode XKeysymToKeycode(Display* d, KeySym sym);
KeySym XStringToKeysym(const char* name);
Bool XParseColor(Display* d, Colormap cmap, const char* spec, XColor* color);
Status XAllocColor(Display* d, Colormap cmap, XColor* color);
void XWarpPointer(Display* d, Window src, Window dest, int src_x, int src_y, unsigned int src_w,
                  unsigned int src_h, int dest_x, int dest_y);
int XKillClient(Display* d, XID resource);
void XAllowEvents(Display* d, int mode, Time time);
int XFreeCursor(Display* d, Cursor cursor);
int XDefineCursor(Display* d, Window w, Cursor cursor);
Window XCreateSimpleWindow(Display* d, Window parent, int x, int y, unsigned int width,
                           unsigned int height, unsigned int border_width, unsigned long border,
                           unsigned long background);

/* test helpers, see stub_x.c */
void stub_reset(void);
void stub_fail_window_attributes(Window w);
void stub_fail_modifier_mapping(Bool fail);
void stub_fail_xinerama(Bool fail);
void stub_empty_xinerama(Bool empty);
void stub_unmap_keysym(KeySym sym);
Window stub_new_window(int x, int y, int width, int height);
void stub_set_pointer(int x, int y);
void stub_get_pointer(int* x, int* y);
Bool stub_window_mapped(Window w);
Bool stub_button1_grabbed(Window w);
void stub_window_geometry(Window w, int* x, int* y, int* width, int* height);
long stub_root_desktop(void);
int stub_atom(const char* name);
void stub_set_num_monitors(int count);
int stub_num_monitors(void);

#endif /* STUB_XLIB_H */
