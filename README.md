# rzwm

**rzwm** is a fork of [sxwm](https://github.com/uint23/sxwm) — a compact, tiling
window manager for X11 written in C — with two changes:

1. **Workspace cycling keybinds** — move to the next or previous workspace with
   a keybind instead of typing the workspace number.
2. **Dedicated workspaces per monitor** — every monitor keeps its own current
   workspace, so switching the workspace on monitor 1 never disturbs monitor 2.

Everything else — the layout engine, the configuration format, the patch
collection — is inherited from sxwm.

## Features

### Per-monitor workspaces

The workspace model follows dwm rather than sxwm:

* There are 9 global workspaces.
* Every monitor remembers the workspace it currently shows (`cur_ws[]`) and the
  one it showed before that (`prev_ws[]`).
* A window is visible exactly when the monitor it lives on (`c->mon`) is
  showing the workspace the window belongs to.
* Every monitor remembers the focused window per workspace
  (`workspaces[ws].mon_focused[mon]`), so switching back to a workspace
  restores the focus of the monitor that showed it.

Consequences:

* `mod + 1` (or any workspace binding) only changes the workspace of the
  focused monitor.
* A window that is moved to another workspace stays on its monitor and
  reappears when *that* monitor switches to the target workspace.
* Moving a window to another monitor (`move_next_mon` / `move_prev_mon`, or by
  dragging it) switches the target monitor to the window's workspace, so the
  window stays visible.
* `_NET_CURRENT_DESKTOP` reports the workspace of the focused monitor.
* `_RZWM_CURRENT_DESKTOPS` is a CARDINAL array with one workspace number per
  monitor, in Xinerama order. Status bars such as
  [rzbar](https://codeberg.org/rozodru/rzbar) use it to highlight the active
  workspace independently on every monitor.

### Iconified hidden workspaces

Windows on a workspace that is not shown by their monitor are not just moved
out of sight: they are properly iconified. On every workspace switch rzwm

1. sets the ICCCM `WM_STATE` of the windows left behind to `IconicState`,
2. adds the EWMH `_NET_WM_STATE_HIDDEN` hint, and
3. unmaps the windows.

Toolkits and applications (browsers, video players, games, ...) use these hints
to stop painting and pause animations, so windows on hidden workspaces consume
noticeably less CPU/GPU. When the workspace is shown again the windows are
mapped, `_NET_WM_STATE_HIDDEN` is removed and `WM_STATE` returns to
`NormalState`.

### Workspace cycling

Three new calls are available in the configuration file:

| Call                     | Description                                             |
|--------------------------|---------------------------------------------------------|
| `switch_next_workspace`  | Switch to the next workspace of the focused monitor      |
| `switch_prev_workspace`  | Switch to the previous workspace of the focused monitor  |
| `switch_previous_workspace` | Switch back to the previously shown workspace of the focused monitor |

Cycling wraps around, so `switch_prev_workspace` on the first workspace jumps
to the last one. The default configuration binds them to:

```
call : mod + bracketright : switch_next_workspace
call : mod + bracketleft : switch_prev_workspace
call : mod + backslash : switch_previous_workspace
```

## Building

Requirements: a C99 compiler, `libX11`, `libXinerama` and `libXcursor`.

```sh
make            # builds ./rzwm
sudo make install      # installs to /usr/local
make clean
```

`make install` places the binary in `/usr/local/bin/rzwm` and the default
configuration in `/usr/local/share/rzwmrc`.

## Configuration

rzwm reads the first configuration file it finds:

1. `$XDG_CONFIG_HOME/rzwmrc`
2. `$XDG_CONFIG_HOME/rzwm/rzwmrc`
3. `$HOME/.config/rzwmrc` — this is `~/.config/rzwmrc`
4. `/usr/local/share/rzwmrc` — installed by `make install`

So dropping a file at `~/.config/rzwmrc` is enough, no environment variable
needed. `~/.config/rzwmrc` is only skipped when `XDG_CONFIG_HOME` points
somewhere else that already contains an `rzwmrc` (entries 1 and 2 win over it).

A commented example configuration ships as [`default_rzwmrc`](default_rzwmrc).

### Workspace related directives

```sh
# switch the workspace of the focused monitor
workspace : mod + 1        : move 1
workspace : mod + shift + 1 : swap 1

# cycle through the workspaces of the focused monitor
call : mod + bracketright : switch_next_workspace
call : mod + bracketleft : switch_prev_workspace
call : mod + backslash : switch_previous_workspace
```

## Tests

The workspace logic is covered by a test harness that runs the window manager
against a stub Xlib, so no X server is required:

```sh
make test
```

The harness covers per-monitor switching, workspace cycling, per-monitor
focus, moving windows between workspaces and monitors, iconification of hidden
workspaces (`WM_STATE` / `_NET_WM_STATE_HIDDEN`), the
`_NET_CURRENT_DESKTOP` property, and that the shipped default configuration
parses without complaints.

## Layout

```
rzwm.c           the window manager
common.h         shared types, atoms and prototypes
parser.c         configuration file parser
utils.c          logging helpers
default_rzwmrc   example configuration
patches/         community patches (may need rebasing on top of rzwm)
tests/           stub Xlib and the test harness
```

## Credits

rzwm is based on sxwm by uint, which in turn took inspiration from dwm and
xmonad. See [`LICENSE`](LICENSE) for the license of the original project.
