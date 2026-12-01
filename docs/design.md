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
| `TankView` | Textual `Static` widget that shows a map of the arena with the tank as an arrow, then its position, heading, track speeds, battery, E-stop state, and the latest message. `draw(tank, message)` redraws it. It is handed the tank each frame and only calls its getters, so it never changes it. |
| `Tank` | Holds position, heading, and E-stop state. `update(dt)` moves the tank from its two track speeds, keeps it inside the arena, drains the battery, and coasts if no key has come in for a while. Ignores drive commands while E-stopped or once the battery is empty. |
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
- **The tank stops at the arena walls.** The arena is 40 x 20 cells,
  centered on (0, 0). When a move would leave it, `Tank.update()` clamps the
  position to the edge and `hit_wall()` turns true, and the message line
  shows "Hit wall". The tank can still spin or back away. We chose stopping
  over wrapping around because a real tank can't drive through a wall.
  Pushing into a wall keeps the motors running and draining the battery,
  like tracks grinding against it.
- **An empty battery stops the tank for good.** Once the battery reaches
  0 V the tank coasts to a stop and drive keys are ignored, with the message
  "Battery empty" (then "Battery empty: drive ignored" on later drive keys).
  Brake, E-stop, and Q still work. There is no recharge; restart the program
  to get a full battery.
- **The map keeps the arena's shape.** The map uses one column per cell
  across but one row per two cells down, because terminal characters are
  about twice as tall as they are wide. `TankView.format_map()` builds it as
  plain text so tests can check it without Textual.
- **`TankView`, not `Screen`.** Textual already has a `Screen` class, so the
  view was renamed to avoid the clash.
- **Messages are shown as plain text.** `TankView` wraps its text in a Rich
  `Text` so square brackets in a message aren't read as Textual markup.

## Design patterns

- **Strategy: `Motor`.** `HBridgeMotor` and `DRV8833Motor` are two
  interchangeable ways of turning a requested speed into an applied one.
  `Tank` is given its motors and calls `set_speed()` without knowing which
  kind it has. The game uses `HBridgeMotor`; changing that only touches
  `app.py` (the import and the line that builds the tank), never `Tank`.
- **MVC: `Tank`, `TankView`, `Controls`.** `Tank` (with its motors and
  battery) is the model and knows nothing about keys or the screen.
  `TankView` is the view and only reads the tank. `Controls` is the
  controller and turns key presses into tank commands. `TankApp` connects
  them: it passes keys in and redraws the view each frame.
- **Facade: `TankSim`.** `TankSim.step(key, dt)` is one call that runs a
  whole frame: it handles the key, updates the tank, and picks the status
  message. `TankApp` doesn't need to know the order of those steps.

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
