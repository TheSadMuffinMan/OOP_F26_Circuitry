"""The tank: one battery and two tracks, each with their own motor."""

from circuitry.parts import Motor, Battery


class Tank:
    """Drive commands go to the motors unless E-stopped.

    Position uses MATH-STYLE axes: x grows to the right and y grows
    upward. Heading is in radians: 0 faces right, counter-clockwise.
    Think unit circle.
    """

    def __init__(self, left: Motor, right: Motor, battery: Battery) -> None:
        # Any kind of Motor can be used; tests can hand in fake motors.
        self._left = left
        self._right = right
        self._battery = battery
        self._estopped = False
        self._x = 0.0
        self._y = 0.0
        self._heading = 0.0
        # Seconds since the last drive command, for the auto-coast.
        self._idle_s = 0.0

    def drive(self, left: int, right: int) -> None:
        """Set the `left` and `right` track speeds. Ignored while E-stopped."""
        if self._estopped:
            return
        else:
            self._left.set_speed(left)
            self._right.set_speed(right)

    def brake(self) -> None:
        """Stop both tracks hard. Works even while E-stopped."""
        self._left.brake()
        self._right.brake()

    def coast(self) -> None:
        """Let both tracks roll freely. Works even while E-stopped."""
        self._left.coast()
        self._right.coast()

    def toggle_estop(self) -> None:
        """Engage the E-stop, or clear it if it is already engaged."""
        if self._estopped:
            self._estopped = False
        else:
            # Same as the original sketch: coast on engage so a moving
            # tank doesn't keep its last speed.
            self._estopped = True
            self._left.coast()
            self._right.coast()

    def estopped(self) -> bool:
        """True while the E-stop is engaged."""
        return self._estopped

    def x(self) -> float:
        """Horizontal position in cells. Grows to the right."""
        return self._x

    def y(self) -> float:
        """Vertical position in cells. Grows upward."""
        return self._y

    def heading(self) -> float:
        """Facing direction in radians. 0 is right, counter-clockwise."""
        return self._heading

    def battery_mv(self) -> int:
        """Current battery voltage in millivolts."""
        return self._battery.read_mv()
