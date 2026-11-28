"""
Simple textual widget to display information about the tank.
Only reads from a tank and never alters it.
"""

import math
from textual.widgets import Static
from rich.text import Text
from circuitry.tank import ARENA_H, ARENA_W, Tank

# map size in chars, not counting the border
# one column per cell across, one row per two cells down
MAP_COLS = int(ARENA_W) + 1
MAP_ROWS = int(ARENA_H) // 2 + 1

# Tank symbol for each quarter turn, starting from facing right
ARROWS = ">^<v"


class TankView(Static):
    """
    View never actually holds a tank nor edits it.
    The app itself passes a tank to the widget every time it needs to refresh
    """

    def draw(self, tank: Tank, message: str) -> None:
        """Redraw with the tank's current state and the latest message."""
        text = self.format_map(tank) + "\n" + self.format_status(tank, message)
        self.update(Text(text))

    @staticmethod
    def format_map(tank: Tank) -> str:
        """The arena as a box of text, with an arrow where the tank is."""
        # Tank coords have (0, 0) in the middle and y growing upward;
        # screen rows start at the top, so y is flipped
        col = round(tank.x() + ARENA_W / 2)
        row = round((ARENA_H / 2 - tank.y()) / 2)
        # Round the heading to the nearest quarter turn.
        arrow = ARROWS[round(tank.heading() / (math.pi / 2)) % 4]

        border = "+" + "-" * MAP_COLS + "+"
        lines = [border]
        for r in range(MAP_ROWS):
            cells = [" "] * MAP_COLS
            if r == row:
                cells[col] = arrow
            lines.append("|" + "".join(cells) + "|")
        lines.append(border)
        return "\n".join(lines)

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
