# raw-reference

Read-only snapshot of the original Arduino-style code this project models in Python. Nothing here is built, linted, or tested. Do not edit these files; the OOP work goes in `src/`.

Copied from the personal `circuitry` repo at commit `b53e5a9` on 2026-10-01. Paths mirror that repo.

| Path | What it is |
| :--- | :--- |
| `pico_stuff/classes/motor.h` | `Motor` class, one H-bridge channel |
| `pico_stuff/classes/drv8833.h` | DRV8833 driver class (current version, with deadband) |
| `pico_stuff/classes/motor.ino` | Placeholder sketch explaining how `motor.h` is used |
| `pico_stuff/drv8833_motor_drivers/` | Serial-driven sketch that uses the DRV8833 class |
| `pico_stuff/robot_tank/` | Tank firmware, its notes, and a laptop UDP sender |
| `pico_stuff/tank_controller/` | Joystick controller firmware and notes |
| `pico_stuff/joystick/notes.md` | Joystick module writeup |