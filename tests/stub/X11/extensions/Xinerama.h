#ifndef STUB_XINERAMA_H
#define STUB_XINERAMA_H

#include <X11/Xlib.h>

typedef struct {
	int screen_number;
	int x_org;
	int y_org;
	int width;
	int height;
} XineramaScreenInfo;

Bool XineramaIsActive(Display* dpy);
XineramaScreenInfo* XineramaQueryScreens(Display* dpy, int* number);

#endif /* STUB_XINERAMA_H */
