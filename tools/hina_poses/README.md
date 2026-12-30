# Hina's hold and run, made in Blender's Python

`pip install bpy`; the paths at the top of the files are the cloud workspace's (her model is `blender/hinaboss_cc.blend` on Yui's PC).

| File | What |
|---|---|
| `pose.py` | her model as the mod holds her: `animations/hina.json`'s rest, `arms.h`'s hold, `gun.h`'s gun |
| `grip.py` | both hands on the gun: the gun moved, her chest turned, arms bent to reach. `search` lists places both can reach |
| `run.py` | the ninja run: legs by a sine, lean at the waist (the hips stay upright, or the skirt lifts), gun aimed behind her |
| `emit.py` | writes the hold, the fingers, `kRun` and the clip. It moves the hold that is there, so run it once on 0.1.7's files |
| `emit2.py`, `fixclip.py` | `kRun` alone from the hold that is there; the looped clip made into one long one |
