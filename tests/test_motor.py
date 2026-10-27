"""Tests for the Motor classes."""

import pytest

from circuitry.parts import DRV8833Motor, HBridgeMotor, Motor

# Each test that takes `motor` runs once per subclass, through Motor.
MOTOR_TYPES = [HBridgeMotor, DRV8833Motor]


@pytest.fixture(params=MOTOR_TYPES, ids=lambda cls: cls.__name__)
def motor(request: pytest.FixtureRequest) -> Motor:
    made: Motor = request.param()
    return made


def test_motor_is_abstract() -> None:
    with pytest.raises(TypeError):
        Motor()  # type: ignore[abstract]


def test_starts_stopped(motor: Motor) -> None:
    assert motor.speed() == 0


@pytest.mark.parametrize("pct", [0, 1, 50, -50, 100, -100])
def test_speed_passes_through_in_range(motor: Motor, pct: int) -> None:
    # A deadband of 0 (the default) means no bump, so both act the same.
    motor.set_speed(pct)
    assert motor.speed() == pct


@pytest.mark.parametrize(
    "pct, expected",
    [(101, 100), (150, 100), (-101, -100), (-150, -100)],
)
def test_speed_clamped(motor: Motor, pct: int, expected: int) -> None:
    motor.set_speed(pct)
    assert motor.speed() == expected


def test_brake_stops(motor: Motor) -> None:
    motor.set_speed(80)
    motor.brake()
    assert motor.speed() == 0


def test_coast_stops(motor: Motor) -> None:
    motor.set_speed(-80)
    motor.coast()
    assert motor.speed() == 0


def test_set_speed_after_stop(motor: Motor) -> None:
    motor.set_speed(60)
    motor.brake()
    motor.set_speed(-30)
    assert motor.speed() == -30


@pytest.mark.parametrize(
    "pct, expected",
    [(1, 70), (40, 82), (-40, -82), (100, 100), (-100, -100), (0, 0)],
)
def test_deadband_mapping(pct: int, expected: int) -> None:
    # Same examples as the note in docs/diagrams/motor_class.puml.
    motor = DRV8833Motor(deadband_pct=70)
    motor.set_speed(pct)
    assert motor.speed() == expected


def test_deadband_clamps_before_mapping() -> None:
    motor = DRV8833Motor(deadband_pct=70)
    motor.set_speed(250)
    assert motor.speed() == 100


def test_deadband_default_zero() -> None:
    assert DRV8833Motor().deadband() == 0


def test_set_deadband_changes_mapping() -> None:
    motor = DRV8833Motor()
    motor.set_speed(40)
    assert motor.speed() == 40
    motor.set_deadband(50)
    motor.set_speed(40)
    assert motor.speed() == 70


@pytest.mark.parametrize("pct, expected", [(-5, 0), (0, 0), (99, 99), (100, 99)])
def test_set_deadband_clamped(pct: int, expected: int) -> None:
    motor = DRV8833Motor()
    motor.set_deadband(pct)
    assert motor.deadband() == expected


def test_constructor_deadband_clamped() -> None:
    assert DRV8833Motor(deadband_pct=150).deadband() == 99


def test_max_deadband_still_stops() -> None:
    motor = DRV8833Motor(deadband_pct=99)
    motor.set_speed(1)
    assert motor.speed() == 99
    motor.set_speed(0)
    assert motor.speed() == 0


def test_hbridge_has_no_deadband() -> None:
    motor = HBridgeMotor()
    motor.set_speed(1)
    assert motor.speed() == 1
