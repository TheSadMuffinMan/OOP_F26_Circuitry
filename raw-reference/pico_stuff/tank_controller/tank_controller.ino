/*
Tank controller, STAGE 3 (Pico W / Arduino)

Two joystick modules read as the two tracks of the Conqueror tank. Left stick forward/back is the left track, right stick forward/back is the right track, just like a skid-steer.

STAGE 3 (current state) SENDS FOR REAL, with the **TANK BEING THE ACCESS POINT**.

The tank's command set is in pico_stuff/robot_tank/robot_tank.ino. What this feeds it:
    t <left> <right>        both numbers -100..100
    c                       coast, sent while both sticks sit centered

THE LINK GOES BOTH WAYS. The tank answers five times a second with what it is actually doing, and that is what the screen shows:
    s <left> <right> <pack mV> <estop> <uptime s>


WIRING, SCREEN
---------------------------------------------------------------------------
SCREEN PIN   GP     PICO PHYS PIN   NOTE
GND          --     38             common with the Pico
VCC          --     36             3V3(OUT). The module has its own regulator
SDA          GP0    1              ***SDA GOES TO GP0***
SCL          GP1    2              ***SCL GOES TO GP1***

***THE RP2040's I2C PINS ARE FIXED, NOT ASSIGNABLE.***

STATUS LED
---------------------------------------------------------------------------
A 5mm RGB LED, blue leg unwired, long leg is the common one.
LED LEG   GP     PICO PHYS PIN   THROUGH
red       GP16   21              220 ohm
green     GP17   22              220 ohm
common    --     38 (GND)        nothing
blue      --     not wired

Red is not joined, green is joined and everything the tank reports is fine, amber (both dies lit at once) is joined but something on the screen wants reading.

WIRING, per joystick module
---------------------------------------------------------------------------
MODULE PIN     GP        NOTE
+5V            3V3(OUT)  ***THE SILKSCREEN LIES.*** Feed it 3.3V, never 5V.
GND            GND       common with the Pico
VRx            GP26/27   left stick GP27, right stick GP26.
VRy            --        not wired
SW             --        not wired

Only GP26, GP27 and GP28 reach the ADC :(

---------------------------------------------------------------------------
        TO DO:
1. WIRE UP THE VOLTAGE DIVIDER on tank.
2. Document & take pictures of current state.
3. Power the tank first and let its AP come up, then power this board.
4. Run `w` (raw mode) if anything reads wrong. Raw mode STOPS SENDING, so it is the safe place to sweep the sticks with the tank powered.
*/

#include <WiFi.h>
#include <WiFiUdp.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>


// Radio link, which must match the softAP block at the top of robot_tank.ino exactly.
const char *AP_SSID = "tank-pico";
const char *AP_PASS = "tankpico1234";
const int TANK_PORT  = 4210; // where the tank listens
const int LOCAL_PORT = 4211; // "this"/self end of the socket. It is what the tank's telemetry comes back to, because the tank answers whatever port it heard from.

// Where to send (addresses)
const IPAddress TANK_IP_FALLBACK(192, 168, 42, 1);
IPAddress tankIp = TANK_IP_FALLBACK;

const unsigned long JOIN_RETRY_MS = 2000;

WiFiUDP udp;
bool linkUp = false;
unsigned long lastJoinAttemptMs = 0;


const int L_STICK = 27; // left stick VRx  -> left track
const int R_STICK = 26; // right stick VRx -> right track
const bool L_STICK_INVERT = true;
const bool R_STICK_INVERT = true;

// 12-bit ADC, so a reading is 0..4095. `analogReadResolution()` in `setup()` asks for this explicitly
const int ADC_BITS = 12;
const int ADC_MAX = 4095;

// Deadzone quantifier/percentage:
const int DEADZONE_PCT = 5;

const int SAMPLES = 8;  // averaged per read, knocks the jitter down
const int CAL_SAMPLES = 64; // averaged at boot to find each center

// 50Hz. The tank coasts after 300ms of silence on the link, so keeps talking even when nothing about the sticks has changed.
const unsigned long SEND_INTERVAL_MS = 20;

int lCenter = ADC_MAX / 2;
int rCenter = ADC_MAX / 2;

bool echoOn = true;  // print what is being sent (on change only)
bool rawMode = false; // calibration mode ("w" mode), suspends sending

unsigned long lastSendMs = 0;
int lastSentL = 0;
int lastSentR = 0;

// When the commanded pair last changed. The mismatch check below needs to know how long the sticks have been sitting still.
unsigned long steadySinceMs = 0;

// Screen stuff, all copied from pico_stuff/oled_test/oled_test.ino
const int SDA_PIN = 0;
const int SCL_PIN = 1;

const int SCREEN_W = 128;
const int SCREEN_H = 64;
const uint8_t SCREEN_ADDR = 0x3C;

const unsigned long RETRY_MS = 1000;
const unsigned long REDRAW_MS = 1000;

// -1 means "no reset pin"
Adafruit_SSD1306 display(SCREEN_W, SCREEN_H, &Wire, -1);

bool screenUp = false;

// Status LED:
const int LED_RED = 16;  // GP16, phys 21
const int LED_GREEN = 17;  // GP17, phys 22

const bool COMMON_ANODE = false;   // flip if the colors come on backwards

// Telemetry from the tank; last known good values. Held across a dropped packet on purpose, see `serviceTelemetry()`
int tankL = 0;
int tankR = 0;
int tankMv = 0;
bool tankEstop = false;
unsigned long tankUpS = 0;

unsigned long lastTelemetryMs = 0;
unsigned long badPackets = 0;

// The link can be up while the tank is off or busy. Five missed replies at 200ms.
const unsigned long TELEM_STALE_MS = 1000;

const long PACK_FLOOR_MV = 6500;   // must match robot_tank.ino

// The tank reports at 5Hz and this sends at 50Hz, so the two numbers legitimately differ for up to a fifth of a second after every stick move.
const unsigned long STEADY_MS = 500;
const int MISMATCH_TOL = 2;

// Averaged, because a single analogRead off a 10k pot wanders by a few counts and that wander shows up as the last digit of the percentage flickering forever.
int readRaw(int pin, int samples) {
	long total = 0;
	for (int i = 0; i < samples; i++) total += analogRead(pin);
	return (total / samples);
}

// Raw count --> -100..100. The two halves of the travel are scaled separately (together causes issues)
int stickPercent(int raw, int center, bool invert) {
	long span = (raw >= center) ? (ADC_MAX - center) : center;
	if (span <= 0) return 0;

	long pct = (long)(raw - center) * 100 / span;

	if (pct > -DEADZONE_PCT && pct < DEADZONE_PCT) return 0;

	if (pct > 0) pct = (pct - DEADZONE_PCT) * 100 / (100 - DEADZONE_PCT);
	else pct = (pct + DEADZONE_PCT) * 100 / (100 - DEADZONE_PCT);

	if (pct >  100) pct =  100;
	if (pct < -100) pct = -100;

	return invert ? -pct : pct;
}

// Sampling both centers
void calibrate() {
	Serial.println("centering, hands off the sticks.");
	delay(300);

	lCenter = readRaw(L_STICK, CAL_SAMPLES);
	rCenter = readRaw(R_STICK, CAL_SAMPLES);

	Serial.print("center L="); Serial.print(lCenter);
	Serial.print("  R="); Serial.print(rCenter);
	Serial.print("   (half scale is "); Serial.print(ADC_MAX / 2); Serial.println(")");
}


// Radio link, non-blocking. Called every loop, and does nothing at all while the link is up. All this does is notice, say so, and keep knocking.
void serviceJoin() {
	bool now = (WiFi.status() == WL_CONNECTED);

	if (now != linkUp) {
		linkUp = now;

		if (linkUp) {
			IPAddress gw = WiFi.gatewayIP();
			tankIp = (gw[0] == 0) ? TANK_IP_FALLBACK : gw;

			udp.begin(LOCAL_PORT);

			Serial.print("link UP   joined \""); Serial.print(AP_SSID);
			Serial.print("\"  me "); Serial.print(WiFi.localIP());
			Serial.print("  tank "); Serial.print(tankIp);
			Serial.print(":"); Serial.println(TANK_PORT);
			if (gw[0] == 0) Serial.println("  (gateway read as 0.0.0.0, using the fallback IP)");
		} else {
			Serial.println("link DOWN -- tank will coast on its own after 300ms. Retrying.");
		}
	}

	if (linkUp) return;

	if (millis() - lastJoinAttemptMs > JOIN_RETRY_MS) {
		lastJoinAttemptMs = millis();
		WiFi.begin(AP_SSID, AP_PASS);
	}
}

void sendToTank(const char *cmd) {
	if (!linkUp) return;

	udp.beginPacket(tankIp, TANK_PORT);
	udp.write((const uint8_t *)cmd, strlen(cmd));
	udp.endPacket();
}


// The socket is already bound: `serviceJoin()` calls `udp.begin(LOCAL_PORT)` when the link comes up
void serviceTelemetry() {
	int size = udp.parsePacket();
	if (size <= 0) return;

	char buf[64];
	int len = udp.read(buf, sizeof(buf) - 1);
	if (len <= 0) return;
	buf[len] = '\0';

	int l, r, mv, es;
	unsigned long up;

	// sscanf returns how many fields it converted, so a garbled packet comes back under 5. Drop it and **KEEP THE LAST GOOD VALUES**. Zeroing them out flashes 0 speeds and 0.00V on the screen for a fifth of a second.
	if (sscanf(buf, "s %d %d %d %d %lu", &l, &r, &mv, &es, &up) != 5) {
		badPackets++;
		return;
	}

	tankL = l;
	tankR = r;
	tankMv = mv;
	tankEstop = (es != 0);
	tankUpS = up;
	lastTelemetryMs = millis();
}


// Link up is not the same as tank present. The tank can be off, or stuck inside `f` for half a minute, with the AP still running on its radio.
bool telemFresh() {
	return lastTelemetryMs != 0 && millis() - lastTelemetryMs < TELEM_STALE_MS;
}


// DEBUG code; the round trip is exact: `setLeft()` applies the invert, `DRV8833::speed()` stores the number verbatim, and `leftSpeed()` undoes the invert.
bool mismatch() {
	if (rawMode) return false; // not sending, so there is nothing to compare against
	if (!telemFresh()) return false; // STALE already covers this and says it better
	if (millis() - steadySinceMs < STEADY_MS) return false;

	return abs(tankL - lastSentL) > MISMATCH_TOL || abs(tankR - lastSentR) > MISMATCH_TOL;
}

// Blue wire has been pulled off LED, so red, green, and both-at-once amber is the entire palette.
const int ST_RED = 0;
const int ST_AMBER = 1;
const int ST_GREEN = 2;

// On a common anode part the pin has to go LOW to light the leg, which is what the flag sorts out.
void setStatusLed(int state) {
	bool red = (state == ST_RED || state == ST_AMBER);
	bool green = (state == ST_GREEN || state == ST_AMBER);

	if (COMMON_ANODE) {
		red = !red;
		green = !green;
	}

	digitalWrite(LED_RED, red ? HIGH : LOW);
	digitalWrite(LED_GREEN, green ? HIGH : LOW);
}


// Green means drive it, amber means read the screen, red means it is not going to work.
int controllerLedState() {
	if (!linkUp) return ST_RED;
	if (!telemFresh() || tankEstop || tankMv < PACK_FLOOR_MV || mismatch()) return ST_AMBER;
	return ST_GREEN;
}


// Screen stuff, walks every legal 7-bit address and prints whoever acknowledges.
// Diagnostic code; if the screen does not show up here, the problem is wiring or power.
void scanBus() {
	Serial.println("Scanning I2C...");
	int found = 0;

	for (uint8_t addr = 1; addr < 127; addr++) {
		Wire.beginTransmission(addr);
		if (Wire.endTransmission() == 0) {
			Serial.print("  device at 0x");
			Serial.println(addr, HEX);
			found++;
		}
	}

	if (found == 0) {
		Serial.println("  nothing answered. Either the screen is not plugged in yet, or check");
		Serial.println("  SDA on GP0, SCL on GP1, and that VCC and GND are on.");
	}
}


// I2C devices pulls the line low to acknowledge its own address, so a zero back means success
bool screenAnswers() {
	Wire.beginTransmission(SCREEN_ADDR);
	return Wire.endTransmission() == 0;
}


// Safe to call over and over, which is the point: the screen may show up on the bus long after this sketch starts running.
bool startScreen() {
	if (!screenAnswers()) {
		return false;
	}

	// `periphBegin = false` because `setup()` already called `Wire.begin()` with the pins it wants, and the library has no business re-opening the bus underneath me
	if (!display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDR, true, false)) {
		return false;
	}

	display.clearDisplay(); // The buffer starts full of the Adafruit splash bitmap
	display.setTextColor(SSD1306_WHITE);


	display.display(); // Nothing reaches the glass until this is called

	return true;
}


// Millivolts as "7.89V" into a caller's buffer. The %02d matters: 7089mV is 7.08V, and a bare %d would print it as 7.8V.
void formatVolts(char *out, size_t n, int mv) {
	snprintf(out, n, "%d.%02dV", mv / 1000, (mv % 1000) / 10);
}


// Four rows. The tank's own numbers come first because what this board sent is already known and what the tank did with it is not.
// ***SIZE 2 IS TEN CHARACTERS WIDE, NOT TWENTY-ONE.***
// Each character advances 6 pixels per size step, so size 2 is 12px and 128/12 = 10. "L-100" is five of them, 60px, which is why row 2 is two fixed halves at x = 0 and x = 68 rather than one string with spaces in it.
void drawScreen() {
	display.clearDisplay();
	char buf[24];
	char volts[12];

	// Row 1: link state, and how strong the radio is.
	display.setTextSize(1);
	display.setCursor(0, 0);
	if (!linkUp) display.print("NO LINK");
	else if (!telemFresh()) display.print("STALE");
	else display.print("LINKED");

	if (linkUp) {
		// RSSI is measured here rather than shipped in the packet because the tank is the AP and has no single peer to report about. Once a redraw, it is a driver call.
		snprintf(buf, sizeof(buf), "%ddBm", WiFi.RSSI());
		// Cast, because strlen() is unsigned and a subtraction that went negative would wrap into a huge positive x instead of going off the left edge lol
		display.setCursor(SCREEN_W - 6 * (int)strlen(buf), 0);
		display.print(buf);
	}

	// Row 2: the speeds the tank says it is running
	display.setTextSize(2);

	display.setCursor(0, 16);
	if (telemFresh()) {display.print("L"); display.print(tankL);}
	else display.print("L--");

	display.setCursor(68, 16);
	if (telemFresh()) {display.print("R"); display.print(tankR);}
	else display.print("R--");

                                    // Row 3: pack voltage. ***STILL NEED TO DO***
	display.setTextSize(1);
	display.setCursor(0, 38);
	if (telemFresh()) {
		formatVolts(volts, sizeof(volts), tankMv);
		display.print("batt ");
		display.print(volts);
	} else {
		display.print("batt --.--V");
	}

	// Row 4: the loudest thing that is true, or the uptime when nothing is wrong. Ordered by how much you would want to know about it right now.
	display.setCursor(0, 52);

	if (!linkUp) display.print("no AP, retrying");
	else if (!telemFresh()) display.print("TANK SILENT");
	else if (tankEstop) display.print("*** E-STOP ***");
	else if (tankMv < PACK_FLOOR_MV) {
		formatVolts(volts, sizeof(volts), tankMv);
		display.print("LOW PACK ");
		display.print(volts);
	}
	else if (mismatch()) {
		// The *ONLY* place the stick values ever appear. They are shown because they DISAGREE with row 2, which is the whole message/point
		snprintf(buf, sizeof(buf), "MISMATCH %d %d", lastSentL, lastSentR);
		display.print(buf);
	}
	else {
		snprintf(buf, sizeof(buf), "tank up %lus", tankUpS);
		display.print(buf);
	}

	display.display();
}


// Serial protocol
void printHelp() {
	Serial.println();
	Serial.println("Commands (Serial Monitor, line ending = Newline):");
	Serial.println("  s    echo on / off, prints what is being sent (on change only)");
	Serial.println("  w    raw mode, prints ADC counts and STOPS SENDING"); // Can't be `r`; controls the right track inside the tank.
	Serial.println("  z    re-zero, samples both centers again (hands off!)");
	Serial.println("  p    what the tank last reported, and the bad packet count");
	Serial.println("  ?    this help");
	Serial.println();
}


// The real magic
void setup() {
	Serial.begin(115200);
	analogReadResolution(ADC_BITS);

	pinMode(LED_BUILTIN, OUTPUT);

	pinMode(LED_RED, OUTPUT);
	pinMode(LED_GREEN, OUTPUT);
	setStatusLed(ST_RED); // not joined until proven otherwise

	// Give USB serial up to 3s to enumerate, then print the banner anyway.
	while (!Serial && millis() < 3000) {}

	Serial.println();
	Serial.println("Tank controller BABY. Two sticks, X axes only, two-way UDP + OLED");
	Serial.print("LEFT  stick VRx=GP");  Serial.print(L_STICK);
	Serial.println(L_STICK_INVERT ? "  (inverted)" : "");
	Serial.print("RIGHT stick VRx=GP");  Serial.print(R_STICK);
	Serial.println(R_STICK_INVERT ? "  (inverted)" : "");
	Serial.print("Deadzone "); Serial.print(DEADZONE_PCT);
	Serial.print("%, sending at "); Serial.print(1000 / SEND_INTERVAL_MS);
	Serial.println(" Hz");

	calibrate();

	Wire.setSDA(SDA_PIN);
	Wire.setSCL(SCL_PIN);
	Wire.begin();

	// ***AFTER Wire.begin(), NOT BEFORE.*** A full 128x64 flush is 1024 bytes, which is 93ms at the 100kHz default and would swallow four or five send ticks out of a 300ms failsafe budget. At 400kHz it is 23ms, about one tick, and the tank is built to lose those.
	Wire.setClock(400000);

	scanBus();

	screenUp = startScreen();
	Serial.println(screenUp ? "SSD1306 up" : "No screen on the bus. Knocking once a second, plug it in whenever.");

	Serial.print("joining \""); Serial.print(AP_SSID); Serial.println("\"...");
	WiFi.begin(AP_SSID, AP_PASS);
	lastJoinAttemptMs = millis();

	printHelp();
}


// Actual operation
void loop() {
	serviceJoin();

	// Blink, proof of life. Slow when the link is up, fast when it is not.
	int period = linkUp ? 500 : 100;
	digitalWrite(LED_BUILTIN, (millis() / period) % 2);

	// Serial command parser
	static String line = "";

	while (Serial.available()) {
		char ch = Serial.read();

		if (ch == '\n' || ch == '\r') {
			line.trim();
			if (line.length() > 0) handleCommand(line);
			line = "";
		} else {
			line += ch;
		}
	}

	serviceTelemetry();

	setStatusLed(controllerLedState());

	// Screen. This sits ABOVE the send gate on purpose: there are three early returns below it, and the one at the bottom fires whenever the sticks have not moved, which is most of the time. Down there the screen would freeze the moment you let go.
	static unsigned long lastScreenMs = 0;

	if (!screenUp) {
		// Knock once a second so the screen can be plugged in at any point.
		if (millis() - lastScreenMs >= RETRY_MS) {
			lastScreenMs = millis();
			screenUp = startScreen();
			if (screenUp) Serial.println("SSD1306 up");
		}
	} else if (millis() - lastScreenMs >= REDRAW_MS) {
		// No return in either branch. The 50Hz send below has to keep running with no screen attached
		lastScreenMs = millis();
		drawScreen();
	}

	if (millis() - lastSendMs < SEND_INTERVAL_MS) return;
	lastSendMs = millis();

	int lRaw = readRaw(L_STICK, SAMPLES);
	int rRaw = readRaw(R_STICK, SAMPLES);

    // Centering a div is (conceptually) easy lol
	if (rawMode) {
		Serial.print("raw  L="); Serial.print(lRaw);
		Serial.print(" ("); Serial.print(lRaw - lCenter); Serial.print(" off center)");
		Serial.print("   R="); Serial.print(rRaw);
		Serial.print(" ("); Serial.print(rRaw - rCenter); Serial.println(" off center)");
		return;
	}

	int l = stickPercent(lRaw, lCenter, L_STICK_INVERT);
	int r = stickPercent(rRaw, rCenter, R_STICK_INVERT);

	// Both sticks centered coasts the tank rather than holding it at zero duty.
	char packet[24];

	if (l == 0 && r == 0) {
		strcpy(packet, "c");
	} else {
		snprintf(packet, sizeof(packet), "t %d %d", l, r);
	}

	// EVERY tick, changed or not. Also means UDP is free to drop a packet here and there, which is why UDP is so great
	sendToTank(packet);

	// Bookkeeping happens whether the echo is on or not
	bool changed = (l != lastSentL || r != lastSentR);
	if (changed) steadySinceMs = millis();

	lastSentL = l;
	lastSentR = r;

	// The echo is the opposite of the send: on change only, because I'm reading it and 50 identical lines a second is unreadable lol
	if (echoOn && changed) {
		Serial.print("-> ");
		Serial.println(packet);
	}
}

// Always make sure this is accurate lol. Will cause a huge headache if things are mismatched. Ask me how I know
void handleCommand(String cmd) {
	char c = cmd.charAt(0);

	if (c == 's') {
		echoOn = !echoOn;
		Serial.println(echoOn ? "echo on" : "echo off");
	}
	else if (c == 'w') {
		rawMode = !rawMode;

		if (rawMode) {
			sendToTank("c");
			Serial.println("raw mode -- SENDING STOPPED, sent c");
		} else {
			Serial.println("command mode -- sending resumed");
		}
	}
	else if (c == 'z') {
		calibrate();
	}
	else if (c == 'p') {
		if (!telemFresh()) {
			Serial.println("no telemetry. Tank off, out of range, or busy inside f.");
		} else {
			char volts[12];
			formatVolts(volts, sizeof(volts), tankMv);
			Serial.print("tank  L="); Serial.print(tankL);
			Serial.print("  R="); Serial.print(tankR);
			Serial.print("  pack "); Serial.print(volts);
			Serial.print(tankEstop ? "  E-STOPPED" : "");
			Serial.print("  up "); Serial.print(tankUpS);
			Serial.println("s");
		}
		// Zero here means the link is clean. A climbing number means it is not
		Serial.print("bad packets: ");
		Serial.println(badPackets);
	}
	else if (c == '?') {
		printHelp();
	}
	else {
		Serial.print("? unknown: ");
		Serial.println(cmd);
	}
}
