# OOP_F26_Circuitry

## Final group project for Dr. Ram Basnet's CSCI375: Object Oriented Programming

| Name | Value |
| :--- | :--- |
| **Course** | CSCI375 - Object Oriented Programming |
| **Section** | 001 |
| **Semester** | Fall 2026 |
| **Repository** | https://github.com/TheSadMuffinMan/OOP_F26_Circuitry |

## Team

| Name | Mav Username | GitHub Username |
| :--- | :--- | :--- |
| Anthony Cade Streich | acstreich | TheSadMuffinMan |
| | | |
| | | |

## Project

Object-oriented models of the microcontroller hardware from a personal
electronics repo: motors, H-bridge drivers, lasers, and controllers that
currently exist as flat Arduino sketches.

## Layout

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
make all            # style, types, tests, clean
make check-style    # flake8
make check-type     # mypy --strict
make run-test       # pytest
make run-coverage   # pytest with coverage report
```

`make all` runs in CI on every push and pull request to `main`, and the
pre-push hook runs it locally before anything lands on `main`.

## Branching

The pre-commit hook blocks commits directly on `main`. Branch names must match:

```
(lab|project|assignment|homework|issue|dev|feature|bugfix|improvement|library|prerelease|release|hotfix)/<name>
```
