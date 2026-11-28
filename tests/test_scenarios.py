"""Scenario tests: one per use case in docs/diagrams/scenarios.puml.

Each test plays out what a player does, one frame at a time, through
TankSim.step() (no terminal needed). UC6 (Quit) is handled by the Textual
app, so it runs the app headlessly instead.

The checks look at direction and stopping rather than exact numbers, so
tuning the speeds in Controls.DRIVE_KEYS doesn't break them.
"""

import asyncio
import math

import pytest

from circuitry.app import FRAME_S, TankApp, TankSim
from circuitry.parts import FULL_MV
from circuitry.view import TankView


def play(sim: TankSim, *keys: str | None) -> None:
    """Run one frame per key. None means no key was pressed that frame."""
    for key in keys:
        sim.step(key, FRAME_S)


@pytest.fixture
def sim() -> TankSim:
    return TankSim()


def test_uc1_drive_and_turn(sim: TankSim) -> None:
    tank = sim.tank()

    # W drives straight ahead (to the right).
    play(sim, *["w"] * 10)
    assert sim.message() == "Forward"
    assert tank.x() > 0
    assert tank.y() == pytest.approx(0.0)

    # A spins left (counter-clockwise) without moving.
    x = tank.x()
    play(sim, *["a"] * 10)
    assert sim.message() == "Spin left"
    assert 0 < tank.heading() < math.pi
    assert tank.x() == pytest.approx(x)

    # Driving again now curves up and to the right.
    play(sim, *["w"] * 10)
    assert tank.y() > 0

    # S backs up, and D spins right (clockwise).
    y = tank.y()
    play(sim, *["s"] * 5)
    assert sim.message() == "Reverse"
    assert tank.y() < y
    heading = tank.heading()
    play(sim, *["d"] * 5)
    assert sim.message() == "Spin right"
    assert tank.heading() < heading


def test_uc2_brake(sim: TankSim) -> None:
    tank = sim.tank()
    play(sim, *["w"] * 5)

    play(sim, "space")
    assert sim.message() == "Brake"
    assert (tank.left_speed(), tank.right_speed()) == (0, 0)

    # The tank stays put afterwards.
    x = tank.x()
    play(sim, None, None)
    assert tank.x() == x


def test_uc3_estop_on_and_off(sim: TankSim) -> None:
    tank = sim.tank()
    play(sim, *["w"] * 5)

    # X stops the tank and blocks drive keys.
    play(sim, "x")
    assert sim.message() == "E-stop ON"
    assert tank.estopped()
    x = tank.x()
    play(sim, "w", "w")
    assert sim.message() == "E-stop active: drive ignored"
    assert tank.x() == x

    # X again clears it, and W drives again.
    play(sim, "x")
    assert sim.message() == "E-stop OFF"
    play(sim, "w", "w")
    assert tank.x() > x


def test_uc4_watch_tank_status(sim: TankSim) -> None:
    tank = sim.tank()
    play(sim, *["w"] * 20)

    status = TankView.format_status(tank, sim.message())
    assert f"x={tank.x():6.1f}" in status
    assert f"L={tank.left_speed():4d}%" in status
    assert f"R={tank.right_speed():4d}%" in status
    assert f"{tank.battery_mv() / 1000:.2f} V" in status
    assert "E-stop    off" in status
    assert status.endswith("> Forward")

    # Driving used some battery, and the map shows the tank facing right.
    assert tank.battery_mv() < FULL_MV
    assert ">" in TankView.format_map(tank)


def test_uc5_auto_coast_when_no_keys(sim: TankSim) -> None:
    tank = sim.tank()
    play(sim, "w")

    # Shortly after the key, the tank keeps rolling.
    play(sim, *[None] * 5)
    assert tank.left_speed() > 0

    # Well past IDLE_COAST_S with no keys, it has coasted to a stop.
    play(sim, *[None] * 20)
    assert (tank.left_speed(), tank.right_speed()) == (0, 0)
    x = tank.x()
    play(sim, None, None)
    assert tank.x() == x


def test_uc6_quit() -> None:
    async def run() -> bool:
        app = TankApp()
        async with app.run_test() as pilot:
            await pilot.press("w")
            await pilot.press("q")
            await pilot.pause()
            return app.is_running

    assert asyncio.run(run()) is False
