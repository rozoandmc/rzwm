/* Test harness for rzwm.
 *
 * It runs the window manager against a stub Xlib (tests/stub) so the
 * workspace logic can be exercised without a real X server.
 *
 * Build and run with: make test
 */

#define main rzwm_main
#include "../rzwm.c"
#undef main

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

static int failures = 0;
static int checks = 0;

#define CHECK(cond, ...) do {                                              \
	checks++;                                                            \
	if (!(cond)) {                                                        \
		failures++;                                                      \
		printf("  FAIL: ");                                            \
		printf(__VA_ARGS__);                                            \
		printf("  [%s:%d]\n", __FILE__, __LINE__);                     \
	}                                                                     \
	else {                                                                \
		printf("  ok:   ");                                            \
		printf(__VA_ARGS__);                                            \
		printf("\n");                                                   \
	}                                                                     \
} while (0)

static void map_window(Window w)
{
	XEvent ev = { 0 };
	ev.type = MapRequest;
	ev.xmaprequest.window = w;
	on_map_req(&ev);
}

/* the workspace a window was placed in, -1 when unknown */
static int window_workspace(Window w)
{
	Client* c = find_client(w);
	if (!c)
		return -1;
	return get_client_workspace(c);
}

static int window_monitor(Window w)
{
	Client* c = find_client(w);
	if (!c)
		return -1;
	return c->mon;
}

/* the ICCCM WM_STATE of a window, -1 when unset */
static long window_state(Window w)
{
	Atom actual;
	int format;
	unsigned long n = 0, after = 0;
	unsigned char* data = NULL;
	long state = -1;

	if (XGetWindowProperty(dpy, w, atoms[ATOM_WM_STATE], 0, 2, False, atoms[ATOM_WM_STATE],
	                       &actual, &format, &n, &after, &data) == Success && data) {
		if (n > 0)
			state = ((long*)data)[0];
		XFree(data);
	}
	return state;
}

static Bool window_hidden(Window w)
{
	return window_has_ewmh_state(w, atoms[ATOM_NET_WM_STATE_HIDDEN]);
}

/* the per-monitor desktop property, returns the number of entries */
static int monitor_desktops(long* out, int max)
{
	Atom actual;
	int format;
	unsigned long n = 0, after = 0;
	unsigned char* data = NULL;
	int count = 0;

	if (XGetWindowProperty(dpy, root, atoms[ATOM_RZWM_CURRENT_DESKTOPS], 0, MAX_MONITORS,
	                       False, XA_CARDINAL, &actual, &format, &n, &after, &data) == Success &&
	    data) {
		count = (int)n;
		if (count > max)
			count = max;
		for (int i = 0; i < count; i++)
			out[i] = ((long*)data)[i];
		XFree(data);
	}
	return count;
}

/* directory holding the sources */
static const char* project_dir(void)
{
#ifdef RZWM_TEST_DIR
	return RZWM_TEST_DIR;
#else
	return ".";
#endif
}

/* copy a file, returns 0 on success */
static int copy_file(const char* src, const char* dst)
{
	FILE* in = fopen(src, "r");
	if (!in)
		return -1;

	FILE* out = fopen(dst, "w");
	if (!out) {
		fclose(in);
		return -1;
	}

	char buf[512];
	size_t n;
	while ((n = fread(buf, 1, sizeof(buf), in)) > 0)
		fwrite(buf, 1, n, out);

	fclose(in);
	fclose(out);
	return 0;
}

int main(void)
{
	/* keep the harness away from the user configuration */
	setenv("HOME", "/tmp/rzwm-test-home", 1);
	unsetenv("XDG_CONFIG_HOME");

	stub_reset();
	setup();

	/* the stub cursor should not jump around while testing */
	cfg.warp_cursor = False;

	printf("\n== setup ==\n");
	CHECK(mon_cnt == 2, "two monitors detected");
	CHECK(cur_ws[0] == 0 && cur_ws[1] == 0, "both monitors start on workspace 0");

	long desktops[MAX_MONITORS] = { 0 };
	int desktop_count = monitor_desktops(desktops, MAX_MONITORS);
	CHECK(desktop_count == 2, "per-monitor desktop property has one entry per monitor");
	CHECK(desktops[0] == 0 && desktops[1] == 0,
	      "per-monitor desktop property starts both monitors on workspace 0");

	printf("\n== windows that vanish before they are managed are dropped ==\n");
	Window vanished = stub_new_window(0, 0, 100, 100);
	stub_fail_window_attributes(vanished);
	CHECK(add_client(vanished, False, 0, 0) == NULL,
	      "add_client rejects a window whose attributes cannot be read");
	CHECK(find_client(vanished) == NULL, "the vanished window was not added to a workspace");
	Bool managed_vanished = False;
	for (Client* c = managed_clients; c; c = c->managed_next)
		if (c->win == vanished)
			managed_vanished = True;
	CHECK(!managed_vanished, "the vanished window was not added to the managed list");

	printf("\n== modifier masks tolerate a broken modifier mapping ==\n");
	stub_fail_modifier_mapping(True);
	numlock_mask = 7;
	mode_switch_mask = 8;
	update_modifier_masks();
	CHECK(numlock_mask == 0 && mode_switch_mask == 0,
	      "a missing modifier mapping leaves no stale modifier masks");
	stub_fail_modifier_mapping(False);
	stub_unmap_keysym(XK_Num_Lock);
	numlock_mask = 9;
	update_modifier_masks();
	CHECK(numlock_mask == 0, "keycode 0 does not claim a modifier bit");
	stub_unmap_keysym(0);
	update_modifier_masks();

	printf("\n== windows open on the monitor holding the cursor ==\n");
	stub_set_pointer(100, 100);
	Window w1 = stub_new_window(0, 0, 800, 600);
	map_window(w1);

	stub_set_pointer(2000, 100);
	Window w2 = stub_new_window(1920, 0, 800, 600);
	map_window(w2);

	CHECK(window_monitor(w1) == 0, "first window landed on monitor 0");
	CHECK(window_monitor(w2) == 1, "second window landed on monitor 1");
	CHECK(window_workspace(w1) == 0, "first window is on workspace 0");
	CHECK(window_workspace(w2) == 0, "second window is on workspace 0");
	CHECK(stub_window_mapped(w1) && stub_window_mapped(w2), "both windows are mapped");
	CHECK(window_state(w1) == NormalState && window_state(w2) == NormalState,
	      "visible windows are in the normal state");
	CHECK(!window_hidden(w1) && !window_hidden(w2), "visible windows are not marked hidden");

	printf("\n== every monitor tiles its own windows ==\n");
	int x1 = 0, y1 = 0, gx1 = 0, gy1 = 0, x2 = 0, y2 = 0, gx2 = 0, gy2 = 0;
	stub_window_geometry(w1, &x1, &y1, &gx1, &gy1);
	stub_window_geometry(w2, &x2, &y2, &gx2, &gy2);
	CHECK(x1 >= 0 && x1 < 1920, "window of monitor 0 was tiled on monitor 0");
	CHECK(x2 >= 1920 && x2 < 3840, "window of monitor 1 was tiled on monitor 1");

	printf("\n== switching a workspace on one monitor leaves the other alone ==\n");
	mon_cur = 0;
	change_workspace(3);

	CHECK(cur_ws[0] == 3, "monitor 0 now shows workspace 3");
	CHECK(cur_ws[1] == 0, "monitor 1 still shows workspace 0");

	desktop_count = monitor_desktops(desktops, MAX_MONITORS);
	CHECK(desktop_count == 2, "per-monitor desktop property still has two entries");
	CHECK(desktops[0] == 3 && desktops[1] == 0,
	      "per-monitor desktop property reports the independent workspaces");
	CHECK(!stub_window_mapped(w1), "window of monitor 0 got unmapped");
	CHECK(stub_window_mapped(w2), "window of monitor 1 stayed mapped");
	CHECK(window_workspace(w1) == 0, "window of monitor 0 kept its workspace");
	CHECK(window_state(w1) == IconicState, "window of monitor 0 was iconified");
	CHECK(window_hidden(w1), "window of monitor 0 is marked hidden");
	CHECK(window_state(w2) == NormalState && !window_hidden(w2),
	      "window of monitor 1 is still normal");

	printf("\n== cycling through workspaces ==\n");
	change_workspace(0);
	CHECK(cur_ws[0] == 0, "monitor 0 back on workspace 0");
	CHECK(window_state(w1) == NormalState, "returned window is normal again");
	CHECK(!window_hidden(w1), "returned window is no longer marked hidden");

	switch_next_workspace();
	CHECK(cur_ws[0] == 1, "next moved monitor 0 to workspace 1");
	CHECK(cur_ws[1] == 0, "next did not touch monitor 1");

	switch_prev_workspace();
	CHECK(cur_ws[0] == 0, "prev moved monitor 0 back to workspace 0");

	switch_prev_workspace();
	CHECK(cur_ws[0] == NUM_WORKSPACES - 1, "prev wrapped around to the last workspace");

	switch_next_workspace();
	CHECK(cur_ws[0] == 0, "next wrapped around to the first workspace");

	for (int i = 0; i < NUM_WORKSPACES; i++)
		switch_next_workspace();
	CHECK(cur_ws[0] == 0, "a full cycle returns to the starting workspace");

	printf("\n== cycling on the second monitor is independent ==\n");
	mon_cur = 0;
	change_workspace(2);
	CHECK(cur_ws[0] == 2, "monitor 0 shows workspace 2");

	mon_cur = 1;
	switch_next_workspace();
	CHECK(cur_ws[1] == 1, "monitor 1 moved to workspace 1");
	CHECK(cur_ws[0] == 2, "monitor 0 stayed on workspace 2");

	switch_previous_workspace();
	CHECK(cur_ws[1] == 0, "switch_previous_workspace went back on monitor 1");
	CHECK(cur_ws[0] == 2, "switch_previous_workspace left monitor 0 alone");

	printf("\n== focus is tracked per monitor ==\n");
	Client* c1 = find_client(w1);
	Client* c2 = find_client(w2);
	CHECK(c1 && c2, "both clients are managed");

	/* the window of monitor 0 only takes focus once its workspace is shown */
	mon_cur = 0;
	change_workspace(0);
	CHECK(cur_ws[0] == 0, "monitor 0 shows workspace 0 again");

	mon_cur = 1;
	set_input_focus(c2, False, False);
	CHECK(get_focused() == c2, "monitor 1 focuses its own window");

	mon_cur = 0;
	set_input_focus(c1, False, False);
	CHECK(get_focused() == c1, "monitor 0 focuses its own window");
	CHECK(workspaces[0].mon_focused[0] == c1, "workspace 0 remembers the focus of monitor 0");
	CHECK(workspaces[0].mon_focused[1] == c2, "workspace 0 remembers the focus of monitor 1");

	/* focusing a window of another workspace is refused */
	change_workspace(2);
	mon_cur = 0;
	set_input_focus(c1, False, False);
	CHECK(get_focused() != c1, "a hidden window does not take the focus");

	printf("\n== moving a window to another workspace ==\n");
	mon_cur = 1;
	move_to_workspace(c2, 5);
	CHECK(window_workspace(w2) == 5, "window moved to workspace 5");
	CHECK(cur_ws[1] == 0, "monitor 1 keeps showing workspace 0");
	CHECK(!stub_window_mapped(w2), "window is hidden while its monitor shows another workspace");
	CHECK(window_state(w2) == IconicState, "hidden window is iconified");
	CHECK(window_hidden(w2), "hidden window is marked hidden");

	change_workspace_on(1, 5, True);
	CHECK(cur_ws[1] == 5, "monitor 1 now shows workspace 5");
	CHECK(stub_window_mapped(w2), "window shows up again");
	CHECK(window_state(w2) == NormalState && !window_hidden(w2),
	      "window is normal again when its workspace returns");
	CHECK(cur_ws[0] == 2, "monitor 0 was not disturbed");
	printf("\n== a window opens on the workspace of its own monitor ==\n");
	stub_set_pointer(2000, 100);
	Window w3 = stub_new_window(1920, 0, 800, 600);
	map_window(w3);
	CHECK(window_workspace(w3) == 5, "new window joined the workspace of monitor 1");
	CHECK(window_monitor(w3) == 1, "new window is on monitor 1");
	CHECK(stub_window_mapped(w3), "new window is mapped");

	printf("\n== moving a window to another monitor ==\n");
	mon_cur = 1;
	set_input_focus(c2, False, False);
	move_next_mon();
	CHECK(window_monitor(w2) == 0, "window moved to monitor 0");
	CHECK(window_workspace(w2) == 5, "window kept its workspace");
	CHECK(cur_ws[0] == 5, "monitor 0 shows the workspace of the window");
	CHECK(cur_ws[1] == 5, "monitor 1 kept showing workspace 5");

	printf("\n== the current desktop property follows the focused monitor ==\n");
	mon_cur = 0;
	change_workspace(4);
	CHECK(stub_root_desktop() == 4, "root property reports workspace 4");
	mon_cur = 1;
	change_workspace(6);
	CHECK(stub_root_desktop() == 6, "root property reports workspace 6");
	CHECK(cur_ws[0] == 4, "monitor 0 still shows workspace 4");

	printf("\n== windows opening on a hidden workspace are iconified ==\n");
	stub_set_pointer(100, 100);
	Window w4 = stub_new_window(0, 0, 800, 600);
	unsigned long desktop = 7;
	XChangeProperty(dpy, w4, atoms[ATOM_NET_WM_DESKTOP], XA_CARDINAL, 32, PropModeReplace,
	                (unsigned char *)&desktop, 1);
	map_window(w4);

	CHECK(window_workspace(w4) == 7, "window opened on workspace 7");
	CHECK(!stub_window_mapped(w4), "window on the hidden workspace is not mapped");
	CHECK(window_state(w4) == IconicState, "window on the hidden workspace is iconified");
	CHECK(window_hidden(w4), "window on the hidden workspace is marked hidden");

	change_workspace_on(0, 7, False);
	CHECK(stub_window_mapped(w4), "window is mapped when its workspace is shown");
	CHECK(window_state(w4) == NormalState && !window_hidden(w4),
	      "window is normal when its workspace is shown");

	printf("\n== the new calls can be bound ==\n");
	mkdir("/tmp/rzwm-test-home", 0755);
	FILE* rc = fopen("/tmp/rzwm-test-home/rzwmrc", "w");
	fputs("call : mod + bracketright : switch_next_workspace\n"
	      "call : mod + bracketleft : switch_prev_workspace\n", rc);
	fclose(rc);
	setenv("XDG_CONFIG_HOME", "/tmp/rzwm-test-home", 1);

	free_config(&cfg);
	init_defaults();
	CHECK(parse(&cfg) == 0, "configuration using the new calls parsed");

	Bool found_next = False, found_prev = False;
	for (int i = 0; i < cfg.n_binds; i++) {
		if (cfg.binds[i].type != TYPE_FUNC)
			continue;
		if (cfg.binds[i].action.fn == switch_next_workspace)
			found_next = True;
		if (cfg.binds[i].action.fn == switch_prev_workspace)
			found_prev = True;
	}
	CHECK(found_next, "switch_next_workspace is bound");
	CHECK(found_prev, "switch_prev_workspace is bound");
	cfg.warp_cursor = False;

	printf("\n== the shipped default config is valid ==\n");
	char default_rc[PATH_MAX];
	snprintf(default_rc, sizeof(default_rc), "%s/default_rzwmrc", project_dir());
	CHECK(access(default_rc, R_OK) == 0, "default_rzwmrc was found");
	CHECK(copy_file(default_rc, "/tmp/rzwm-test-home/rzwmrc") == 0,
	      "default_rzwmrc was copied to the test config");

	/* collect everything the parser complains about */
	const char* log_path = "/tmp/rzwm-test-home/parse.log";
	FILE* log = fopen(log_path, "w");
	CHECK(log != NULL, "the parse log could be opened");

	int saved_stderr = dup(fileno(stderr));
	if (log) {
		fflush(stderr);
		dup2(fileno(log), fileno(stderr));
	}

	free_config(&cfg);
	init_defaults();
	int parse_rc = parse(&cfg);

	fflush(stderr);
	if (saved_stderr >= 0) {
		dup2(saved_stderr, fileno(stderr));
		close(saved_stderr);
	}
	if (log)
		fclose(log);
	cfg.warp_cursor = False;

	CHECK(parse_rc == 0, "the default config parsed without errors");

	Bool complained = False;
	FILE* log_read = fopen(log_path, "r");
	if (log_read) {
		char l[512];
		while (fgets(l, sizeof(l), log_read))
			if (strstr(l, "unknown") || strstr(l, "bad key") ||
			    strstr(l, "missing") || strstr(l, "invalid"))
				complained = True;
		fclose(log_read);
	}
	CHECK(!complained, "the default config has no complaints");

	Bool default_next = False, default_prev = False, default_previous = False;
	for (int i = 0; i < cfg.n_binds; i++) {
		if (cfg.binds[i].type != TYPE_FUNC)
			continue;
		if (cfg.binds[i].action.fn == switch_next_workspace)
			default_next = True;
		if (cfg.binds[i].action.fn == switch_prev_workspace)
			default_prev = True;
		if (cfg.binds[i].action.fn == switch_previous_workspace)
			default_previous = True;
	}
	CHECK(default_next, "the default config binds switch_next_workspace");
	CHECK(default_prev, "the default config binds switch_prev_workspace");
	CHECK(default_previous, "the default config binds switch_previous_workspace");

	printf("\n== the config is read from ~/.config/rzwmrc ==\n");
	mkdir("/tmp/rzwm-test-home/.config", 0755);
	FILE* home_rc = fopen("/tmp/rzwm-test-home/.config/rzwmrc", "w");
	CHECK(home_rc != NULL, "the config in ~/.config was created");
	if (home_rc) {
		fputs("# a config in the home directory\n"
		      "gaps : 42\n"
		      "call : mod + bracketright : switch_next_workspace\n", home_rc);
		fclose(home_rc);
	}

	/* no XDG_CONFIG_HOME, so only the home directory can be used */
	unsetenv("XDG_CONFIG_HOME");

	log = fopen(log_path, "w");
	saved_stderr = dup(fileno(stderr));
	if (log) {
		fflush(stderr);
		dup2(fileno(log), fileno(stderr));
	}

	free_config(&cfg);
	init_defaults();
	parse_rc = parse(&cfg);

	fflush(stderr);
	if (saved_stderr >= 0) {
		dup2(saved_stderr, fileno(stderr));
		close(saved_stderr);
	}
	if (log)
		fclose(log);
	cfg.warp_cursor = False;

	Bool used_home = False;
	log_read = fopen(log_path, "r");
	if (log_read) {
		char l[512];
		while (fgets(l, sizeof(l), log_read))
			if (strstr(l, "/tmp/rzwm-test-home/.config/rzwmrc"))
				used_home = True;
		fclose(log_read);
	}
	CHECK(used_home, "the parser used ~/.config/rzwmrc");
	CHECK(cfg.gaps == 42, "the options of ~/.config/rzwmrc were applied");

	Bool home_next = False;
	for (int i = 0; i < cfg.n_binds; i++)
		if (cfg.binds[i].type == TYPE_FUNC && cfg.binds[i].action.fn == switch_next_workspace)
			home_next = True;
	CHECK(home_next, "the bindings of ~/.config/rzwmrc were applied");

	printf("\n== click-to-focus grabs follow X focus ==\n");
	Window ga = stub_new_window(10, 10, 200, 100);
	stub_set_pointer(100, 50);
	map_window(ga);
	Client* ca = find_client(ga);
	set_input_focus(ca, False, False);
	CHECK(focused_client == ca, "the first window owns X focus");
	CHECK(!stub_button1_grabbed(ga), "the focused window has no click-to-focus grab");

	Window gb = stub_new_window(1930, 10, 200, 100);
	stub_set_pointer(2020, 50);
	map_window(gb);
	Client* cb = find_client(gb);
	set_input_focus(cb, False, False);
	CHECK(focused_client == cb, "the window on monitor 1 owns X focus");
	CHECK(!stub_button1_grabbed(gb), "the newly focused window has no click-to-focus grab");
	CHECK(stub_button1_grabbed(ga), "the window on monitor 0 regains its grab");

	set_input_focus(ca, False, False);
	CHECK(focused_client == ca, "focus moving back to monitor 0 updates X focus");
	CHECK(!stub_button1_grabbed(ga), "the refocused window drops its grab");
	CHECK(stub_button1_grabbed(gb), "the window that lost focus regains its grab");

	move_next_mon();
	CHECK(window_monitor(ga) == 1, "the focused window moved to monitor 1");
	CHECK(focused_client == ca, "the moved window keeps X focus");
	CHECK(!stub_button1_grabbed(ga), "the moved window stays grab-free");

	printf("\n== invalid config values are rejected ==\n");
	FILE* strict_rc = fopen("/tmp/rzwm-test-home/.config/rzwmrc", "w");
	CHECK(strict_rc != NULL, "the strict config was created");
	if (strict_rc) {
		fputs("motion_throttle : 0\n"
		      "gaps : abc\n"
		      "new_win_focus : true # keep this enabled\n"
		      "focused_border_colour : #c0cbff # trailing comment\n"
		      "master_width : 60 # percent\n"
		      "workspace : mod + 2 : move 2\n"
		      "workspace : mod + 3 : move 3xyz\n"
		      "open_in_workspace : \"foo:bar\" : 2\n"
		      "open_in_workspace : \"baz\" : 9x\n"
		      "mod_key : super\n", strict_rc);
		fclose(strict_rc);
	}

	int saved_err = dup(fileno(stderr));
	int devnull = open("/dev/null", O_WRONLY);
	if (saved_err >= 0 && devnull >= 0)
		dup2(devnull, fileno(stderr));

	free_config(&cfg);
	init_defaults();
	parse_rc = parse(&cfg);

	fflush(stderr);
	if (saved_err >= 0) {
		dup2(saved_err, fileno(stderr));
		close(saved_err);
	}
	if (devnull >= 0)
		close(devnull);
	cfg.warp_cursor = False;

	CHECK(parse_rc == 0, "invalid values do not fail the whole config");
	CHECK(cfg.motion_throttle >= 1, "motion_throttle 0 was rejected");
	CHECK(cfg.gaps == 10, "non-numeric gaps keeps the default");
	CHECK(cfg.new_win_focus == True, "trailing comment does not disable a boolean");
	CHECK(cfg.border_foc_col != (long)WhitePixel(dpy, DefaultScreen(dpy)),
	      "trailing comment does not break a colour");
	CHECK(cfg.master_width[0] == 0.6f, "trailing comment does not break master_width");
	CHECK(cfg.modkey == Mod4Mask, "mod_key was applied");

	Bool ws_mod_resolved = False, bad_ws_bound = False;
	for (int i = 0; i < cfg.n_binds; i++) {
		Binding* b = &cfg.binds[i];
		if (b->type == TYPE_WS_CHANGE && b->action.ws == 1 && b->mods == cfg.modkey)
			ws_mod_resolved = True;
		if (b->type == TYPE_WS_CHANGE && b->action.ws == 2)
			bad_ws_bound = True;
	}
	CHECK(ws_mod_resolved, "mod was resolved against a later mod_key");
	CHECK(!bad_ws_bound, "a workspace action with trailing garbage was rejected");

	Bool quoted_rule = False, bad_rule = False;
	for (int i = 0; i < MAX_ITEMS; i++) {
		WorkspaceRule* r = &cfg.open_in_workspace[i];
		if (!r->name)
			continue;
		if (!strcmp(r->name, "foo:bar") && r->workspace == 1)
			quoted_rule = True;
		if (!strcmp(r->name, "baz"))
			bad_rule = True;
	}
	CHECK(quoted_rule, "a quoted colon in an app name was preserved");
	CHECK(!bad_rule, "an out-of-range workspace rule was rejected");

	printf("\n== Xinerama results are clamped and validated ==\n");
	stub_set_num_monitors(MAX_MONITORS + 8);
	update_mons();
	CHECK(mon_cnt == MAX_MONITORS, "monitor count is clamped to MAX_MONITORS");
	CHECK(mons[MAX_MONITORS - 1].x == mons[MAX_MONITORS - 2].x + mons[MAX_MONITORS - 2].w,
	      "the last kept monitor has valid geometry");
	CHECK(mon_index(MAX_MONITORS + 8) == MAX_MONITORS - 1, "monitor indices are clamped to the live range");

	stub_fail_xinerama(True);
	update_mons();
	CHECK(mon_cnt == 1, "a NULL Xinerama query falls back to one monitor");
	CHECK(mons[0].w == scrw && mons[0].h == scrh, "the fallback monitor covers the screen");
	stub_fail_xinerama(False);

	stub_empty_xinerama(True);
	update_mons();
	CHECK(mon_cnt == 1 && mons[0].w == scrw, "an empty Xinerama result falls back to one monitor");
	stub_empty_xinerama(False);

	printf("\n== clients are reassigned after a monitor is removed ==\n");
	stub_set_num_monitors(2);
	update_mons();
	Window hp = stub_new_window(1930, 10, 200, 100);
	stub_set_pointer(2020, 50);
	map_window(hp);
	Client* hc = find_client(hp);
	CHECK(hc && hc->mon == 1, "the window opened on the second monitor");
	move_to_workspace(hc, 0);
	change_workspace_on(1, 0, False);
	set_input_focus(hc, False, False);
	CHECK(mon_cur == 1, "focus is on the second monitor");

	stub_set_num_monitors(1);
	update_mons();
	CHECK(mon_cnt == 1, "the removed monitor is gone");
	CHECK(hc->mon == 0, "the client was reassigned to a live monitor");
	CHECK(mon_cur == 0, "the current monitor index was clamped");
	CHECK(workspace_of_mon(hc->mon) == cur_ws[0], "workspace lookup stays in range");
	centre_client(hc);
	CHECK(hc->x >= 0 && hc->x < scrw, "centering uses the reassigned monitor");
	stub_set_num_monitors(2);
	update_mons();

	printf("\n== mutual transients do not recurse forever ==\n");
	Window t1 = stub_new_window(10, 10, 200, 100);
	Window t2 = stub_new_window(1930, 10, 200, 100);
	stub_set_pointer(100, 50);
	map_window(t1);
	stub_set_pointer(2020, 50);
	map_window(t2);
	Client* ta = find_client(t1);
	Client* tb = find_client(t2);
	CHECK(ta && tb, "both transient windows were managed");

	ta->trans_for = t2;
	tb->trans_for = t1;
	move_to_workspace(ta, 0);
	CHECK(window_workspace(t1) == 0 && window_workspace(t2) == 0,
	      "both dialogs start on workspace 0");
	move_to_workspace(ta, 5);
	CHECK(window_workspace(t1) == 5 && window_workspace(t2) == 5,
	      "mutual transients move together without recursing forever");

	printf("\n%d checks, %d failures\n", checks, failures);
	return failures ? 1 : 0;
}
