"""Main loop: TankSim runs one frame at a time; TankApp shows it."""

from textual import events
from textual.app import App, ComposeResult

from circuitry.controls import Controls
from circuitry.parts import Battery, HBridgeMotor
from circuitry.tank import Tank
from circuitry.view import TankView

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

    def step(self, key: str | None, dt: float) -> str:
        """Run one frame: apply `key` (None if no key), then move the tank."""
        if key is not None:
            self._message = self._controls.handle(key, self._tank)
        was_empty = self._tank.battery_empty()
        self._tank.update(dt)
        if self._tank.hit_wall():
            self._message = "Hit wall"
        if self._tank.battery_empty() and not was_empty:
            self._message = "Battery empty"
        return self._message

    def tank(self) -> Tank:
        """The tank being simulated"""
        return self._tank

    def message(self) -> str:
        """The latest status message for the screen"""
        return self._message


class TankApp(App[None]):
    """The Textual app: runs a TankSim on a timer and shows it."""

    def __init__(self) -> None:
        super().__init__()
        self._sim = TankSim()

        # Last key pressed
        self._pending_key: str | None = None

    def compose(self) -> ComposeResult:
        yield TankView()

    def on_mount(self) -> None:
        self.set_interval(FRAME_S, self._tick)

    def on_key(self, event: events.Key) -> None:
        """Quit on Q; any other key is saved for next frame."""
        if event.key == "q":
            self.exit()
        else:
            self._pending_key = event.key

    def _tick(self) -> None:
        """One frame: hand the saved key to the sim, then redraw."""
        key, self._pending_key = self._pending_key, None
        self._sim.step(key, FRAME_S)
        self.query_one(TankView).draw(self._sim.tank(), self._sim.message())
