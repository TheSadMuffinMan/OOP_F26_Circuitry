# Design Notes

## Overview

A single-process TUI tank simulator. Each frame the program reads a key,
updates the tank, and redraws the terminal. There is no networking; the
whole simulation runs on one machine.

## Classes

| Class | Responsibility |
| :--- | :--- |
| `TankApp` | The Textual app. Holds a `TankSim` and a `TankView`. A timer calls `TankSim.step()` each frame, then `TankView.draw()`. Passes key presses from `on_key` into the sim. |
| `TankSim` | Runs one frame with `step(key, dt)`: passes the key to `Controls` and calls `Tank.update(dt)`. Has no Textual imports, so tests can drive it without a terminal. |
| `Controls` | Maps keys to tank actions (drive, brake, coast, E-stop) and returns a status message. |
| `TankView` | Textual `Static` widget that shows the tank's position, heading, track speeds, battery, E-stop state, and the latest message. `draw(tank, message)` redraws it. It is handed the tank each frame and only calls its getters, so it never changes it. |
| `Tank` | Holds position, heading, and E-stop state. `update(dt)` moves the tank from its two track speeds, drains the battery, and coasts if no key has come in for a while. Ignores drive commands while E-stopped. |
| `Motor` (abstract) | One track's motor. Stores a speed percentage; subclasses decide how a requested speed is applied. |
| `HBridgeMotor` | Plain motor: the speed requested is the speed applied. |
| `DRV8833Motor` | Adds a deadband: small speeds are bumped up so the motor actually moves. |
| `Battery` | Voltage that drains with motor load over time. |

## Design decisions

- **One process, no network.** The earlier design split the console and the
  tank into two programs talking over UDP. That added a lot of classes
  (links, clocks, a command protocol, telemetry) without adding much to the
  OOP side of the project, so it was dropped.
- **Auto-coast instead of a link failsafe.** Terminals don't report key
  releases, so the tank coasts when key presses stop arriving. This takes
  the place of the old dead-man timer on link loss.
- **`Motor` is abstract.** `Tank` only talks to `Motor`, so either motor type
  can be swapped in. This is the main inheritance and polymorphism example.
- **Testable without a terminal.** `TankSim.step()` and the model classes
  don't depend on Textual; only `TankApp` and `TankView` do. The panel text
  comes from `TankView.format_status()`, a static method tests can call
  directly.
- **`TankView`, not `Screen`.** Textual already has a `Screen` class, so the
  view was renamed to avoid the clash.
- **Messages are shown as plain text.** `TankView` wraps its text in a Rich
  `Text` so square brackets in a message aren't read as Textual markup.

## Source material

`raw-reference/` holds a read-only copy of the original Arduino code. It is a
rough guide for behavior, not something being ported.

| Idea | Origin |
| :--- | :--- |
| `HBridgeMotor` | `raw-reference/pico_stuff/classes/motor.h` |
| `DRV8833Motor` (deadband) | `raw-reference/pico_stuff/classes/drv8833.h` |
| Tank behavior (E-stop, brake, coast) | `raw-reference/pico_stuff/robot_tank/` |

## Diagrams

The 4+1 views live in `docs/diagrams/` as PlantUML (see `docs/four_plus_one.md`).
