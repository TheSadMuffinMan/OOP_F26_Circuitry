"""The tank: one battery and two tracks, each with their own motor."""

import math

from circuitry.parts import Motor, Battery

# Cells per second when both tracks run at 100%.
MAX_SPEED = 10.0

# In cells.
TRACK_WIDTH = 2.0

# Seconds without a drive command before the tank coasts.
IDLE_COAST_S = 0.6

# Arena size in cells, centered on (0, 0). The tank can't leave it.
ARENA_W = 40.0
ARENA_H = 20.0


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
        self._hit_wall = False
        # Seconds since the last drive command, for the auto-coast.
        self._idle_s = 0.0

    def drive(self, left: int, right: int) -> None:
        """Set the `left` and `right` track speeds.

        Ignored while E-stopped or once the battery is empty.
        """
        if self._estopped or self._battery.is_empty():
            return
        else:
            self._left.set_speed(left)
            self._right.set_speed(right)
            self._idle_s = 0.0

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

    def update(self, dt: float) -> None:
        """Advance the tank by `dt` seconds based on its track speeds.

        Equal speeds go straight; opposite speeds spin in place.
        """
        if dt < 0:
            raise ValueError("dt must not be negative")

        left = self._left.speed() / 100 * MAX_SPEED
        right = self._right.speed() / 100 * MAX_SPEED
        forward = (left + right) / 2
        # Positive turn is counter-clockwise (right track faster).
        turn = (right - left) / TRACK_WIDTH

        new_x = self._x + forward * math.cos(self._heading) * dt
        new_y = self._y + forward * math.sin(self._heading) * dt
        # Stop at the arena walls. The tank can still turn or back away.
        self._x = self._clamp(new_x, ARENA_W / 2)
        self._y = self._clamp(new_y, ARENA_H / 2)
        self._hit_wall = (self._x, self._y) != (new_x, new_y)
        # Keep the heading in 0..2*pi to avoid the irrational.
        self._heading = (self._heading + turn * dt) % math.tau

        # Battery.drain() wants a whole-number load from 0 to 100.
        load = (abs(self._left.speed()) + abs(self._right.speed())) // 2
        self._battery.drain(load, dt)

        # not the best "simulation", but the logic fits well
        if self._battery.is_empty():
            self.coast()

        # Coasted once no drive command has come in for a while
        self._idle_s += dt
        if self._idle_s >= IDLE_COAST_S:
            self._left.coast()
            self._right.coast()

    @staticmethod
    def _clamp(value: float, limit: float) -> float:
        """Limit `value` to -limit..limit."""
        return max(-limit, min(limit, value))

    def hit_wall(self) -> bool:
        """True if the last update() pushed the tank into a wall."""
        return self._hit_wall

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

    def battery_empty(self) -> bool:
        """True once the battery has run out. The tank can't drive after."""
        return self._battery.is_empty()

    def battery_mv(self) -> int:
        """Current battery voltage in millivolts."""
        return self._battery.read_mv()

    def left_speed(self) -> int:
        """Current speed of the left motor in % from -100 to 100."""
        return self._left.speed()

    def right_speed(self) -> int:
        """Current speed of the right motor in % from -100 to 100."""
        return self._right.speed()
