"""Main loop: TankSim runs one frame at a time; TankApp shows it."""

from circuitry.controls import Controls
from circuitry.parts import Battery, HBridgeMotor
from circuitry.tank import Tank

# Seconds per frame (about 20 frames a second).
FRAME_S = 1 / 20


class TankSim:
    """Runs the game one frame at a time. Has no Textual code, so tests
    can call step() directly.
    
    Tests can pass their own tank; simulation/game builds a default one
    """

    def __init__(self, tank: Tank | None = None) -> None:
        self._tank = tank or Tank(HBridgeMotor(), HBridgeMotor(), Battery())
        self._controls = Controls()
        self._message = ""
