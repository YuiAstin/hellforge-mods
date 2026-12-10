# Notices

Portals is built on the author's kit base (`src/kitbase/`). Its entity descriptor lookup and the scene-graph position
read are taken from **Helldiver Survival Rework 0.3.2** by enochlophobianumerophobia (https://hf-mod.com/Mods/Details/14),
MIT licensed: its licence is kept in LICENSE-Helldiver-Survival-Rework.txt. Their research in turn used **HD2Runtime by
SkyeShade** (https://github.com/SkyeShade/HD2Runtime). The teleport uses the game's own position and velocity setters,
as the LIFT-182 Warp Pack calls them.

The portal frames: parts adapted from **Chef Shared Loader by Th3chef** (https://github.com/Th3chef/Chef-Shared-Loader):
finding the view camera, projecting a world point to the screen and the behind-the-camera check, used with Th3chef's
permission. None of the loader itself is included. The HUD draws through HD2Runtime's public overlay API.

The icons are the author's own drawings. No game art is included: the mine under each portal is the game's own model,
loaded from the game at runtime.

This is an unofficial fan mod for Helldivers 2 (Arrowhead Game Studios).
