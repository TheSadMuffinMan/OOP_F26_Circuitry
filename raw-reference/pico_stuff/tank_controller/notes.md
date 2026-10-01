# Tank Controller

Second Pico, two joystick modules, reading as the two tracks of the Conqueror tank. Board is a **Pico W**, not a Pico 2 W, because the Pico 2 Ws are soldered into other things.

The tank end is in [../robot_tank/](../robot_tank/). Its three-stage plan:

1. Laptop drives the tank over UDP. **Done 2026-09-05**, `send_udp.py`.
2. Joysticks proven on a second Pico over serial. **This folder. Done 2026-09-05.**
3. The two joined, so the controller streams over the radio. **Done 2026-09-05.**

The sketch is now at stage 3 and sends for real. It replaces `send_udp.py`, which was the laptop standing in for this board.

**The tank is the access point and this is the client that joins it.** SSID `tank-pico`, and the tank listens on UDP 4210.

**As of 2026-09-13 the link goes both ways.** The tank answers at 5Hz with what it is actually doing, and this board puts it on a 0.96" OLED. Packet format and the reasoning behind it live at the tank end, in [../robot_tank/notes.md](../robot_tank/notes.md).


## Why two sticks and only one axis each

Left stick forward/back is the left track, right stick forward/back is the right track. Skid steer, same as a real tracked machine.

Each axis maps onto one number in `t <l> <r>` with no mixing math in between. The other option was one stick with arcade mixing (`l = y + x`, `r = y - x`), which is easier to drive straight but needs the mixing and the clamping.

Both fit the pin budget, which is the actual constraint here: **only GP26, GP27 and GP28 reach the ADC.** Two sticks at both axes is four analog channels and there are three.

Which pot that one axis is depends on how the module is mounted. On the cardboard controller the modules are turned a quarter turn from how they sat on the bench, so **forward/back is now `VRx`.** The wire moved, the sketch did not.


## Wiring

Per module, two of them.

Physical pin numbers as well as GP numbers, because the GP number is the wrong half of the information with a board in your hand. Hold it **USB at the top**: pin 1 is top-left, down the left side to 20, then 21 is bottom-right and up to 40.

| Module pin | GP | Physical pin | Note |
|---|---|---|---|
| `VRx`, left stick | GP27 | **32** | **Was `VRy` before the modules were remounted** |
| `VRx`, right stick | GP26 | **31** | same |
| `+5V`, both | -- | **36**, `3V3(OUT)` | **Silkscreen lies.** 3.3V, never 5V |
| `GND`, both | -- | **33** or **38** | |
| `VRy` | -- | not wired | that axis unused |
| `SW` | -- | not wired | |

The pots are a plain divider across VCC and GND, so a 5V supply puts up to 5V on a 3.3V ADC pin and the pin does not survive it. Full module writeup in [../joystick/notes.md](../joystick/notes.md).

Added 2026-09-13, the screen and the status light:

| Signal | GP | Physical pin | Note |
|---|---|---|---|
| Screen `SDA` | GP0 | **1** | ***SDA GOES TO GP0*** |
| Screen `SCL` | GP1 | **2** | ***SCL GOES TO GP1*** |
| Screen `VCC` | -- | **36**, `3V3(OUT)` | the module has its own regulator |
| Screen `GND` | -- | **38** | |
| Status LED red | GP16 | **21** | through 220 ohm |
| Status LED green | GP17 | **22** | through 220 ohm |
| LED common | -- | **38** | GND, blue leg unwired |

The RP2040's I2C pins are fixed and not assignable. GP0/GP1 is the pair this uses; the others are GP4/GP5, GP8/GP9, GP12/GP13 and GP20/GP21 on the same `Wire` object.

GP28 is still free, and so is every digital pin outside GP0, GP1, GP16 and GP17.

### What was copied in from `oled_test.ino`

Copied rather than shared, because the Arduino IDE wants the code in the sketch folder. Same reason `drv8833.h` exists in two places.

| From `oled_test.ino` | Changed? |
|---|---|
| `scanBus()`, `screenAnswers()`, `startScreen()` | no |
| Screen constants, the `display` object, `screenUp` | no |
| `LED_RED`, `LED_GREEN`, `COMMON_ANODE` | no |
| `setStatusLed()` | takes a state instead of a bool, so amber is reachable |
| `drawScreen()` | rewritten, the layout is entirely different |
| The screen retry block in `loop()` | the `return` had to go, see below |

**Not copied:** `AP_SSID`, `AP_PASS`, `JOIN_RETRY_MS`, `linkUp`, `lastJoinAttemptMs`, and `serviceJoin()`. This sketch already had all six and its versions are better, since they read the gateway and bind the socket. Pasting the whole `oled_test.ino` header block gives six redefinition errors, which is worth expecting so you know what they mean.


## Serial commands

115200 baud, line ending Newline.

| Command | Does |
|---|---|
| `s` | echo on / off, prints what is being sent |
| `w` | raw mode, prints ADC counts and **stops sending** |
| `p` | what the tank last reported, plus the bad packet count |
| `z` | re-zero, samples both centers again |
| `?` | help |

The echo prints only when a number changes, since 50 identical lines a second is unreadable. **Packets go out every tick regardless**, because the tank reads silence as a dropped radio and coasts after 300ms, so a stick held steady has to keep being re-sent. It also means UDP can drop the odd packet without anything noticing.

Raw mode sends a `c` on the way in and then goes quiet, so it is the safe place to sweep the sticks with the tank powered.


## Bring-up order

1. Wire one stick, upload, open the Serial Monitor at 115200.
2. `w` for raw mode. Push the stick and watch the counts.
   - Center should land near 2048 but will not be exact, and it will differ between the two sticks. That is expected and is why `z` exists.
   - **Forward read a LOWER count than center on both of these modules on `VRy`**, so both `INVERT` flags in the sketch are true. That measurement is from before the remount and is not trustworthy on `VRx`. Re-check after any rewire.
   - Full deflection should reach near 0 and near 4095. Short of that means the module is not on a solid 3.3V.
3. `w` again to get back to command mode. Push the stick and confirm `t <l> <r>` walks smoothly to 100 and -100.
4. Release and confirm it settles to `t 0 0` and stays there. Creep at rest means the deadzone is too small or the center was sampled with a hand on the stick.
5. Wire the second stick and repeat.

Steps 1 to 5 are done. What is left is the radio.


## What stage 3 added

- **Joins the tank's AP as a client.** `WiFi.begin()` in `setup()`, then `serviceJoin()` retries every 2s if the tank is not up yet. Board order does not matter.
- **The tank's address is read off the connection, not typed in.** Once joined, the AP is this client's gateway, so `WiFi.gatewayIP()` gives it. `192.168.42.1` is left in as a fallback and as documentation.
- **Centered sticks send `c`, not `t 0 0`.** Zero duty is still the tracks being driven, at a number under the break-loose point. Coast takes the bridge off them, which is what letting go should mean.
- **LED tells you about the link.** Slow blink joined, fast blink not.
- Losing the link needs nothing from this end. The tank's own dead-man coasts the tracks after 300ms, which is the right failure. This end just notices, says so, and keeps knocking.


## Power

**Running on battery as of 2026-09-05.** One 18650 through a 1N4007 into `VSYS`. The tank end is still on USB, see [../robot_tank/notes.md](../robot_tank/notes.md).

Pico power pins, which decide everything here:

| Pin | What it is |
|---|---|
| `VBUS` (40) | 5V straight off USB |
| `VSYS` (39) | **input, 1.8V to 5.5V.** Feeds the onboard buck-boost |
| `3V3(OUT)` (36) | output only, ~300mA budget. **Never feed this** |

A single 18650 is 3.0V to 4.2V across its whole discharge, which sits inside the VSYS window, so a cell runs a Pico with no regulator in the path at all.

**Put a diode in series with the cell's positive lead.** On the Pico, `VBUS` reaches `VSYS` through the onboard Schottky D1, so a USB cable puts about 4.7V on `VSYS`. A cell wired straight there would sit at 4.7V on its own positive terminal with nothing limiting the current into it, which is an uncontrolled charge. The diode lets the cell feed `VSYS` and stops `VSYS` feeding the cell. **A 1N4007 out of the ebay kit is what is in there.** At the tens of milliamps a Pico draws its drop is nearer 0.6V than the datasheet 0.7V, so a full cell lands about 3.6V on `VSYS` and an empty one about 2.4V. Both clear the 1.8V floor, so the cell runs flat before the Pico complains. A 1N4148 will NOT do; it is a 200mA part and a Pico W spikes into the hundreds on WiFi transmit.

Per board, so twice:

| From | To |
|---|---|
| cell + | diode anode (the end without the stripe) |
| diode cathode (striped end) | Pico pin 39, `VSYS` |
| cell - | Pico pin 38, `GND` |

The joystick modules stay on `3V3(OUT)`, pin 36. Two 10k pots draw under a milliamp. The screen went on the same rail 2026-09-13, at 10 to 20mA with the charge pump running, so the tally is about 25mA of the ~300mA budget. Plenty of room.

The WiFi transmit spike, which is the real current question on this board, comes off `VSYS` and not this rail. The 18650 through the 1N4007 already carries it and the diode is a 1A part, so the screen changes nothing there.

**Controller battery voltage is deliberately not on the screen.** On a plain Pico, GP29/ADC3 is the `VSYS/3` sense pin and reading it is a one-liner. **On a Pico W and a Pico 2 W that pin is shared with the CYW43439's SPI clock.** Glitching the clock to the radio, on the board whose entire job is talking to the tank, is a bad trade for a number two resistors would give you properly. There is a second reason it would not work anyway: the cell feeds `VSYS` through the 1N4007, so the reading is cell minus a load-dependent 0.6V. If this is ever wanted, put a real divider straight off the cell into GP28, same as the tank does.

**The diode is also what lets USB and the cell be connected at the same time**, which is how the battery run gets debugged with a Serial Monitor still attached before the cable comes out.


## Radio bring-up

***CHASSIS ON BLOCKS.*** First build where a stick moves the tank, and the point of a radio is that it works when the tank is nowhere near you.

1. Power the tank, watch its Serial Monitor for `AP up:` and note the IP it prints.
2. Power this board. It should print `link UP` within a couple of seconds, with the tank's IP matching that banner. LED goes from fast blink to slow.
3. Sticks still centered, confirm the tank is receiving. `c` arriving 50 times a second prints `coast` 50 times a second on the tank's monitor, which is ugly but is the proof.
4. Nudge one stick. Confirm the right track moves, in the right direction.
5. Both sticks, full range, then let go and confirm it stops.
6. Pull power on this board mid-drive and confirm the tank coasts on its own.


## The screen

128x64 monochrome, four rows.

```
LINKED       -54dBm      row 1, size 1
L60            R-60      row 2, size 2, THE TANK'S OWN NUMBERS
batt 7.89V               row 3, size 1
tank up 412s             row 4, size 1
```

**Size 2 is ten characters wide, not twenty-one.** Each character advances 6 pixels per size step, so size 2 is 12px and `128 / 12 = 10`. `L-100` is five of those, 60px. That is why row 2 is two fixed halves at x=0 and x=68 rather than one string with spaces in it: the widest real case, both tracks at -100, would otherwise clip off the right edge exactly when you most want to read it.

**Row 2 shows what the tank says, not what was sent.** What this board sent is already known; what the tank did with it is not. The stick values only ever appear in the MISMATCH warning, where their disagreement with row 2 is the whole message.

Voltage prints from millivolts with `%d.%02dV`, so no float parsing anywhere. The `%02d` matters: 7089mV is 7.08V, and a bare `%d` would print it as 7.8V.

### STALE

The link being up is not the same as the tank being there. The tank can be off, out of range, or stuck inside `f` for half a minute with its AP still running. So anything older than 1000ms, which is five missed replies, reads as STALE and rows 2 and 3 go to dashes rather than showing a stopped clock.

### Row 4 priority

Highest first, each one outranking everything below it, ordered by how much you would want to know right now:

1. `no AP, retrying`
2. `TANK SILENT`
3. `*** E-STOP ***`
4. `LOW PACK 6.42V`
5. `MISMATCH <l> <r>`
6. `tank up 412s`, when nothing is wrong

### The mismatch rule

This board sends at 50Hz and hears back at 5Hz, so the reported numbers legitimately lag the sent ones by up to 200ms. A plain `tankL != lastSentL` would sit lit through every stick sweep and mean nothing.

**Only compare once the sticks have been still for 500ms**, which is two and a half report intervals plus flight time. Anything still disagreeing after that is not timing skew.

It is worth trusting because the round trip is exact. `setLeft()` applies the invert, `DRV8833::speed()` stores the number verbatim, and `leftSpeed()` undoes the invert. The deadband mapping happens further down on the duty cycle and never touches the stored speed. So with no packets lost the two numbers are equal, full stop.

Catches sustained packet loss, driving out of range, and a latched E-stop. Ignores every stick sweep, raw mode, and a silent tank.

### Where the screen code sits in `loop()`

**Above the 50Hz send gate**, which matters more than it looks. There are three early returns below that gate and one of them fires whenever the sticks have not moved, which is most of the time. Down there the screen would freeze the instant you let go of the sticks and would never redraw at all in raw mode.

The copied retry block also became an `if / else if` instead of `oled_test.ino`'s `if (...) { ... return; }`. That `return` had to go, because the send below it has to keep running with no screen attached.

**`Wire.setClock(400000)` goes after `Wire.begin()`, not before.** A full 128x64 flush is 1024 bytes, which is 93ms at the arduino-pico default of 100kHz. That would swallow four or five send ticks out of a 300ms failsafe budget. At 400kHz it is 23ms, roughly one tick, and the tank is already built to lose the odd packet. A stutter exactly once a second is the signature of this line not having taken.


## The status LED

Blue leg unwired, so red, green, and both-at-once amber is the whole palette. Amber is genuinely both dies lit, not a third color. Nothing blinks, since `LED_BUILTIN` is already the heartbeat on both boards.

| | RED | AMBER | GREEN |
|---|---|---|---|
| Controller | not joined | tank silent, E-stop, low pack, or mismatch | all good |
| Tank | E-stop latched | low pack, or nobody has ever talked to it | running normally |

Green means drive it, amber means read the screen, red means it is not going to work.

The tank's copy is the only thing that says anything about it once it is on battery with no USB attached. That is most of its value.


## Bring-up for the screen and the two-way link

Nothing here has been run yet. Same shape as the three radio stages: each one is provable on a Serial Monitor before the next is added, so when it breaks you know what broke it.

**Stage 1, the divider on the tank.** Serial only, no UDP, no LED, no screen. Build it with the pack disconnected and meter both resistors. Then meter the tap to ground with the pack on and the **Pico off**, and confirm about 2.5V rather than about 5.7V. That is what catches R1 and R2 swapped before GP28 ever sees it. Then `v`, calibrate `PACK_MV_FULL`, reflash, and check it against the meter. Drive both tracks and watch the number dip on break-loose. If it does not move at all you are reading a floating pin, not the pack.

**Stage 2, two-way UDP, both monitors, no screen.** The controller should print parsed telemetry about 5 times a second. Move a stick and confirm the reported speeds follow roughly a fifth of a second behind, which is expected and is the whole reason for the 500ms steady rule. **Then the important one: chassis on blocks, drive the full range, confirm nothing stutters.** A shared-socket problem would show up here as the tank going deaf the moment telemetry came on. Power the tank off mid-run and confirm the controller stops hearing it within a second. Check `p` for zero bad packets.

**Stage 3, the screen.** Push both sticks to -100 at once, the widest row 2 ever gets, and confirm nothing clips. Drive again and watch for a stutter exactly once a second, which is `Wire.setClock(400000)` not having taken. Unplug the screen and confirm the tank keeps driving, then plug it back in and confirm it returns within a second.

**Stage 4, the warning line.** Force each row 4 state rather than waiting to meet it. Tank off for TANK SILENT, and confirm it does not flicker at the boundary. E-stop latched over the tank's USB. For MISMATCH, hold a stick steady at 60 and latch the E-stop, so the tank reports 0 while the sticks say 60. **Confirm that sweeping the sticks normally never lights it**, which is the actual requirement. Toggle the echo off with `s` and confirm it still behaves, that is the `lastSentL` fix under test. Temporarily raise `PACK_FLOOR_MV` to prove the LOW PACK line renders, then put it back.

**Stage 5, the LEDs.** Re-run stage 4's forced states and confirm the LED tracks the screen. Then pull the tank's USB, run it on battery, and confirm the tank's own LED still tells you what is happening. That is the case it exists for.


## The cardboard controller

Three pieces of cardboard superglued together, breadboard and Pico glued on top, a joystick module either side. Photo in `controller_draft1.jpg`.

The modules ended up turned a quarter turn from how they sat loose on the bench, so the pot that reads forward/back is `VRx` now. Moving one jumper per module from `VRy` to `VRx` is the whole change on the hardware side. The sketch reads GP26 and GP27 and does not know or care which pot feeds them, so nothing in it changed except the labels and a warning on the `INVERT` flags.


## Bench log

| Date | Result |
|---|---|
| 2026-09-05 | First run, serial only. Both sticks read clean across the full range and settled back to `t 0 0` on release. Both read backwards, so `L_STICK_INVERT` and `R_STICK_INVERT` both went true. Nothing else needed changing. |
| 2026-09-05 | Stage 3, first run. Controller joined the tank's AP, packets landed, and the tank drove off the sticks. Worked start to finish with no changes to either sketch. |
| 2026-09-05 | Off USB and onto one 18650 through a 1N4007 into `VSYS`. Nothing in the sketch changed. |
| 2026-09-06 | Mounted on the cardboard controller. Signal wires moved `VRy` to `VRx` on both modules, and the two sticks swapped ADC pins so left is GP27 and right is GP26. Sketch labels updated to match. **Not yet re-tested, `INVERT` signs unverified.** |


## Open items

- **Nothing below has been bench tested yet.** The screen, the status LED, the pack divider and the two-way link all went in on 2026-09-13 and the staged bring-up has not been run.
- `display()` blocks for about 23ms once a second at 400kHz. That is roughly one missed 20ms send tick against a 300ms failsafe, which the protocol already tolerates. Worth remembering it is there if driving ever feels notchy at exactly 1Hz.
- **Check `badPackets` with `p` now and then.** Zero means the link is clean. A number climbing means it is not, and it is the only way to tell that apart from "the screen looks fine".
- **The `INVERT` flags have not been re-measured since the remount.** They were set on `VRy` with the modules loose. Reading the other pot on a module that has been turned a quarter turn has no reason to keep the same sign, so run `w` and sweep both sticks before driving anything.
- Centers are sampled at boot, so **a stick held off-center during the first second becomes the new zero.** `z` fixes it without a reset.
- No ramping and no rate limit on the numbers. A stick slammed forward asks for 0 to 100 in one 20ms tick, and the tank has no ramping either, so the pack sees the full inrush of both motors. Same open item as the tank end.
- Deadzone is 5% and untested. It is a guess off the joystick notes, not a measurement.
- `t 0 0` is not the same as `c`. Zero holds the tracks at zero duty rather than coasting them, and the tank's dead-man handles the real stop. Worth deciding at stage 3 whether a centered stick should send `c` instead.
- Range is unknown. It worked across a room, and nothing has been walked out to find where it drops.
- The dead-man has not been deliberately provoked since the tank end was written. Pulling controller power mid-drive is the test, and it is the exact case that matters when the tank drives out of range.
- **`c` at 50Hz floods the tank's Serial Monitor** with `coast` lines, because the tank prints on every command. Cosmetic, and only visible when the tank is on USB. Worth quietening on the tank end if it gets annoying.
- The AP password is in plain text in both sketches. Fine for a tank on blocks, worth knowing before anything else joins that network.
- No controller-side stop. Letting go of the sticks is the stop, plus the tank's own `x` E-stop over USB. The stick buttons are still unwired if a real one is wanted.
- The `f` deadband finder is refused over the link by the tank, so it stays a Serial Monitor command on that end.
