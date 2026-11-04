"""Main loop: TankSim runs one frame at a time; TankApp shows it."""

from circuitry.controls import Controls
from circuitry.parts import Battery, HBridgeMotor
from circuitry.tank import Tank

# Seconds per frame (about 20 frames a second).
FRAME_S = 1 / 20
