# Notes for the Joystick Unit (from eBay Super Starter Kit)

KY-023 style module. Two 10k potentiometers, one per axis, plus a momentary push button under the cap. No chip on the board, nothing to decode.

## Pins
Five pins: `GND`, `+5V`, `VRx`, `VRy`, `SW`.

- `VRx` / `VRy`: the wiper of each pot. Analog, must land on ADC pins.
- `SW`: the button, pressed by pushing the stick straight down. Shorts to GND when pressed, floats otherwise, so it needs a pull-up (`INPUT_PULLUP` / `Pin.PULL_UP`). Active low.
- `+5V`: the silkscreen lies. Feed it 3.3V so the outputs stay inside the 3.3V ADC range.

## How it reads
Each pot is a voltage divider across VCC and GND, so the output swings 0V to whatever VCC is. Powering the module from 5V and feeding that into a 3.3V ADC pin will damage the pin.

Things to expect:
- Center is roughly mid-scale but never exact, and it lands slightly different each time the spring returns it. Sample the center at boot and apply a deadzone (~5%) or a motor driven from it will creep at rest.
- The two axes do not share a center value. Calibrate them separately.
- The gate is square, so a full diagonal reads near-max on both axes at once.
- Which direction is "up" depends on how the module is oriented. Print raw values first, before anything is wired to a motor.

## ADC pins

| Board | Usable pins | Read range |
| --- | --- | --- |
| Pico W | GP26, GP27, GP28 | 12-bit, MicroPython `read_u16()` scales it to 0-65535 |
| ESP32 DEVKITV1 | GPIO 32-39 (ADC1) | 12-bit, `analogRead` 0-4095 |

