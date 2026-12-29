# Custom animations and in-game audio: findings

> Copied from the working notes of 2026-12-28/29. The probes, tools and pictures it names (`probes/animation-test`,
> `probes/engine-sound-test`, `probes/objective-test`, `audio-tools/`, the `.jpg` and `.tsv` files) are on Yui's PC and not in this repository yet.

2026-12-28, game build 25480438, HellForge 0.5.0-beta. Each point says how it is known:
**[game]** seen or recorded in the running game this time, **[earlier]** proven in game by one of your own mods,
**[read]** read from the game's code or data only.

## Short version

- **Your own sounds can play in the game's own sound engine.** [game] The probes were silent because the example mixers
  send to an output bus that sits at -96 dB. With a normal bus in the sound, a test tone came out at full level,
  and in a mission it had direction and faded with distance.
- **Any game animation can be played with one call** (an event). [game] A cheer and push-ups were triggered that way.
- **Your own clip has to go into the state machine** (as Swing Probe does [earlier]). Playing one directly on a
  Helldiver showed nothing. [game]

## Audio

### Why your own sounds were silent
| Step | Result |
|---|---|
| Loading a HellForge-built bank (`LoadBankMemoryCopy`) | OK. The game's own banks go through the sister call `LoadBankMemoryView` [game; read] |
| Posting on an object the engine doesn't know | The sound ends after 8 ms [game] |
| Posting on a registered object | Runs its full 1.5 s, but is silent [game] |
| The same bank with another output bus written into the sound | **Audible** [game] |

The mixers `0x2D200575` (the example in HellForge's docs) and `0x297CD954` (the hellbomb one) send to bus `78DBF1F3`,
which the init bank sets to -96 dB. Only 9 of the sounds whose route I could follow end there. [read]
Their distance curve also reaches silence at only 4 m. [read]

Output buses, measured with a 5-note tone recorded from the game's process alone [game]:

| Bus | Level | Used by |
|---|---|---|
| `78DBF1F3` | nothing found | the two example mixers |
| `577F56AC` | -17 dBFS | many weapon sounds |
| `19AA6C51`, `17705D3E` | -9 dBFS (about full level) | parents of most effects |

`audio-tools/proof-own-sound-in-game-engine.wav` is the `19AA6C51` recording (the notes start at about 2.1 s).

### How to do each thing
- **Find:** `sound-events-by-bank.tsv` lists 12,966 entries (10,030 different events) with bank and output bus. [read]
  The bus is blank where I could not follow the route.
- **Trigger a game sound:** post its event on a unit's sound source, as Hoshino and Macchiato do. Its bank must be
  loaded. [earlier]
- **Add your own:** `audio-tools/make_sound_bank.py` turns WAVs into a bank with a chosen bus and hearing range. The mod
  loads it once (`LoadBankMemoryCopy`) and posts the event the normal way: the plugin's post on a unit's sound source.
  On the Helldiver it came out at -9 dBFS. [game]
- **Replace:** hook the engine's `PostEvent` and swap the event id. Swapped events played the tone, and it was absent
  without a swap. `EC3F0734` was swapped exactly once, at the shot. The other three events caught around a shot may
  belong to other things nearby. [game]

### In a mission (engine-sound-test 0.2.0 and 0.3.0, no crashes) [game]
Positions relative to the Helldiver, bank with a 100 m range:

| Tone at | Left ear | Right ear |
|---|---|---|
| 10 m left | -7 dBFS | not found |
| 10 m right | not found | -6 dBFS |
| 10 m ahead / behind | -11 | -12 |
| 40 m right | not found | -16 |
| 80 m right | not found | -34 |

Traps:
- The sound engine's positions are (x, **height**, y).
- Sounds need the mixer's 3D flag. Without it they fade with distance but have no direction. The script sets it.
- When a mod calls the engine's `PostEvent` itself, on the Helldiver's own source, it is silent. Use the plugin's post
  (it registers the source), or register an object of your own.

### First real example: Ascalon 0.7.12 [game]
`HellForge/mods/ascalon/src/as_sound.h` builds the bank in memory from the mod's `sounds` folder, so players can still
drop in their own WAVs. It loads the bank once in the mission and plays the clash on bus `19AA6C51` at her Helldiver.
Windows is only the fallback.

| Sliders | Test tone, left ear |
|---|---|
| Master 100 %, SFX 100 % | -21.4 dBFS |
| SFX 30 % | -31.9 |
| Master 30 % | -31.9 |

So both sliders act by themselves; a mod must not also multiply by them. The clash was set off by a test trigger, not by a
real parry. Backup of 0.7.11: `backups/ascalon-0.7.11-before-engine-sound`.

### Not tested
Multiplayer, and HellForge's `sounds` spec with another mixer. It needs a root mixer on a live bus; two candidates,
`0x0116968A` (game_init) and `0x37CD799F` (a SEAF voice bank), are untried.

## Animations

### How the game does it
A unit has a *state machine*: layers of states, each playing or blending clips. *Events* move it between states and
*variables* steer blends. The Helldiver's machine is `4D1C334D294DFA97`; `anim_names.h` (your Anim Log Probe) names its
events.

### What works
| Want | Way | Known |
|---|---|---|
| Play a game animation | send its event: `game.dll+0x808810` (manager, entity, event, 0, 1), as Blaze does | [game] `emote_cheer`, `emote_pushup` |
| Your clip on a Helldiver, as its own gesture | `own_gesture.h`, see below | [game] |
| Your clip on a Helldiver, in place of a game clip | ship the clip in a patch, point a state's clip list at it while needed | [earlier] Swing Probe |
| Animated weapon or prop | HellForge's `animations` data spec (own bones, clips, states) | [earlier] Hoshino, Mostima, Hina |

`emote_cancel` / `emote_exit` were used to end emotes. `action_salute_immediate` showed no salute, but the Helldiver was
still in the drop pod.

### What does not work (this answers Swing Probe's "mode 2")
- `UnitCrossfadeAnimation` on the Helldiver, layer 0: nothing visible, with your clip or a game clip, both confirmed
  loaded. [game]
- **Playing a clip that is not loaded crashes the game.** [game] Check first with `exe+0x5F2160`.
- Switching the state machine off froze the pose, and my "on" call did not bring it back: the cheer no longer showed.
  Don't use it. [game] My tries on layers 1 and 20 came after that, so they prove nothing.
- `UnitCrossfadeAnimationSetTime` is not mapped by name on this build; calling it unchecked crashes. Use
  `exe+0x201130`. [game]

## Your clip as its own Helldiver gesture (2026-12-28, `probes/animation-test` 0.5.0)
Nothing is replaced: `yui_swing` is gesture number 333 beside the game's 332. The code is `src/own_gesture.h`, the same for
Helldivers and SEAF: `GestureAdd(&g_diver, "yui_swing", clip)`, `GestureFrame(&g_diver)`, `GesturePlay(&g_diver, entity, "yui_swing")`.
A clip made for the Helldiver needs no conversion.

- **[game]** The swing showed standing (several times) and while moving, and she returned to normal each time. The
  game's salute and push-ups still played. No crash in two sessions. Pictures: `diver-animations/`.
- **[game]** With W held she kept travelling through the swing (about 15 m over the walk). The clip takes the whole body, legs too,
  so her feet do not step.
- **How it differs from SEAF:** gestures are on layer 8, not 2. The model is the salute, not the wave, because the Helldiver's wave
  only drives the upper body (mask 40). The salute normally holds, so the new gesture ends with `exit_emote`. Only layer 8 reacts
  to the salute, so no other layer has to change. [read]
- **Blaze and Swing Probe** edit other layers in place, and those layers do not move, so they should not be disturbed. [read]
- **[offline]** On a saved copy, with one and with five gestures added: all 2,380 old states unchanged, no event lost.
- All Helldivers share the set, so each has the gesture, and only the one sent the event plays it.
- **Not shown:** bone angles were not measured on the Helldiver (the recorder did not find her bones by name). Firing during
  the swing was tried once, but the pictures do not show whether it fired. Not tested: other stances, a second mission in the same
  session, on the ship, multiplayer.

## Masks: moving only part of the character (2026-12-28, `probes/animation-test` 0.6.0)
**Each layer is laid over the ones below it, bone by bone.** A state names a mask, and the mask holds one weight per bone: 1 takes
the state's clip, 0 keeps the pose from the layers below, in between mixes them. Mask -1 means every bone.

| What | Where |
|---|---|
| A state's mask number | state +0x6C (-1: whole body) |
| How many masks the set has | set +0x1C: 80 on the Helldiver, 5 on SEAF |
| The mask table | set +0x20: a count, then each mask's offset; a mask is a bone count, then a float for each bone |
| Bone order | the skeleton's own bone list (90 on the Helldiver, 88 on SEAF) |

The places are [read] in the code that starts a state (`exe+0x54B490`) and in the files. All weights by bone name:
`diver-animations/helldiver-masks.tsv` and `seaf-animations/seaf-masks.tsv`.

**Useful Helldiver masks**

| Mask | Moves | Seen on the swing while walking |
|---|---|---|
| -1 | everything | legs follow the clip, she slides [game] |
| 40 | upper body, spine at 0.2 / 0.4 so it blends into the hips (1,003 of 2,380 states) | swing plays, legs keep stepping [game] |
| 79 | upper body, spine at full weight | swing plays; legs were out of view [game] |
| 41 | left arm | only the left arm moves, the right keeps the gun [game] |
| 38 | right arm and weapon | only the right arm swings, legs keep stepping [game] |
| 16 | hips, spine, chest, head, legs; no arms | arms kept the gun; the rest was not clear in the pictures |

SEAF masks: 0 right arm; 1 upper body (spine 0.1 / 0.2); 2 nothing; 3 a small set without arms, legs or spine; 4 spine and chest. [read]

- **For own gestures:** `GestureAddMasked(&g_diver, "yui_swing_40", clip, 40)`. The same clip was added six times this way, five of
  them with a mask. No crash. Pictures: `diver-animations/masks-same-swing.jpg` (rows: -1, 79, 40, 41, 38, 16, the game's wave).
- **Correction:** Swing Probe's notes, and an earlier version of this file, call mask 40 "only the right hand". It is the upper body.
- A mask that leaves out the root bone also leaves the state's root setting (state +0x64) unused. [read]
- A mask of our own should be possible by adding to the table the same way as gestures. Not tried.

### Memory limit on adding gestures: fixed (0.7.0)
In one session the SEAF gesture was not added: the additions had to lie within 4 GB above the set, and the largest free gap there
was 64 KB for about 1 MB needed.

- **Fix:** the whole SEAF set is copied, anywhere in memory, with the gestures added, and each new trooper is given the copy. The game
  passes a new unit its set in one function, `exe+0x1B3950` (second argument); that is hooked. The game's own set is not touched.
- **Setup:** call `GestureHook()` once, when the game's code is ready. The rest of the calls are the same.
- **[game]** Two sessions: the swing played on a trooper both times, bones within 0-1.1 degrees of the clip. The wave played too (seen in
  the first; plants hid the second). No crash, also none on closing the game.
- **Helldiver:** still changed in place, which keeps Blaze's swing edits working. If there is no gap she gets a copy too, from
  her next spawn. Forced on in one session: her swing (mask 40) and the salute played. Blaze's edits would miss that copy. [read]
- **[offline]** Copies with 1 and with 32 gestures: all old states unchanged, the original not touched.
- Troopers that exist before the mod starts do not have the gesture. The memory shortage itself did not come back while testing, but
  the copy no longer depends on it. Not tested: a second mission in the same session.

## SEAF animations (2026-12-28, `probes/animation-test` 0.4.0)
SEAF have their own state machine, named as the trooper, `75F7E96AF7DCD303` (14 layers; layer 2 holds the gestures),
and their own skeleton: 88 bones, against 90 on a Helldiver. No clip is shared between the two.

| Want | Way | Known |
|---|---|---|
| Play a game gesture on a SEAF | the same event call as for a Helldiver, with the trooper's entity | [game] |
| Wave / salute / end the salute | `action_wave_01` / `action_salute_01` / `action_salute_exit` | [game] |
| Your clip on a SEAF | convert it with `seafclip.py`, ship it in a patch, write its id over a gesture state's clip, send that gesture | [game] |

- **Gestures:** 54 were sent to one trooper without a crash. `seaf-animations/all-gestures.jpg` has two pictures of each and
  `all-gestures.tsv` the event ids. Pictures 95-108 are partly hidden. Most events have no known name.
- **Your clip:** Swing Probe's chainsaw swing, in the wave's state (layer 2, state 105). Recorded bone rotations matched the
  clip to 0.3-1.5 degrees through the swing, on a trooper held in place and on one moving freely. Writing the old id back
  brought the wave back.
- **The swap is for every ordinary trooper at once**, since they share the state machine. Shining has her own copy. [read]
  Choosing a gesture the game rarely uses limits it, as only the trooper sent the event plays it.
- **Converting:** the 68 bones both skeletons have, matched by name. Rotations come from your clip, bone lengths stay the SEAF's. The file
  writer rebuilt 3,057 game clips byte for byte.

### Your clip as its own gesture (nothing replaced)
`probes/animation-test/src/own_gesture.h` (`seaf_gesture.h` when tested) adds a new gesture with its own name, and the game's gestures all stay:
`GestureAdd(&g_seaf, "yui_swing", clip)` once, `GestureFrame(&g_seaf)` every frame, `GesturePlay(&g_seaf, entity, "yui_swing")` to play it.

- **How:** it builds a larger copy of the gesture layer and the event list in memory, then points the animation set at the copies.
  The new gesture is one more state at the end, made from the wave's: it plays once and returns to normal.
- **[game]** One gesture added to the 176 there. The swing played twice on one trooper, bones within 0.1-1.2 degrees of the clip on
  the first; the wave and salute played normally in between. No crash. Pictures: `seaf-animations/own-gesture-beside-the-games.jpg`
  (rows: swing, wave, salute, swing).
- **[offline]** On a saved copy of the set, with one and with five gestures added: every old state unchanged, no event lost.
  The header takes up to 32; more than one has not been tried in game.
- It is still one set for all ordinary troopers, so all of them have the new gesture, and only the one sent the event plays it.
- Not tested: a second mission in the same session, a looping gesture. Build 25480438 only.

### What crashes
- **`emote_draw` (`11DB7E96`) on a SEAF: two of two times**, at `helldivers2.exe+0x5B547A`. Its states (51-57) are the only gestures
  that use bone constraint 0, and the crash is in the constraint code. That this is the cause is [read].
- Spawning a trooper on the ship, outside a mission. [game, once]

### Not tested
SEAF gestures in a fight, leaders, specialists and medics, multiplayer, enemies.
