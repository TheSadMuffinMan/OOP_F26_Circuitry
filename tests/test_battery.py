"""Tests for the Battery class."""

import pytest

from circuitry.parts import FULL_MV, Battery


def test_starts_full() -> None:
    battery = Battery()
    assert battery.read_mv() == FULL_MV
    assert not battery.is_empty()


def test_custom_start_voltage() -> None:
    assert Battery(full_mv=7000).read_mv() == 7000


def test_drain_full_load() -> None:
    battery = Battery(full_mv=1000, drain_mv_per_s=100.0)
    battery.drain(100, 2.0)
    assert battery.read_mv() == 800


def test_drain_scales_with_load() -> None:
    battery = Battery(full_mv=1000, drain_mv_per_s=100.0)
    battery.drain(50, 2.0)
    assert battery.read_mv() == 900


def test_no_load_no_drain() -> None:
    battery = Battery(full_mv=1000, drain_mv_per_s=100.0)
    battery.drain(0, 10.0)
    assert battery.read_mv() == 1000


def test_zero_time_no_drain() -> None:
    battery = Battery(full_mv=1000, drain_mv_per_s=100.0)
    battery.drain(100, 0.0)
    assert battery.read_mv() == 1000


def test_small_frames_add_up() -> None:
    # 20 frames of 0.05 s each is 1 second; each frame drops only 0.35 mV.
    battery = Battery(full_mv=1000, drain_mv_per_s=7.0)
    for _ in range(20):
        battery.drain(100, 0.05)
    assert battery.read_mv() == 993


def test_clamps_at_zero() -> None:
    battery = Battery(full_mv=100, drain_mv_per_s=100.0)
    battery.drain(100, 5.0)
    assert battery.read_mv() == 0
    assert battery.is_empty()


def test_empty_stays_empty() -> None:
    battery = Battery(full_mv=100, drain_mv_per_s=100.0)
    battery.drain(100, 5.0)
    battery.drain(100, 5.0)
    assert battery.read_mv() == 0
    assert battery.is_empty()


def test_not_empty_until_zero() -> None:
    battery = Battery(full_mv=100, drain_mv_per_s=100.0)
    battery.drain(100, 0.99)
    assert not battery.is_empty()
    battery.drain(100, 0.01)
    assert battery.is_empty()


@pytest.mark.parametrize("load_pct", [-1, 101])
def test_rejects_bad_load(load_pct: int) -> None:
    with pytest.raises(ValueError):
        Battery().drain(load_pct, 1.0)


def test_rejects_negative_dt() -> None:
    with pytest.raises(ValueError):
        Battery().drain(50, -0.1)


@pytest.mark.parametrize("full_mv", [0, -5])
def test_rejects_bad_full_mv(full_mv: int) -> None:
    with pytest.raises(ValueError):
        Battery(full_mv=full_mv)


def test_rejects_negative_drain_rate() -> None:
    with pytest.raises(ValueError):
        Battery(drain_mv_per_s=-1.0)
