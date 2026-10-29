"""
Simple textual widget to display information about the tank.
Only reads from a tank and never alters it.
"""

import math
from textual.widgets import Static
from rich.text import Text
from circuitry.tank import Tank


class TankView(Static):
    """
    View never actually holds a tank nor edits it.
    The app itself will pass a tank to the widget every time it needs to refresh.
    """

    def draw(self, tank: Tank, message: str) -> None:
        """Redraw with the tank's current state and the latest message."""
        self.update(Text(self.format_status(tank, message)))

    @staticmethod
    def format_status(tank: Tank, message: str) -> str:
        """The panel's text. Kept apart from Textual so tests can call it."""
        estop = "ON" if tank.estopped() else "off"
        return (
            f"Position  x={tank.x():6.1f}  y={tank.y():6.1f}\n"
            f"Heading   {math.degrees(tank.heading()):5.0f}°\n"
            f"Tracks    L={tank.left_speed():4d}%  R={tank.right_speed():4d}%\n"
            f"Battery   {tank.battery_mv() / 1000:.2f} V\n"
            f"E-stop    {estop}\n"
            f"> {message}"
        )
