"""Tests for the Tank class."""

import math

import pytest

from circuitry.parts import (
    DRAIN_MV_PER_S,
    Battery,
    DRV8833Motor,
    HBridgeMotor,
    Motor,
)
from circuitry.tank import ARENA_H, ARENA_W, Tank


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


# update() reads motor.speed(), so these use HBridgeMotor: it applies
# speeds as-is, keeps the expected numbers simple.
@pytest.fixture
def hb_tank() -> Tank:
    return Tank(HBridgeMotor(), HBridgeMotor(), Battery())


def test_update_equal_speeds_drive_straight(hb_tank: Tank) -> None:
    hb_tank.drive(50, 50)
    hb_tank.update(1.0)
    # 50% of 10 cells/s for 1 second, facing right.
    assert hb_tank.x() == pytest.approx(5.0)
    assert hb_tank.y() == pytest.approx(0.0)
    assert hb_tank.heading() == pytest.approx(0.0)


def test_update_opposite_speeds_spin_in_place(hb_tank: Tank) -> None:
    hb_tank.drive(-60, 60)
    hb_tank.update(0.5)
    # Tracks at -6 and +6 cells/s, 2 cells apart: 6 rad/s for 0.5 s.
    assert hb_tank.x() == pytest.approx(0.0)
    assert hb_tank.y() == pytest.approx(0.0)
    assert hb_tank.heading() == pytest.approx(3.0)


def test_update_faster_right_track_curves_left(hb_tank: Tank) -> None:
    hb_tank.drive(40, 60)
    for _ in range(5):
        hb_tank.update(0.1)
    assert hb_tank.x() > 0
    assert hb_tank.y() > 0
    assert hb_tank.heading() > 0


def test_update_does_not_move_while_estopped(hb_tank: Tank) -> None:
    hb_tank.drive(80, 80)
    hb_tank.toggle_estop()
    hb_tank.update(1.0)
    assert hb_tank.x() == pytest.approx(0.0)
    assert hb_tank.y() == pytest.approx(0.0)


def test_update_rejects_negative_dt(hb_tank: Tank) -> None:
    with pytest.raises(ValueError):
        hb_tank.update(-0.1)


def test_update_drains_battery_at_full_load(hb_tank: Tank) -> None:
    start = hb_tank.battery_mv()
    hb_tank.drive(100, 100)
    hb_tank.update(1.0)
    assert hb_tank.battery_mv() == start - round(DRAIN_MV_PER_S)


def test_update_reverse_drains_like_forward(hb_tank: Tank) -> None:
    start = hb_tank.battery_mv()
    hb_tank.drive(-50, -50)
    hb_tank.update(1.0)
    assert hb_tank.battery_mv() == start - round(DRAIN_MV_PER_S / 2)


def test_update_stopped_tank_does_not_drain(hb_tank: Tank) -> None:
    start = hb_tank.battery_mv()
    hb_tank.update(1.0)
    assert hb_tank.battery_mv() == start


def test_update_keeps_driving_before_idle_timeout() -> None:
    left, right = HBridgeMotor(), HBridgeMotor()
    tank = Tank(left, right, Battery())
    tank.drive(50, 50)
    tank.update(0.55)
    assert left.speed() == 50
    assert right.speed() == 50


def test_update_coasts_at_idle_timeout() -> None:
    left, right = HBridgeMotor(), HBridgeMotor()
    tank = Tank(left, right, Battery())
    tank.drive(50, 50)
    tank.update(0.6)
    assert left.speed() == 0
    assert right.speed() == 0


def test_drive_restarts_idle_timer() -> None:
    left, right = HBridgeMotor(), HBridgeMotor()
    tank = Tank(left, right, Battery())
    tank.drive(50, 50)
    tank.update(0.4)
    tank.drive(50, 50)
    tank.update(0.4)
    # 0.8 s in total, but only 0.4 s since the last command.
    assert left.speed() == 50
    assert right.speed() == 50


def test_new_tank_track_speeds_are_zero(hb_tank: Tank) -> None:
    assert hb_tank.left_speed() == 0
    assert hb_tank.right_speed() == 0


def test_track_speeds_follow_drive(hb_tank: Tank) -> None:
    hb_tank.drive(-30, 70)
    assert hb_tank.left_speed() == -30
    assert hb_tank.right_speed() == 70


def test_track_speeds_zero_after_estop(hb_tank: Tank) -> None:
    hb_tank.drive(50, 50)
    hb_tank.toggle_estop()
    assert hb_tank.left_speed() == 0
    assert hb_tank.right_speed() == 0


def test_track_speeds_report_applied_speed() -> None:
    # The deadband bumps 50% up to 60%; the getters show the bumped speed.
    tank = Tank(DRV8833Motor(20), DRV8833Motor(20), Battery())
    tank.drive(50, -50)
    assert tank.left_speed() == 60
    assert tank.right_speed() == -60


# A tiny battery that runs out after 0.1 s at full load.
def tiny_battery() -> Battery:
    return Battery(full_mv=10, drain_mv_per_s=100)


def test_empty_battery_stops_tank() -> None:
    tank = Tank(HBridgeMotor(), HBridgeMotor(), tiny_battery())
    tank.drive(100, 100)
    tank.update(0.2)
    assert tank.battery_empty()
    assert (tank.left_speed(), tank.right_speed()) == (0, 0)


def test_drive_ignored_when_battery_empty() -> None:
    tank = Tank(HBridgeMotor(), HBridgeMotor(), tiny_battery())
    tank.drive(100, 100)
    tank.update(0.2)
    tank.drive(50, 50)
    assert (tank.left_speed(), tank.right_speed()) == (0, 0)
    x = tank.x()
    tank.update(1.0)
    assert tank.x() == x


def test_new_tank_has_not_hit_wall(hb_tank: Tank) -> None:
    assert not hb_tank.hit_wall()


def test_tank_stops_at_right_wall(hb_tank: Tank) -> None:
    hb_tank.drive(100, 100)
    hb_tank.update(5.0)  # 50 cells, well past the wall
    assert hb_tank.x() == pytest.approx(ARENA_W / 2)
    assert hb_tank.hit_wall()


def test_tank_stops_at_bottom_wall(hb_tank: Tank) -> None:
    # Spins clockwise at 10 rad/s for a quarter turn to face down
    hb_tank.drive(100, -100)
    hb_tank.update(math.pi / 20)
    hb_tank.drive(100, 100)
    hb_tank.update(5.0)
    assert hb_tank.y() == pytest.approx(-ARENA_H / 2)
    assert hb_tank.hit_wall()


def test_tank_can_back_away_from_wall(hb_tank: Tank) -> None:
    hb_tank.drive(100, 100)
    hb_tank.update(5.0)
    hb_tank.drive(-50, -50)
    hb_tank.update(1.0)
    assert hb_tank.x() == pytest.approx(ARENA_W / 2 - 5.0)
    assert not hb_tank.hit_wall()
