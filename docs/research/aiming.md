# How the game aims a shot (build 25480438)

<!-- diataxis: reference -->

A gun's shot leaves its muzzle the way the muzzle points. The game draws no line from the muzzle to the crosshair when
it fires; the body's animation is what turns the gun toward the crosshair. A kit that fires a shot of its own with no
gun has to find the crosshair's point itself and fly to it.

Tags: [code] read from the game.dll dump's decompile; [played] seen in a session's log; [guess] inferred, not checked.

## Firing

| Step | Where | Tag |
|---|---|---|
| The shot's pose is the weapon unit's fire node in the world (`UnitWorldPose`, Unit table +0x90; the node is the weapon record's `fire_node`, "muzzle") | `ProjectileFire`, game.dll+0x6128B0 | [code] |
| Its direction is that pose's own. Nothing in the function casts a ray or reads a target point | same | [code] |
| For a Helldiver's gun the pose is moved from the drawn unit to the simulated one: out of the owner's root pose, into the Motion record's position (0xA4 bytes per index) and the Rotation record's turn (0x298 bytes per index) | same, when the owner is in the AvatarManager's map | [code] |

## What points the gun

| Who | How | Tag |
|---|---|---|
| A mount (a turret on a vehicle, a Pelican's gun) | Two animation variables set from a yaw and a pitch, and the unit's aim constraint target moved to a point: `UnitAnimationFindConstraintTarget` and `SetConstraintTargetPosition` (Unit table +0x228 and +0x248). game.dll+0x5AEFA0, from the Mount manager's update 0x5ACB20 | [code] |
| An entity looking at another | The same constraint target, set to the target's aim node. game.dll+0x7C8840 | [code] |
| The Helldiver | Its machine has `aim_horizontal` and `aim_vertical` and aim states that blend poses by them. No caller that sets a constraint target on the Helldiver was found in 0xA50000 to 0xAB0000 | [guess] |

The Helldiver's gun is therefore aimed by angles, not at a point. This fits the game's two reticles: the dot at the
screen's centre and the circle where the gun really points. [guess]

## The camera's line

| Fact | Where | Tag |
|---|---|---|
| The camera's pose is a 4x4 at World + 0x230920: rows right, forward, up, position. Forward is the centre dot's direction | [game-notes.md](game-notes.md) | [played] |
| The game keeps a camera record at `[game.dll+0x346D560]`: a position at +0x1C and a vector at +0x3C. The ping's ray runs from the position to the position plus the vector | game.dll+0xA48630, calling the ray request 0x175CA60 | [code] |

## A ray along the crosshair

A ray from the camera along its forward meets these before the target. A kit's aim has to pass them over.

| What the ray meets | Why | Tag |
|---|---|---|
| Zone faces some 2 m over the ground across a whole area (`FILTER_ZONE`) | A third-person camera sits above them and looks down through them | [played] Loreley's aim; Lappland 0.2.0 |
| Leaves (`FILTER_FOLIAGE`) | A look goes through them | [played] |
| The Helldiver's own unit, and the units of what it holds | A melee weapon held up sits on the camera's line; a weapon copy has the base's physics | [guess] for the held weapon |
| Anything nearer the camera than the Helldiver is along the line | The target is beyond her | by geometry |

The kit base's `FirstWall` is a sight check and stops on zone faces and held weapons. Lappland 0.2.0 used it for her
aim: 20 of 32 logged shots took the nearest point its code allowed, 4 m from the camera and beside her head, and flew
up and to the right. What stopped those rays was not logged. [played] `CrosshairStop` in `mods/lappland/src/lappland.c`
is the ray that passes these over.

## Where a kit's own shot starts

| Way | What the player sees | Tag |
|---|---|---|
| From her chest to the crosshair's point (Lappland 0.2.1) | Right for a far point. She stands left of the screen's centre, so the shot crosses the screen to the right: 1 to 6 degrees off the camera's line for a point 12 to 45 m from her, 11 to 32 degrees for a point 1.6 to 4.5 m from her | [played] |
| Along the camera's line, starting beside her where the line passes her (Lappland 0.2.2) | The shot recedes straight into the screen's centre and meets what the centre is on, at any distance. It starts some 0.7 m off her chest, at her sword shoulder | [guess] until played |

In that session the camera sat about 3.5 m behind her on level looks and nearer on steep ones. [played]
