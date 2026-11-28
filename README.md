# OOP_F26_Circuitry

## Developers

| Name | Mav Username | GitHub Username |
| :--- | :--- | :--- |
| Anthony Cade Streich | acstreich | TheSadMuffinMan |
| June West| jmwest2 |someoneElse195 |

## Project

A terminal (TUI) tank simulator written in Python. You drive a two-track tank around a walled arena with the keyboard while the screen shows a map of the arena and the tank's track speeds, battery, and position. Everything runs in one process on one machine, with no networking.

The design is loosely based on the Arduino tank firmware in `raw-reference/`, but none of that code is ported directly. See `docs/design.md` for the classes and `docs/diagrams/` for the 4+1 UML views.

### Controls

| Key | Action |
| :--- | :--- |
| `W` / `S` | Drive forward / backward |
| `A` / `D` | Spin left / right |
| `Space` | Brake |
| `X` | E-stop on / off |
| `Q` | Quit |

If no key is pressed for a short time, the tank coasts to a stop. The tank stops at the arena walls (it can still spin or back away), and once the battery runs out it can no longer drive; restart the game for a full battery.

## Repo Layout

| Path | Contents |
| :--- | :--- |
| `src/circuitry/` | Project source |
| `tests/` | pytest suite |
| `docs/` | Design notes and 4+1 diagrams (PlantUML sources, PNGs in `docs/diagrams/png/`) |
| `ops/` | Container helper scripts |
| `.githooks/` | pre-commit and pre-push hooks |

## Getting started

Copy the environment file and start the container:

```bash
cp .env.example .env
git config core.hooksPath .githooks
./run-docker.sh
```

Or use `docker compose up -d` with the same `.env`.

## How to run

From the repo root inside the container:

```bash
make run
```

This is the same as `PYTHONPATH=src python -m circuitry`. Plain `python -m circuitry` won't find the package, since the code lives in `src/` and isn't installed. Use a terminal at least 45 columns by 20 rows so the map and status panel fit. Press `Q` to quit.

The screen looks like this, with the tank drawn as an arrow (`> ^ < v`) pointing the way it faces:

```
+-----------------------------------------+
|                                         |
|                    >                    |
|                                         |
+-----------------------------------------+
Position  x=   0.0  y=   0.0
Heading       0°
Tracks    L=   0%  R=   0%
Battery   8.40 V
E-stop    off
> Forward
```

(The map is 11 rows tall; it is shortened here.)

## Rendering the diagrams

```bash
make diagrams
```

Renders every `docs/diagrams/*.puml` to `docs/diagrams/png/`. The first run downloads PlantUML into `.cache/`; it uses the Java and Graphviz installed in the container.

## Running checks

```bash
make all # style, types, tests, clean
make check-style # flake8
make check-type # mypy --strict
make run-test # pytest
make run-coverage # pytest with coverage report
```

`make all` runs in CI on every push and pull request to `main`, and the pre-push hook runs it locally before anything lands on `main`.

## Merging
CI/CD can only be pushed from a container.
```bash
source .venv/bin/activate
git push origin main
```


## Branching
The pre-commit hook blocks commits directly on `main`. Branch names must match:

```
(lab|project|assignment|homework|issue|dev|feature|bugfix|improvement|library|prerelease|release|hotfix)/<name>
```
