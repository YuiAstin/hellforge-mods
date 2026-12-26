# Game Bridge: the menus, with the game in the background

No table of button places is kept: a screen is read from a screenshot and clicked where the button is, so a patch that
moves a button breaks nothing. Places are parts of the game's picture, 0 to 1 across and down, the same at any size.

1. `menu <n>` opens a ship screen (5 armory, 22 weapon customization without a weapon; see `Menu` in the source).
2. `shot <name> [width]` saves the game's own picture (shots\<n>-<name>.jpg), whatever window is in front.
3. `cursor <x> <y>` moves the menus' pointer (the button under it lights up); `click <x> <y>` presses the left button there.
4. `key <name> [ms]` for the keys a screen shows (Q/E tabs, Z/C groups, R, TAB, ESC back); `wheel <notches>` scrolls a list.

Checked 2026-12-26 with another program in front: armory > PRIMARY (click 0.32 0.46) > the weapon list > CUSTOMIZE
(click 0.705 0.873, with a weapon chosen) > the attachments screen; tabs with E and Q; ESC back. In a mission: move,
turn, aim (RMB), fire (LMB), and `aim <entity>` to point at an enemy.

`unfocus` gives the front back to the desktop; `focus` takes it (only to compare with a person's own input).
