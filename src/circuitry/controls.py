"""Keyboard controls: turns a key press into a tank command."""

from circuitry.tank import Tank


class Controls:
    """Maps keys to tank actions and reports what happened.

    Keys are Textual key names (e.g. "w", "space"), but this class never
    imports Textual, so tests can pass in plain strings. Q (quit) is left
    to the Textual app since it doesn't touch the tank.
    """

    # key -> (left track %, right track %, status message).
    # Opposite track speeds spin the tank in place.
    DRIVE_KEYS = {
        "w": (60, 60, "Forward"),
        "s": (-60, -60, "Reverse"),
        "a": (-60, 60, "Spin left"),
        "d": (60, -60, "Spin right"),
    }

    def handle(self, key: str, tank: Tank) -> str:
        """Apply `key` to `tank` and return a short status message.

        The message is for the screen's message line. It mainly says what
        happened to the key press, since the screen reads speeds and E-stop
        state from the tank itself.
        """
        match key:
            case "w" | "s" | "a" | "d":
                # Tank.drive() already ignores commands while E-stopped;
                # checking here as well lets the player see why.
                if tank.estopped():
                    return "E-stop active: drive ignored"
                left, right, label = self.DRIVE_KEYS[key]
                tank.drive(left, right)
                return label
            case "space":
                # Braking is allowed even while E-stopped.
                tank.brake()
                return "Brake"
            case "x":
                tank.toggle_estop()
                return "E-stop ON" if tank.estopped() else "E-stop OFF"
            case _:
                return f"Unknown key: {key}"
