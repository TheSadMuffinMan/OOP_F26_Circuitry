# Porting the ELEGOO Conqueror Tank to a Pico 2 W

Taking the tank chassis off the Arduino UNO and onto a Pico 2 W. **Working as of 2026-09-05**: both tracks driving under serial control on the bench PSU, chassis on blocks, and driving off joysticks over the radio from a second Pico.

Vendor firmware, pin map, and the JSON command protocol are reverse engineered in [../../prebuilds/robot_tank_ELEGOO/notes.md](../../prebuilds/robot_tank_ELEGOO/notes.md). Reference only, for when something gets stuck.


## Plan

- **The UNO and the shield under it both come out.** That takes the DRV8835 with them, so the two track motors get driven off the DRV8833 breakouts instead.
- **First target: two motors under serial control on the bench.** Serial Monitor at 115200, same as every other sketch here.
- **Own command protocol.** The vendor JSON frames and command numbers are not being kept.
- **Radio control, built in three stages.** Tank is its own access point and takes the same text commands over UDP that it takes over USB. Stage 1 drives it from a laptop, stage 2 proves the joysticks on a second Pico over serial, stage 3 joins them. Stage 2 lives in [../tank_controller/](../tank_controller/).
- **Arduino only.** No MicroPython pass on this one.
- Ultrasonic, pan/tilt servos, line sensors, and the WS2812 are out of scope for now.


## What was copied in and why

| File | Copied from | Why |
|---|---|---|
| `drv8833.h` | `pico_stuff/classes/drv8833.h` | IN/IN driver class. Unmodified. |
| `robot_tank.ino` | `pico_stuff/drv8833_motor_drivers/drv8833_motor_drivers.ino` | Started as that sketch, now rewritten for two tracks. Serial parser, E-stop latch, and dead-man failsafe carried over unchanged. |
| `send_udp.py` | new | Laptop-side sender, stage 1 stand-in for the controller Pico. Not an Arduino file, so it stays out of the sketchbook copy. |

`motor.h` was pulled back out. It is the PWM-enable-plus-direction-pins class, which only mattered if the DRV8835 shield stayed.


## Pin map

Wired up on 2026-09-05. These are the numbers on the actual board.

Physical pin numbers as well as GP numbers, because the GP number is the wrong half of the information with a board in your hand. Hold it **USB at the top**: pin 1 is top-left, down the left side to 20, then 21 is bottom-right and up to 40.

| Module pin | GP | Physical pin | Track |
|---|---|---|---|
| AIN2 | GP12 | **16** | left, reverse |
| AIN1 | GP11 | **15** | left, forward |
| STBY | GP13 | **17** | both channels |
| BIN1 | GP14 | **19** | right, forward |
| BIN2 | GP15 | **20** | right, reverse |
| GND | -- | **18** | |

The whole driver lands on physical pins 15 to 20 in a row, with the GND it needs at 18 sitting in the middle of them. Convenient block, and the reason the loom is tidy.

Added 2026-09-13 for telemetry and the status light:

| Signal | GP | Physical pin | Note |
|---|---|---|---|
| Pack divider tap | GP28 | **34** | ADC2. 10k on top, 4.7k to ground |
| Divider ground | -- | **33** | `AGND`, not a plain GND pin |
| Status LED red | GP16 | **21** | through 220 ohm |
| Status LED green | GP17 | **22** | through 220 ohm |
| LED common | -- | **23** or **38** | GND |

`AGND` at pin 33 is the return the ADC's reference is measured against, and it sits one hole over from GP28. That is not a coincidence, it is why the ADC pins are grouped down that corner. A plain GND pin mostly works and `AGND` is the right one.

No E-stop button on this build. GP16 and GP17 are the status LED now, so the free digital pins are GP0 through GP10 and GP18 onward.

GP11 and GP12 read backwards against the rest because AIN2 sits above AIN1 on the header.

Both `DRV8833` objects get handed the same STBY pin, so either one can put the whole output stage to sleep. That is what the `x` E-stop uses.

Track polarity is handled by `LEFT_INVERT` / `RIGHT_INVERT` at the top of the sketch. The two motors face opposite ways in the chassis, so expect to flip one.


## Serial commands

115200 baud, line ending Newline.

| Command | Does |
|---|---|
| `<number>` | both tracks, -100..100 |
| `l <n>` | left track only |
| `r <n>` | right track only |
| `t <l> <r>` | tank steer, e.g. `t 60 -60` to spin in place |
| `b` / `c` | brake both / coast both |
| `f` | creep both tracks up to find the deadband. Any serial input aborts it |
| `d <n>` | set the deadband on both tracks, 0..99 |
| `v` | pack voltage, raw counts and mV. This is the calibration tool |
| `x` | E-stop latch and clear, software only |
| `?` | help |


## Bench log

| Date | Result |
|---|---|
| 2026-09-05 | First run off the 18650 pack by mistake. Nothing moved below 100%. |
| 2026-09-05 | Bench PSU at 7V. Break-loose around 70%, current never over 0.2A, so nothing is current limited or binding. |
| 2026-09-05 | Repeat at 8.2V. Break-loose 68%. Left track alone at 50% pulled 0.3A without turning. |
| 2026-09-05 | 70% deadband mapping added to `drv8833.h`. Both tracks driving across the full command range. |
| 2026-09-05 | Stall test, one track blocked, deadband off, 8.2V. 50% duty pulled 0.3A, 100% duty pulled 1.1A. |
| 2026-09-05 | Stage 1 first run. Laptop joined `tank-pico`, `send_udp.py` drove both tracks over the link, each one independently. Not tested past that. |
| 2026-09-05 | Stage 3. Driving off the joysticks on the controller Pico over the radio, first try, no changes to either sketch. |
| 2026-09-05 | Off the bench PSU. Motors on the ELEGOO pack at 7.89V, Pico still on USB. |

Break-loose barely moved between 7V and 8.2V. If it were a plain voltage threshold it should have dropped to around 58% at the higher supply, so it tracks duty rather than average voltage. That is the fast decay signature.

The stall test says the same thing a second way. Doubling the duty should roughly double the current, so 0.3A at half duty predicts 0.6A at full. It came in at 1.1A, near enough four times the half-duty figure. In fast decay the winding current recirculates back into the supply during every off period, so the supply ammeter under-reads at any duty below 100%. The 1.1A figure is the honest one because at full duty there is no off period to hide anything.

**Working numbers: 70% deadband on both tracks. Stall 1.1A per track at 8.2V, so winding resistance is about 7.5 ohms.**


## Power

**As run on 2026-09-05:** motors on the tank's own ELEGOO pack, Pico still on desktop USB. Off the bench PSU for the first time.

**The ELEGOO pack reads 7.89V open circuit.** No markings on it, so it was metered rather than read. That lands inside the 7 to 8.2V band the deadband was measured at, which means the 70% mapping in `drv8833.h` carries over with nothing to redo.

Chemistry is still unknown. 7.89V is either a 2S Li-ion or a 6S NiMH and voltage alone cannot split them. It does not matter for `VM` and it matters a lot for charging, since a Li-ion pack on a delta-peak NiMH charger is a fire. **Find the charger the kit shipped with before putting anything back into that pack.**

**Stop at 6.5V.** Both candidate chemistries bottom out at 6.0V for this cell count, so one number covers both. **Nothing cuts out at that number**, the DRV8833 has no low-voltage cutoff the way the QUICRUN ESC does. As of 2026-09-13 the tank at least measures it and ships it to the controller, which shows the voltage on its screen and warns under 6.5V. Watching it is still on you.

### Pack voltage sense

A 10k/4.7k divider off the pack into GP28. Added 2026-09-13, which is the first time the 6.5V floor is visible anywhere.

```
ratio = 4.7 / 14.7 = 0.3197

8.40V -> 2.686V at the tap -> 3333 counts    (0.61V of headroom under 3.3V)
7.89V -> 2.523V at the tap -> 3130 counts    (the metered pack)
6.50V -> 2.078V at the tap -> 2579 counts    (the floor)
```

It pegs at 10.32V, which happens to sit just under the DRV8833's 10.8V limit on `VM`. A reading of 4095 means something is badly wrong with what got plugged in.

**Do not use bigger resistors to save the 537uA it draws.** The ADC charges its internal sample capacitor through whatever source impedance it is handed. Here that is `10k || 4.7k = 3.2k`, which is near the top of what it likes. The obvious swap to 100k/47k would be 32k and the readings come out low and noisy.

A 100nF from the tap to `AGND` is worth fitting. It gives the sample cap something local to charge from, and it filters the 20kHz PWM ripple the DRV8833 is putting on this exact pack. RC is 320us, so it settles in about 1.6ms against a 200ms sample interval.

**Leave the divider connected permanently.** With the pack live and the Pico off, about 0.68mA flows into GP28's ESD clamp, which the 10k top resistor keeps inside what a clamp shrugs off. A jumper you have to remember to fit gives you a 0.00V reading that looks identical to a flat pack.

**Calibrate `PACK_MV_FULL`, do not trust the nominal number.** 5% resistors put the ratio up to 6.9% off, which is a 0.55V error at 7.89V. That is most of the margin you are trying to measure in the first place.

1. Meter the pack. Say 7860 mV.
2. Run `v`, note the raw averaged counts. Say 3118.
3. `PACK_MV_FULL = 7860 * 4095 / 3118 = 10322`. Put that in the sketch.

That one constant absorbs the resistor tolerance, the ADC's reference error, and any ground offset together. A two-point calibration handles gain plus offset, but a resistive divider through an ADC is close to pure gain, so one point does it here.

***`analogReadResolution(12)` HAS TO BE IN `setup()`.*** The arduino-pico core defaults to 10-bit. Without that line every reading is quartered and the constant calibrates to a number four times off, with nothing erroring to tell you.

Two separate supplies once the PSU comes out, not one:

| What | From | Note |
|---|---|---|
| DRV8833 `VM` | the ELEGOO pack, 7.89V | Straight in, no regulator. ***NEVER EXCEED 10.8V*** |
| Pico `VSYS` (pin 39) | a spare 18650 on its own, through a 1N4007 | 1.8V to 5.5V, so one cell fits with nothing in between. **Still to do.** |

***THE TWO GROUNDS MUST BE BONDED.*** Pack negative, DRV8833 `GND`, and Pico `GND` all tie together, or the driver has no reference to compare the logic inputs against and nothing works. The wiring header in the sketch already calls for this.

The diode goes in series with the Pico cell's positive lead, striped end toward `VSYS`, pin 39. Cell negative to pin 38. Reason is in [../tank_controller/notes.md](../tank_controller/notes.md), same as the controller board, which is already running this way.

**There is nothing on the DRV8833 to tap for the Pico.** The module's right column is `VM, NC, GND, AO1, AO2, BO2, BO1, GND`, so the only supply pin on it is the raw pack input and the rest are switched motor terminals. The chip's internal 3.3V `VINT` rail is not brought out on this breakout and TI rates it for the chip's own logic anyway. ***7.89V into `VSYS` kills the Pico***, which tops out at 5.5V.

**Why two supplies and not one.** Two geared tracks breaking loose at once is the exact moment a shared rail dips, and a Pico that browns out mid-drive takes the access point down with it. `VSYS` also runs down to 1.8V, so a separate cell outlasts the motor pack rather than dying with it.

The one-supply option is the OSOYOO breakout: pack into its `VIN` terminal, its onboard buck gives the Pico 5V. Fewer batteries, and its buck wants 7V minimum in while the pack is empty at 6.4V, so the Pico would brown out with usable charge still in the pack.


## Radio link

Tank runs `WiFi.softAP()`, SSID `tank-pico`, UDP on port 4210. No router in the path, so it works away from the house. It prints the SSID, IP, and port at boot.

Packets carry the same text the Serial Monitor takes, so `handleCommand()` is shared by both input paths and nothing had to be invented for the wire. `f` is refused over the link, since it blocks for over half a minute and that is not something a radio should be able to start.

The dead-man timeout is split by source. Serial gets 2000ms, because nobody types faster than that. The link gets 300ms, since silence there means the radio dropped. A packet arriving switches to the short timeout, a typed command switches back.

### Telemetry, added 2026-09-13

The link answers now. Five times a second the tank sends one line back:

```
s <left> <right> <pack mV> <estop> <uptime s>
```

Same shape as the commands going the other way: bare ASCII, space separated, no framing and no checksum. The controller parses it with one `sscanf` and draws it on its OLED.

**The reply address is learned, not typed.** `serviceLink()` grabs `udp.remoteIP()` and `udp.remotePort()` off the first packet that arrives, so neither end holds the other's address as a constant and no reply port has to be agreed on. Grab them immediately after `parsePacket()`; they are only reliable between that call and the next socket operation.

**5Hz, not 50Hz.** One reply per ten commands in. The screen only redraws at 1Hz, so faster buys nothing, and without a rate gate the free-running `loop()` would push thousands of datagrams a second at the CYW43 over the same SPI link that carries the inbound commands. That is how you would break driving.

`sendTelemetry()` is the last thing in `loop()`, so `serviceLink()` is completely finished with the socket before it gets used for a send.

***`sendTelemetry()` MUST NEVER TOUCH `lastCommandMs`.*** The dead-man timer compares against it. A tank that counted its own replies as commands would never coast on a dropped radio, which is the worst thing that could go wrong in that file.

Millivolts go over as an integer so there is no float parsing on either end. If a sixth field is ever wanted, **append it**, never insert it: `sscanf` stops after its five conversions and an old parser still returns 5.

**All three stages work as of 2026-09-05.** Stage 1 first: Laptop joined the AP, `python3 send_udp.py <ip>`, and the tank took commands over the link with each track responding on its own. Stage 3 followed the same day: the controller Pico in [../tank_controller/](../tank_controller/) took over from `send_udp.py` and the tank drove off two joysticks. `send_udp.py` stays as the way to send a one-off command by hand.


## Bring-up for the divider and telemetry

Not yet run. Full staged sequence is in [../tank_controller/notes.md](../tank_controller/notes.md), since most of it is provable from that end. The two steps that belong here:

1. **Build the divider with the pack disconnected**, meter both resistors, then meter the tap to ground with the pack on and the **Pico off**. About 2.5V is right. About 5.7V means R1 and R2 are swapped, and finding that out before GP28 is connected is the whole point of doing it in that order.
2. **Calibrate before trusting the number.** `v`, then `PACK_MV_FULL = metered_mV * 4095 / counts`, reflash, `v` again. Then drive both tracks and watch it dip on break-loose. A number that does not move at all is a floating pin, not a healthy pack.


## Open items

- One DRV8833 board carries two channels, so a single breakout covers both tracks. Five wires to the Pico: IN1/IN2 per side plus the shared STBY.
- The tank Pico is still on USB. Getting it onto the spare 18650 is the last thing between here and a fully untethered tank.
- Pack chemistry is unidentified and the kit's charger has not been found. Do not charge it until that is settled.
- **Tracks are not matched.** Both sides share one deadband number and neither has been measured on its own, so it will not drive straight. Split `LEFT_DEADBAND` and `RIGHT_DEADBAND` once each side is run separately.
- Slow decay is still not implemented. `speed()` PWMs one input and holds the other LOW, so every off period is a coast and low-duty torque suffers. Two separate measurements now point at it. Worth doing if the 70% deadband ever becomes annoying, and not urgent otherwise.
- **The DRV8833 stays.** 1.1A stalled against 1.5A continuous per channel is 73% of the rating, which is fine for the odd jam. Both tracks stalled at once is 2.2A through the one package, so a sustained double stall can still trip its thermal shutdown. That looks like the outputs cutting out and coming back after a pause.
- `pico_stuff/drv8833_motor_drivers/drv8833.h` is a third copy of the class that never got the deadband work. Worth folding into `pico_stuff/classes/` so there is one file instead of three.
- No ramping on the tracks. A jump from 0 to 100 puts the full inrush of two motors on the pack at once. Add one if the pack sags.
- **`findMinSpeed()` freezes telemetry for about 36 seconds.** 51 steps at 700ms inside one `handleCommand()` call, so no `serviceLink()`, no failsafe evaluation, and no replies for the duration. Not worth fixing: `f` is refused over the link, so it only runs when you are standing at the tank's monitor watching it, and the controller's screen going STALE within a second now tells you the tank is busy rather than leaving you guessing.
- `kick()` and `ramp()` in `drv8833.h` both `delay()`, and neither is called here. Worth knowing that `ramp()`'s 800ms default would blow straight through the 300ms link failsafe if it ever were.
- There is still no automatic low-voltage cutoff. The pack voltage is measured and displayed, and nothing acts on it.
- `aborted()` watches the serial line only, so a packet cannot interrupt a running `f`. `f` is refused over the link, so this only matters if `f` is started from serial while the controller is streaming.
- The 300ms link timeout and the `f` refusal have not been deliberately provoked. Range is unmeasured.
