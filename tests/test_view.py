"""Tests for the TankView status panel.

Most tests call format_status() directly, so they don't need Textual
running. The last two run the widget headlessly with Textual's pilot.
"""

import asyncio
import math

import pytest
from textual.app import App, ComposeResult

from circuitry.parts import Battery, HBridgeMotor
from circuitry.tank import Tank
from circuitry.view import MAP_COLS, MAP_ROWS, TankView


@pytest.fixture
def tank() -> Tank:
    # HBridgeMotor applies speeds as-is, so the numbers stay simple.
    return Tank(HBridgeMotor(), HBridgeMotor(), Battery())


def test_shows_position(tank: Tank) -> None:
    tank.drive(50, 50)
    tank.update(1.0)
    text = TankView.format_status(tank, "")
    assert "x=   5.0" in text
    assert "y=   0.0" in text


def test_shows_heading_in_degrees(tank: Tank) -> None:
    tank.drive(-60, 60)
    # 6 rad/s, so this turns a quarter circle.
    tank.update(math.pi / 12)
    text = TankView.format_status(tank, "")
    assert "90°" in text


def test_shows_track_speeds(tank: Tank) -> None:
    tank.drive(-60, 60)
    text = TankView.format_status(tank, "")
    assert "L= -60%" in text
    assert "R=  60%" in text


def test_shows_battery_in_volts(tank: Tank) -> None:
    text = TankView.format_status(tank, "")
    assert "8.40 V" in text


def test_shows_estop_off(tank: Tank) -> None:
    text = TankView.format_status(tank, "")
    assert "E-stop    off" in text


def test_shows_estop_on(tank: Tank) -> None:
    tank.toggle_estop()
    text = TankView.format_status(tank, "")
    assert "E-stop    ON" in text


def test_shows_message(tank: Tank) -> None:
    text = TankView.format_status(tank, "Spin left")
    assert text.endswith("> Spin left")


def test_format_status_does_not_change_tank(tank: Tank) -> None:
    tank.drive(40, 60)
    tank.update(0.3)
    before = TankView.format_status(tank, "")
    TankView.format_status(tank, "")
    assert TankView.format_status(tank, "") == before
    assert tank.left_speed() == 40
    assert tank.right_speed() == 60


def test_map_is_a_box_of_the_right_size(tank: Tank) -> None:
    lines = TankView.format_map(tank).split("\n")
    assert len(lines) == MAP_ROWS + 2
    assert all(len(line) == MAP_COLS + 2 for line in lines)
    assert lines[0] == lines[-1] == "+" + "-" * MAP_COLS + "+"


def test_map_shows_new_tank_in_the_middle(tank: Tank) -> None:
    lines = TankView.format_map(tank).split("\n")
    # +1 on each to skip the border.
    assert lines[MAP_ROWS // 2 + 1][MAP_COLS // 2 + 1] == ">"


def test_map_shows_tank_at_right_wall(tank: Tank) -> None:
    tank.drive(100, 100)
    tank.update(5.0)
    lines = TankView.format_map(tank).split("\n")
    assert lines[MAP_ROWS // 2 + 1].endswith(">|")


def test_map_arrow_follows_heading(tank: Tank) -> None:
    tank.drive(-60, 60)
    tank.update(math.pi / 12)  # quarter turn, now facing up
    assert "^" in TankView.format_map(tank)
    assert ">" not in TankView.format_map(tank)


class ViewApp(App[None]):
    """Smallest app that holds a TankView, for the pilot tests."""

    def compose(self) -> ComposeResult:
        yield TankView()


def render_in_app(tank: Tank, message: str, size: tuple[int, int]) -> str:
    """Show `tank` in a headless terminal of `size` and return the text."""

    async def run() -> str:
        app = ViewApp()
        async with app.run_test(size=size) as pilot:
            view = app.query_one(TankView)
            view.draw(tank, message)
            await pilot.pause()
            return str(view.render())

    return asyncio.run(run())


def test_draw_shows_status(tank: Tank) -> None:
    tank.drive(60, 60)
    shown = render_in_app(tank, "Forward", (80, 24))
    assert shown == (
        TankView.format_map(tank)
        + "\n"
        + TankView.format_status(tank, "Forward")
    )


def test_renders_on_small_terminal(tank: Tank) -> None:
    tank.drive(-100, 100)
    tank.toggle_estop()
    shown = render_in_app(tank, "E-stop ON", (20, 5))
    assert "E-stop ON" in shown


def test_message_brackets_shown_as_typed(tank: Tank) -> None:
    # Textual would read these as markup (and "[/]" would crash) unless
    # the view turns markup off.
    shown = render_in_app(tank, "Unknown key: [/] [x]", (80, 24))
    assert "> Unknown key: [/] [x]" in shown
