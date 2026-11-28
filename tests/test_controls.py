"""Tests for the Controls class.

Each test checks both the message `handle()` returns and what it did to
the tank's motors. One test (or parametrized case) per key, per issue #9.
"""

import pytest

from circuitry.controls import Controls
from circuitry.parts import Battery, HBridgeMotor
from circuitry.tank import Tank


@pytest.fixture
def motors() -> tuple[HBridgeMotor, HBridgeMotor]:
    # HBridgeMotor applies speeds as-is, so speed() shows what drive() sent.
    return HBridgeMotor(), HBridgeMotor()


@pytest.fixture
def tank(motors: tuple[HBridgeMotor, HBridgeMotor]) -> Tank:
    left, right = motors
    return Tank(left, right, Battery())


@pytest.fixture
def controls() -> Controls:
    return Controls()


# Speeds come from DRIVE_KEYS so they can be tuned without breaking tests.
# The signs are what each key must get right.
@pytest.mark.parametrize(
    "key, left_sign, right_sign, message",
    [
        ("w", 1, 1, "Forward"),
        ("s", -1, -1, "Reverse"),
        ("a", -1, 1, "Spin left"),
        ("d", 1, -1, "Spin right"),
    ],
)
def test_drive_keys(
    controls: Controls,
    tank: Tank,
    motors: tuple[HBridgeMotor, HBridgeMotor],
    key: str,
    left_sign: int,
    right_sign: int,
    message: str,
) -> None:
    left, right = motors
    left_pct, right_pct, _ = Controls.DRIVE_KEYS[key]
    assert controls.handle(key, tank) == message
    assert left.speed() == left_pct
    assert right.speed() == right_pct
    assert (left_pct * left_sign > 0) and (right_pct * right_sign > 0)


@pytest.mark.parametrize("key", ["w", "s", "a", "d"])
def test_drive_keys_ignored_while_estopped(
    controls: Controls,
    tank: Tank,
    motors: tuple[HBridgeMotor, HBridgeMotor],
    key: str,
) -> None:
    left, right = motors
    tank.toggle_estop()
    assert controls.handle(key, tank) == "E-stop active: drive ignored"
    assert left.speed() == 0
    assert right.speed() == 0


@pytest.mark.parametrize("estopped", [False, True])
def test_space_brakes(
    controls: Controls,
    tank: Tank,
    motors: tuple[HBridgeMotor, HBridgeMotor],
    estopped: bool,
) -> None:
    left, right = motors
    tank.drive(70, 70)
    if estopped:
        tank.toggle_estop()
    assert controls.handle("space", tank) == "Brake"
    assert left.speed() == 0
    assert right.speed() == 0


def test_x_engages_estop(
    controls: Controls,
    tank: Tank,
    motors: tuple[HBridgeMotor, HBridgeMotor],
) -> None:
    left, right = motors
    tank.drive(80, 80)
    assert controls.handle("x", tank) == "E-stop ON"
    # Engaging stops the tank, and later drive commands do nothing.
    assert left.speed() == 0
    tank.drive(50, 50)
    assert left.speed() == 0
    assert right.speed() == 0


def test_x_twice_clears_estop(
    controls: Controls,
    tank: Tank,
    motors: tuple[HBridgeMotor, HBridgeMotor],
) -> None:
    left, right = motors
    controls.handle("x", tank)
    assert controls.handle("x", tank) == "E-stop OFF"
    tank.drive(50, 50)
    assert left.speed() == 50
    assert right.speed() == 50


# Q is handled by the Textual app, not Controls, so it counts as unknown.
@pytest.mark.parametrize("key", ["z", "q", "enter"])
def test_unknown_key_leaves_tank_alone(
    controls: Controls,
    tank: Tank,
    motors: tuple[HBridgeMotor, HBridgeMotor],
    key: str,
) -> None:
    left, right = motors
    tank.drive(40, 40)
    assert controls.handle(key, tank) == f"Unknown key: {key}"
    assert left.speed() == 40
    assert right.speed() == 40


@pytest.mark.parametrize("key", ["w", "s", "a", "d"])
def test_drive_keys_ignored_when_battery_empty(
    controls: Controls, key: str
) -> None:
    tank = Tank(HBridgeMotor(), HBridgeMotor(), Battery(full_mv=1))
    tank.drive(100, 100)
    tank.update(1.0)  # drains the 1 mV battery
    assert controls.handle(key, tank) == "Battery empty: drive ignored"
    assert (tank.left_speed(), tank.right_speed()) == (0, 0)
