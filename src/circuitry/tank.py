"""The tank: one battery and two tracks, each with their own motor."""

from circuitry.parts import Motor, Battery


class Tank:
    """Drive commands go to the motors unless E-stopped."""

    _estopped: bool = False

    def __init__(self, left: Motor, right: Motor, battery: Battery) -> None:
        # Parts are passed in rather than built here, so any kind of
        # Motor can be used and tests can hand in fakes.
        self._left = left
        self._right = right
        self._battery = battery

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
