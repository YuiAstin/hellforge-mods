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

## Open

- Whether the thrower's position (for the eagle's approach) comes from the call's arguments or from the Helldiver at
  that moment: needed to set an attack angle freely.
- Sentries, support weapons and backpacks (pods): expected to follow the ball like the Resupply; pass the position too.
