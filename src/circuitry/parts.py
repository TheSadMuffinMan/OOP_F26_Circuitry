"""Hardware parts the tank is built from: motors and the battery."""

from abc import ABC, abstractmethod

# Stock ELEGOO pack is two lithium cells in series: about 8.4 V when full.
FULL_MV = 8400

# Drop in millivolts per second with both motors at 100% load.
# Picked so a full battery lasts about 2 minutes of flat-out driving.
DRAIN_MV_PER_S = 70.0


class Battery:
    """The tank's battery. Its voltage drops as the motors draw power."""

    def __init__(
        self,
        full_mv: int = FULL_MV,
        drain_mv_per_s: float = DRAIN_MV_PER_S,
    ) -> None:
        if full_mv <= 0:
            raise ValueError("full_mv must be positive")
        if drain_mv_per_s < 0:
            raise ValueError("drain_mv_per_s must not be negative")
        # Kept as a float so tiny per-frame drops add up instead of
        # being rounded away. read_mv() reports a whole number.
        self._voltage_mv: float = float(full_mv)
        self._drain_mv_per_s = drain_mv_per_s

    def drain(self, load_pct: int, dt: float) -> None:
        """Lower the voltage for `dt` seconds at `load_pct` (0-100) load."""
        if not 0 <= load_pct <= 100:
            raise ValueError("load_pct must be between 0 and 100")
        if dt < 0:
            raise ValueError("dt must not be negative")
        drop = self._drain_mv_per_s * (load_pct / 100) * dt
        self._voltage_mv = max(0.0, self._voltage_mv - drop)

    def read_mv(self) -> int:
        """Current voltage in millivolts."""
        return round(self._voltage_mv)

    def is_empty(self) -> bool:
        """True once the battery has fully drained."""
        return self._voltage_mv <= 0


class Motor(ABC):
    """One track's motor. Speed is a percentage, -100 to 100.

    Subclasses decide how a requested speed turns into the applied one.
    """

    def __init__(self) -> None:
        self._speed_pct = 0

    @abstractmethod
    def set_speed(self, pct: int) -> None:
        """Ask for a speed from -100 (full reverse) to 100 (full forward)."""

    def brake(self) -> None:
        """Stop the motor. On real hardware this stops hard."""
        self._speed_pct = 0

    def coast(self) -> None:
        """Stop the motor. On real hardware this lets it freewheel."""
        self._speed_pct = 0

    def speed(self) -> int:
        """The speed the motor is actually running at."""
        return self._speed_pct

    @staticmethod
    def _clamp(pct: int) -> int:
        """Limit `pct` to -100..100."""
        return max(-100, min(100, pct))


class HBridgeMotor(Motor):
    """Plain motor: the speed asked for is the speed applied (motor.h)."""

    def set_speed(self, pct: int) -> None:
        self._speed_pct = self._clamp(pct)


class DRV8833Motor(Motor):
    """Motor with a deadband, so small speeds still move it (drv8833.h).

    Speeds 1..100 are stretched onto deadband..100. 0 stays 0.
    """

    def __init__(self, deadband_pct: int = 0) -> None:
        super().__init__()
        self._deadband_pct = 0
        self.set_deadband(deadband_pct)

    def set_deadband(self, pct: int) -> None:
        """Set the deadband, limited to 0..99. 0 means no bump."""
        self._deadband_pct = max(0, min(99, pct))

    def deadband(self) -> int:
        """The current deadband percentage."""
        return self._deadband_pct

    def set_speed(self, pct: int) -> None:
        pct = self._clamp(pct)
        if pct == 0:
            self._speed_pct = 0
            return
        db = self._deadband_pct
        mag = db + (100 - db) * abs(pct) // 100
        self._speed_pct = mag if pct > 0 else -mag
