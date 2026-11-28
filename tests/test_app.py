"""Tests for TankSim. These call step() directly, no TUI"""

import asyncio

import pytest

from circuitry.app import TankApp, TankSim
from circuitry.controls import Controls
from circuitry.parts import Battery, HBridgeMotor
from circuitry.tank import MAX_SPEED, Tank
from circuitry.view import TankView


@pytest.fixture
def sim() -> TankSim:
    return TankSim()


def test_idle_step_does_not_move(sim: TankSim) -> None:
    assert sim.step(None, 1.0) == ""
    assert (sim.tank().x(), sim.tank().y()) == (0.0, 0.0)


def test_w_drives_forward_and_message_stays(sim: TankSim) -> None:
    assert sim.step("w", 0.5) == "Forward"
    # W's track speed (in %) of MAX_SPEED cells/s, for half a second.
    pct = Controls.DRIVE_KEYS["w"][0]
    assert sim.tank().x() == pytest.approx(pct / 100 * MAX_SPEED * 0.5)
    assert sim.step(None, 0.05) == "Forward"


def test_tracks_coast_after_no_keys(sim: TankSim) -> None:
    sim.step("w", 0.05)
    sim.step(None, 1.0)  # longer than IDLE_COAST_S (0.6 s)
    assert (sim.tank().left_speed(), sim.tank().right_speed()) == (0, 0)


def test_estop_blocks_driving(sim: TankSim) -> None:
    assert sim.step("x", 0.05) == "E-stop ON"
    assert sim.step("w", 0.05) == "E-stop active: drive ignored"
    assert sim.tank().x() == 0.0


def test_message_when_battery_runs_out() -> None:
    # 10 mV lasts the first short frame, then runs out.
    sim = TankSim(Tank(HBridgeMotor(), HBridgeMotor(), Battery(full_mv=10)))
    assert sim.step("w", 0.05) == "Forward"
    assert sim.step("w", 60.0) == "Battery empty"
    assert sim.step("w", 0.05) == "Battery empty: drive ignored"


def test_app_w_key_drives_forward() -> None:
    async def run() -> str:
        app = TankApp()
        async with app.run_test() as pilot:
            await pilot.press("w")
            await pilot.pause(0.2)  # a few frames
            return str(app.query_one(TankView).render())

    shown = asyncio.run(run())
    assert shown.endswith("> Forward")
    assert "x=   0.0" not in shown


def test_app_q_quits() -> None:
    async def run() -> bool:
        app = TankApp()
        async with app.run_test() as pilot:
            await pilot.press("q")
            await pilot.pause()
            return app.is_running

    assert asyncio.run(run()) is False


def test_message_when_tank_hits_wall(sim: TankSim) -> None:
    # One minute of W is well past the wall at any sensible speed.
    for _ in range(120):
        sim.step("w", 0.5)
    assert sim.message() == "Hit wall"
    assert sim.step("s", 0.05) == "Reverse"
