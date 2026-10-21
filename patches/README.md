This is where community patches live. They will have the tested commit version and patch.
To make a patch please add author name, date, a description of the patch, and the commit version it applies to.
To add the patch to the repo, please create a pull request for the patch file.

The patches were written against sxwm and their paths have been renamed to the
rzwm layout (`rzwm.c`, `rzwmrc`). Since rzwm changed the workspace handling
(per-monitor workspaces), the hunks touching the workspace code may need to be
rebased by hand.
