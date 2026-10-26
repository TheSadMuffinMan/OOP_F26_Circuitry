"""Hardware parts the tank is built from: motors and the battery."""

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


# FIXME: Filler Motor class for Tank implementation.
class Motor:

    def set_speed(self, pct: int) -> None:
        return

    def brake(self) -> None:
        return

    def coast(self) -> None:
        return
