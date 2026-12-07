# Fire Solution: sending a stratagem somewhere else (build 25480438)

Research for Yui's "work out your own firing solution" mod. Probe: `probes/fire-solution-probe` (branch fire-solution-probe).

## Proven in game (Fire Solution Probe 0.1.1-0.1.3, 2026-12-06)

- **Pods follow the ball.** Resupply (33): moving the thrown ball (entity 16f397ca5f51f271) by writing its scene-graph
  world position after ActivateStratagemBeacon (game.dll+0x6ABDB0) lands the pod and its boxes there (30.0 m off, 0.3 m
  spread). The ball holds wherever written (1.5 / 6 / 20 s all stayed put). Same as Stratagem Probe 0.3.2.
- **Orbitals and eagles do not follow the ball** (0.1.1, Yui): they take their target from the position argument of
  ActivateStratagemBeacon, once.
- **Passing another position to ActivateStratagemBeacon moves them** (0.1.3):
  - Orbital Precision Strike (118): hit the moved spot, both 30 m further and 30 m to the right (Yui).
  - Eagle Strafing Run (30), 30 m further: the jet passed 9 m from the new spot, 21 m from the ball.
  - Eagle 110mm Rocket Pods (140), 30 m right: the jets passed 14 m from the new spot.
- **The eagle's attack angle is the line from the thrower to the target.** Control (shift off): heading 136 deg for a
  throw of 132 deg, passing 9 m from the ball. Target moved 30 m to the right: heading 52 deg for a throw of 121 deg, so
  the run swung with the target (the closer the thrower, the larger the swing). The jet spawns 1000 m out at ~815 m up,
  dives at ~240-300 m/s, passes ~4.1 s after the call, then climbs away.
- Reinforce (124) has no ordinary ball: not moved (not needed).

## The eagle's attack angle (Fire Solution Probe 0.1.4-0.1.6, 2026-12-07)

- Faking the Helldiver's position for the activation call (0.1.4) did not turn the run: the heading is not from the
  thrower's position.
- **EagleComponentData +0x1C ("Approach angle", HellForge's stats schema, now verified) sets it:**
  run heading = throw heading + (attack angle - 180), the throw heading being from the Helldiver to the beacon.
  - Defaults: 180 for the Strafing Run, 500kg Bomb and 110mm Rocket Pods (they fly along your throw); 90 for the
    Airstrike, Smoke Strike, Cluster Bomb, Gas and Napalm Airstrikes (they cross from your left: heading throw - 90).
  - 500kg with 0 written: headed -180 and -179 from the throw (twice); with 90: -90.
  - component_record found a record of its own for all eight eagles (stride 152); written at any time, it takes hold
    at the next call.
- Other fields read: pattern +0x14, target radius +0x24, fire duration +0x28, drop interval +0x2C, sweep +0x6C.

## Open

- Sentries, support weapons and backpacks (pods): expected to follow the ball like the Resupply; pass the position too.
