# OOP_F26_Circuitry

## Developers

| Name | Mav Username | GitHub Username |
| :--- | :--- | :--- |
| Anthony Cade Streich | acstreich | TheSadMuffinMan |
| June West| jmwest2 |someoneElse195 |

## Project

A terminal (TUI) tank simulator written in Python. You drive a two-track tank around the terminal with the keyboard while the screen shows its track speeds, battery, and position. Everything runs in one process on one machine, with no networking.

The design is loosely based on the Arduino tank firmware in `raw-reference/`, but none of that code is ported directly. See `docs/design.md` for the classes and `docs/diagrams/` for the 4+1 UML views.

### Planned controls

| Key | Action |
| :--- | :--- |
| `W` / `S` | Drive forward / backward |
| `A` / `D` | Spin left / right |
| `Space` | Brake |
| `X` | E-stop on / off |
| `Q` | Quit |

If no key is pressed for a short time, the tank coasts to a stop.

## Repo Layout

| Path | Contents |
| :--- | :--- |
| `src/circuitry/` | Project source |
| `tests/` | pytest suite |
| `docs/` | Design notes and class diagrams |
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
