#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include <X11/Xlib.h>

#include "common.h"
#include "parser.h"
#include "utils.h"

typedef enum { OPT_INT, OPT_BOOL, OPT_COLOR } OptionType;

typedef struct {
	const char* name;
	size_t offset;
	OptionType type;
	int min;
	int max;
} Option;

/* marker for "mod" in a binding, resolved after the whole file is parsed */
#define MOD_KEY_BIT (1u << 16)

static Binding* alloc_bind(Config* cfg, Binding bind);
static int append_rules(char** rules, char* value);
static FILE* open_config(char* path, size_t size);
static void parse_binding(Config* cfg, const char* key, char* value, int line);
static Bool parse_bool(const char* value, Bool* out);
static unsigned parse_combo(const char* combo, KeySym* keysym);
static Bool parse_int(const char* value, int min, int max, int* out);
static Bool parse_ws_action(const char* action, const char* verb, int* ws);
static KeySym parse_keysym(const char* key);
static char* strip(char* s);
static char* strip_comment(char* s);
static char* strip_option_comment(char* s);
static char* strip_quotes(char* s);

static const CommandEntry call_table[] = {
	{ "centre_window",             centre_window },
	{ "close_window",              close_focused },
	{ "decrease_gaps",             dec_gaps },
	{ "focus_next",                focus_next },
	{ "focus_prev",                focus_prev },
	{ "focus_next_mon",            focus_next_mon },
	{ "focus_prev_mon",            focus_prev_mon },
	{ "fullscreen",                toggle_fullscreen },
	{ "global_floating",           toggle_floating_global },
	{ "increase_gaps",             inc_gaps },
	{ "master_next",               move_master_next },
	{ "master_prev",               move_master_prev },
	{ "master_increase",           resize_master_add },
	{ "master_decrease",           resize_master_sub },
	{ "move_next_mon",             move_next_mon },
	{ "move_prev_mon",             move_prev_mon },
	{ "move_win_up",               move_win_up },
	{ "move_win_down",             move_win_down },
	{ "move_win_left",             move_win_left },
	{ "move_win_right",            move_win_right },
	{ "quit",                      quit },
	{ "reload_config",             reload_config },
	{ "resize_win_up",             resize_win_up },
	{ "resize_win_down",           resize_win_down },
	{ "resize_win_left",           resize_win_left },
	{ "resize_win_right",          resize_win_right },
	{ "switch_previous_workspace", switch_previous_workspace },
	{ "switch_next_workspace",    switch_next_workspace },
	{ "switch_prev_workspace",    switch_prev_workspace },
	{ "toggle_floating",           toggle_floating },
	{ "toggle_monocle",            toggle_monocle },
	{ "toggle_pin",                toggle_pin },
	{ NULL, NULL },
};

static const Option options[] = {
	{ "border_width",             offsetof(Config, border_width), OPT_INT, 0, 1000 },
	{ "floating_on_top",          offsetof(Config, floating_on_top), OPT_BOOL, 0, 0 },
	{ "focused_border_colour",    offsetof(Config, border_foc_col), OPT_COLOR, 0, 0 },
	{ "gaps",                     offsetof(Config, gaps), OPT_INT, 0, 10000 },
	{ "motion_throttle",          offsetof(Config, motion_throttle), OPT_INT, 1, 10000 },
	{ "move_window_amount",       offsetof(Config, move_window_amt), OPT_INT, 0, 10000 },
	{ "new_win_focus",            offsetof(Config, new_win_focus), OPT_BOOL, 0, 0 },
	{ "new_win_master",           offsetof(Config, new_win_master), OPT_BOOL, 0, 0 },
	{ "pinned_border_colour",     offsetof(Config, border_pin_col), OPT_COLOR, 0, 0 },
	{ "resize_master_amount",     offsetof(Config, resize_master_amt), OPT_INT, 0, 10000 },
	{ "resize_window_amount",     offsetof(Config, resize_window_amt), OPT_INT, 0, 10000 },
	{ "snap_distance",            offsetof(Config, snap_distance), OPT_INT, 0, 10000 },
	{ "unfocused_border_colour",  offsetof(Config, border_ufoc_col), OPT_COLOR, 0, 0 },
	{ "warp_cursor",              offsetof(Config, warp_cursor), OPT_BOOL, 0, 0 },
};

static Binding* alloc_bind(Config* cfg, Binding bind)
{
	for (int i = 0; i < cfg->n_binds; i++) {
		Binding* b = &cfg->binds[i];
		if (b->mods == bind.mods && b->keysym == bind.keysym) {
			if (b->type == TYPE_CMD)
				free(b->action.cmd);
			*b = bind;
			return b;
		}
	}

	if (cfg->n_binds >= MAX_BINDS)
		return NULL;

	Binding* b = &cfg->binds[cfg->n_binds++];
	*b = bind;
	return b;
}

static Bool parse_bool(const char* value, Bool* out)
{
	if (!strcasecmp(value, "true") || !strcasecmp(value, "yes") || !strcmp(value, "1")) {
		*out = True;
		return True;
	}
	if (!strcasecmp(value, "false") || !strcasecmp(value, "no") || !strcmp(value, "0")) {
		*out = False;
		return True;
	}
	return False;
}

static Bool parse_int(const char* value, int min, int max, int* out)
{
	char* end;
	errno = 0;
	long n = strtol(value, &end, 10);
	if (errno || end == value || n < min || n > max)
		return False;
	while (isspace((unsigned char)*end))
		end++;
	if (*end != '\0')
		return False;
	*out = (int)n;
	return True;
}

static Bool parse_ws_action(const char* action, const char* verb, int* ws)
{
	size_t n = strlen(verb);
	if (strncmp(action, verb, n))
		return False;
	const char* p = action + n;
	while (isspace((unsigned char)*p))
		p++;
	int value;
	if (!parse_int(p, 1, NUM_WORKSPACES, &value))
		return False;
	*ws = value - 1;
	return True;
}

static int append_rules(char** rules, char* value)
{
	char* save;
	for (char* item = strtok_r(value, ",", &save); item; item = strtok_r(NULL, ",", &save)) {
		item = strip_quotes(strip(item));
		if (!*item)
			continue;

		int i = 0;
		while (i < MAX_ITEMS && rules[i])
			i++;
		if (i == MAX_ITEMS || !(rules[i] = strdup(item)))
			return -1;
	}
	return 0;
}

void free_config(Config* cfg)
{
	for (int i = 0; i < cfg->n_binds; i++)
		if (cfg->binds[i].type == TYPE_CMD)
			free(cfg->binds[i].action.cmd);

	for (int i = 0; i < MAX_ITEMS; i++) {
		free(cfg->to_run[i]);
		free(cfg->should_float[i]);
		free(cfg->start_fullscreen[i]);
		free(cfg->open_in_workspace[i].name);
	}
	memset(cfg, 0, sizeof(*cfg));
}

static FILE* open_config(char* path, size_t size)
{
	const char* home = getenv("HOME");
	const char* xdg = getenv("XDG_CONFIG_HOME");
	const char* paths[] = { "%s/rzwmrc", "%s/rzwm/rzwmrc" };

	if (xdg) {
		for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); i++) {
			snprintf(path, size, paths[i], xdg);
			if (access(path, R_OK) == 0)
				goto found;
		}
	}
	if (!home) {
		wlog("HOME not set");
		return NULL;
	}

	snprintf(path, size, "%s/.config/rzwmrc", home);
	if (access(path, R_OK) == 0)
		goto found;

	snprintf(path, size, "/usr/local/share/rzwmrc");
	if (access(path, R_OK) == 0)
		goto found;

	wlog("No configuration file found");
	return NULL;

found:;
	FILE* f = fopen(path, "r");
	if (!f)
		wlog("Cannot open configuration %s: %s", path, strerror(errno));
	else
		wlog("Using configuration file %s", path);
	return f;
}

static void parse_binding(Config* cfg, const char* key, char* value, int line)
{
	char* action = strchr(value, ':');
	if (!action) {
		wlog("config:%d: %s missing action", line, key);
		return;
	}
	*action++ = '\0';
	action = strip(action);

	KeySym keysym;
	Binding bind = { 0 };
	bind.mods = parse_combo(strip(value), &keysym);
	if (keysym == NoSymbol) {
		wlog("config:%d: bad key in '%s'", line, value);
		return;
	}
	bind.keysym = keysym;

	if (!strcmp(key, "workspace")) {
		int ws;
		if (parse_ws_action(action, "move", &ws))
			bind.type = TYPE_WS_CHANGE;
		else if (parse_ws_action(action, "swap", &ws))
			bind.type = TYPE_WS_MOVE;
		else {
			wlog("config:%d: invalid workspace action '%s'", line, action);
			return;
		}
		bind.action.ws = ws;
	}
	else if (!strcmp(key, "bind") && *action == '"') {
		bind.type = TYPE_CMD;
		bind.action.cmd = strdup(strip_quotes(action));
		if (!bind.action.cmd) {
			wlog("config:%d: failed to parse command '%s'", line, action);
			return;
		}
	}
	else {
		bind.type = TYPE_FUNC;
		for (int i = 0; call_table[i].name; i++)
			if (!strcmp(action, call_table[i].name)) {
				bind.action.fn = call_table[i].fn;
				break;
			}
		if (!bind.action.fn) {
			wlog("config:%d: unknown function '%s'", line, action);
			return;
		}
	}

	if (!alloc_bind(cfg, bind)) {
		if (bind.type == TYPE_CMD)
			free(bind.action.cmd);
		wlog("config:%d: too many key bindings", line);
	}
}

static unsigned parse_combo(const char* combo, KeySym* keysym)
{
	unsigned mods = 0;
	char buf[MAX_ITEMS];
	if (snprintf(buf, sizeof(buf), "%s", combo) >= (int)sizeof(buf)) {
		wlog("Key combination too long: '%s'", combo);
		*keysym = NoSymbol;
		return 0;
	}
	for (char* p = buf; *p; p++)
		if (*p == '+' || isspace((unsigned char)*p))
			*p = '+';

	*keysym = NoSymbol;
	char* save;
	for (char* tok = strtok_r(buf, "+", &save); tok; tok = strtok_r(NULL, "+", &save)) {
		if (!strcmp(tok, "mod")) mods |= MOD_KEY_BIT;
		else if (!strcmp(tok, "shift")) mods |= ShiftMask;
		else if (!strcmp(tok, "ctrl")) mods |= ControlMask;
		else if (!strcmp(tok, "alt")) mods |= Mod1Mask;
		else if (!strcmp(tok, "super")) mods |= Mod4Mask;
		else {
			KeySym ks = parse_keysym(tok);
			if (ks == NoSymbol || *keysym != NoSymbol) {
				*keysym = NoSymbol;
				break;
			}
			*keysym = ks;
		}
	}
	return mods;
}

static KeySym parse_keysym(const char* key)
{
	KeySym ks = XStringToKeysym(key);
	if (ks != NoSymbol || !*key)
		return ks;

	char buf[64];
	size_t n = strlen(key);
	if (n >= sizeof(buf))
		n = sizeof(buf) - 1;

	/* try Capitalized */
	buf[0] = toupper((unsigned char)key[0]);
	for (size_t i = 1; i < n; i++)
		buf[i] = tolower((unsigned char)key[i]);
	buf[n] = '\0';
	if ((ks = XStringToKeysym(buf)) != NoSymbol)
		return ks;

	/* try UPPERCASE */
	for (size_t i = 0; i < n; i++)
		buf[i] = toupper((unsigned char)key[i]);
	buf[n] = '\0';
	if ((ks = XStringToKeysym(buf)) != NoSymbol)
		return ks;

	wlog("Unknown keysym '%s'", key);
	return NoSymbol;
}

int parse(Config* cfg)
{
	char path[PATH_MAX];
	FILE* f = open_config(path, sizeof(path));
	if (!f)
		return -1;

	char line[512];
	int lineno = 0, n_exec = 0;
	while (fgets(line, sizeof(line), f)) {
		lineno++;
		size_t len = strlen(line);
		if (len && line[len - 1] != '\n' && !feof(f)) {
			int ch;
			while ((ch = fgetc(f)) != '\n' && ch != EOF)
				;
			wlog("config:%d: line too long, ignored", lineno);
			continue;
		}

		char* s = strip(line);
		if (!*s || *s == '#')
			continue;

		char* sep = strchr(s, ':');
		if (!sep) {
			wlog("config:%d: missing ':'", lineno);
			continue;
		}
		*sep++ = '\0';
		char* key = strip(s);
		char* value = strip(sep);

		char** rules = NULL;
		if (!strcmp(key, "should_float")) rules = cfg->should_float;
		else if (!strcmp(key, "start_fullscreen")) rules = cfg->start_fullscreen;

		if (rules) {
			if (append_rules(rules, strip_comment(value)) < 0)
				goto error;
		}
		else if (!strcmp(key, "bind") || !strcmp(key, "call") || !strcmp(key, "workspace"))
			parse_binding(cfg, key, strip_comment(value), lineno);
		else if (!strcmp(key, "exec")) {
			if (n_exec >= MAX_ITEMS) {
				wlog("config:%d: too many exec commands", lineno);
				continue;
			}
			value = strip_quotes(strip_comment(value));
			if (!*value) {
				wlog("config:%d: empty exec command", lineno);
				continue;
			}
			if (!(cfg->to_run[n_exec++] = strdup(value)))
				goto error;
		}
		else if (!strcmp(key, "open_in_workspace")) {
			char* v = strip_option_comment(value);
			char* mid = strrchr(v, ':');
			if (!mid) {
				wlog("config:%d: open_in_workspace missing workspace", lineno);
				continue;
			}
			*mid++ = '\0';
			int ws;
			char* number = strip(mid);
			if (!parse_int(number, 1, NUM_WORKSPACES, &ws)) {
				wlog("config:%d: invalid workspace number '%s'", lineno, number);
				continue;
			}
			char* name = strip_quotes(strip(v));
			if (!*name) {
				wlog("config:%d: empty open_in_workspace name", lineno);
				continue;
			}
			int slot = 0;
			while (slot < MAX_ITEMS && cfg->open_in_workspace[slot].name)
				slot++;
			if (slot == MAX_ITEMS || !(cfg->open_in_workspace[slot].name = strdup(name)))
				goto error;
			cfg->open_in_workspace[slot].workspace = ws - 1;
		}
		else if (!strcmp(key, "master_width")) {
			int percent;
			char* v = strip_option_comment(value);
			if (!parse_int(v, 0, 100, &percent)) {
				wlog("config:%d: invalid master_width '%s'", lineno, v);
				continue;
			}
			float fraction = (float)percent / 100.0f;
			for (int i = 0; i < MAX_MONITORS; i++)
				cfg->master_width[i] = fraction;
		}
		else if (!strcmp(key, "mod_key")) {
			KeySym sym;
			unsigned mods = parse_combo(strip_option_comment(value), &sym);
			const unsigned allowed = Mod1Mask | Mod4Mask | ShiftMask | ControlMask;
			if (sym == NoSymbol && mods && !(mods & ~allowed))
				cfg->modkey = (int)mods;
			else
				wlog("config:%d: invalid mod_key '%s'", lineno, value);
		}
		else {
			size_t i;
			for (i = 0; i < sizeof(options) / sizeof(options[0]); i++) {
				if (strcmp(key, options[i].name))
					continue;
				char* field = (char*)cfg + options[i].offset;
				char* v = strip_option_comment(value);
				switch (options[i].type) {
				case OPT_INT: {
					int n;
					if (!parse_int(v, options[i].min, options[i].max, &n))
						wlog("config:%d: invalid %s '%s'", lineno, key, v);
					else
						*(int*)field = n;
					break;
				}
				case OPT_BOOL: {
					Bool b;
					if (!parse_bool(v, &b))
						wlog("config:%d: invalid %s '%s'", lineno, key, v);
					else
						*(Bool*)field = b;
					break;
				}
				case OPT_COLOR: *(long*)field = parse_col(v); break;
				}
				break;
			}
			if (i == sizeof(options) / sizeof(options[0]))
				wlog("config:%d: unknown option '%s'", lineno, key);
		}
	}

	/* "mod" is resolved last so mod_key may appear anywhere in the file */
	for (int i = 0; i < cfg->n_binds; i++)
		if (cfg->binds[i].mods & MOD_KEY_BIT)
			cfg->binds[i].mods = (cfg->binds[i].mods & ~MOD_KEY_BIT) |
			                     (unsigned)cfg->modkey;

	fclose(f);
	return 0;

error:
	wlog("config:%d: out of memory or rule limit exceeded", lineno);
	fclose(f);
	free_config(cfg);
	return -1;
}

static char* strip(char* s)
{
	while (*s && isspace((unsigned char)*s))
		s++;
	if (!*s)
		return s;
	char* end = s + strlen(s) - 1;
	while (end > s && isspace((unsigned char)*end))
		*end-- = '\0';
	return s;
}

static char* strip_comment(char* s)
{
	Bool quoted = False;
	for (char* p = s; *p; p++) {
		if (*p == '"')
			quoted = !quoted;
		else if (*p == '#' && !quoted) {
			*p = '\0';
			break;
		}
	}
	return strip(s);
}

/* colours start with '#', so only treat a whitespace-prefixed '#' as a comment */
static char* strip_option_comment(char* s)
{
	Bool quoted = False;
	for (char* p = s; *p; p++) {
		if (*p == '"')
			quoted = !quoted;
		else if (*p == '#' && !quoted && p != s && isspace((unsigned char)p[-1])) {
			*p = '\0';
			break;
		}
	}
	return strip(s);
}

static char* strip_quotes(char* s)
{
	size_t len = strlen(s);
	if (len >= 2 && s[0] == '"' && s[len - 1] == '"') {
		s[len - 1] = '\0';
		s++;
	}
	return s;
}

