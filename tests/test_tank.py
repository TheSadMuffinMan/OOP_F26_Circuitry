"""Tests for the Tank class."""

import pytest

from circuitry.parts import Battery, Motor
from circuitry.tank import Tank


class FakeMotor(Motor):
    """Motor that records what it was last told to do."""

    def __init__(self) -> None:
        self.speed_pct = 0
        self.last = "none"

    def set_speed(self, pct: int) -> None:
        self.speed_pct = pct
        self.last = "speed"

    def brake(self) -> None:
        self.speed_pct = 0
        self.last = "brake"

    def coast(self) -> None:
        self.speed_pct = 0
        self.last = "coast"


@pytest.fixture
def motors() -> tuple[FakeMotor, FakeMotor]:
    return FakeMotor(), FakeMotor()


@pytest.fixture
def tank(motors: tuple[FakeMotor, FakeMotor]) -> Tank:
    left, right = motors
    return Tank(left, right, Battery())


def test_new_tank_starts_at_origin_facing_right(tank: Tank) -> None:
    assert tank.x() == 0.0
    assert tank.y() == 0.0
    assert tank.heading() == 0.0
    assert tank.battery_mv() == Battery().read_mv()


def test_drive_sets_both_speeds(
    tank: Tank, motors: tuple[FakeMotor, FakeMotor]
) -> None:
    left, right = motors
    tank.drive(40, -60)
    assert left.speed_pct == 40
    assert right.speed_pct == -60


def test_drive_ignored_while_estopped(
    tank: Tank, motors: tuple[FakeMotor, FakeMotor]
) -> None:
    left, right = motors
    tank.toggle_estop()
    tank.drive(50, 50)
    assert left.speed_pct == 0
    assert right.speed_pct == 0
    assert left.last != "speed"
    assert right.last != "speed"


def test_drive_works_after_estop_cleared(
    tank: Tank, motors: tuple[FakeMotor, FakeMotor]
) -> None:
    left, right = motors
    tank.toggle_estop()
    tank.toggle_estop()
    tank.drive(30, 30)
    assert left.speed_pct == 30
    assert right.speed_pct == 30


def test_estop_coasts_moving_tank(
    tank: Tank, motors: tuple[FakeMotor, FakeMotor]
) -> None:
    left, right = motors
    tank.drive(80, 80)
    tank.toggle_estop()
    assert left.last == "coast"
    assert right.last == "coast"
    assert left.speed_pct == 0
    assert right.speed_pct == 0


@pytest.mark.parametrize("estopped", [False, True])
def test_brake_works_any_time(
    tank: Tank, motors: tuple[FakeMotor, FakeMotor], estopped: bool
) -> None:
    left, right = motors
    tank.drive(70, 70)
    if estopped:
        tank.toggle_estop()
    tank.brake()
    assert left.last == "brake"
    assert right.last == "brake"


@pytest.mark.parametrize("estopped", [False, True])
def test_coast_works_any_time(
    tank: Tank, motors: tuple[FakeMotor, FakeMotor], estopped: bool
) -> None:
    left, right = motors
    tank.drive(70, 70)
    if estopped:
        tank.toggle_estop()
        # E-stop already coasted the motors; reset so coast() is what we see.
        left.last = right.last = "none"
    tank.coast()
    assert left.last == "coast"
    assert right.last == "coast"
