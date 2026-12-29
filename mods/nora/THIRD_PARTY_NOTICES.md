# Notices

Nora is built on the kit base (`src/kitbase/`, shared by the author's character kits). Its hit-result layout, the hooked
game functions and their instruction guards, the entity descriptor lookup and the scene-graph position read are taken from
**Helldiver Survival Rework 0.3.2** by enochlophobianumerophobia (https://hf-mod.com/Mods/Details/14), MIT licensed: its
licence is kept in LICENSE-Helldiver-Survival-Rework.txt. The head scene-graph node (90) comes from Scope of Authority's
Apex knockdown notes. Their research in turn used **HD2Runtime by SkyeShade** (https://github.com/SkyeShade/HD2Runtime).

Her jumps set her speed through the function HD2Runtime's `add_velocity` research names; the airborne flag and the jump
events are this project's own findings (JumpTest, Launch Probe).

Her view is the camera's pose as **Apache - Rise Above** by RSNLRiggs (after Khi) reads it, used with permission. The
settings rows use **Mod Options Menu** by CowboyBingus (0BSD) through its public API. The HUD uses HD2Runtime's public overlay
API, and its skill panel follows the stratagem list through **HD2Runtime**'s slot overlay (internal modules).

The marks over enemies: parts adapted from **Chef Shared Loader by Th3chef**
(https://github.com/Th3chef/Chef-Shared-Loader): finding the view camera, projecting a world point to the screen and the
behind-the-camera check, used with Th3chef's permission. None of the loader itself is included.

Nora is a character of Strinova (iDreamSky). This is an unofficial fan mod; no character model, art or sound of that game is
included. The icons are drawn for this mod, and her spirits are drawn by its own shaders (`shaders/`).
