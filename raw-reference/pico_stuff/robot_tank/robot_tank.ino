/*
ELEGOO Conqueror tank, both tracks on one DRV8833 (Pico 2 W / Arduino)

One DRV8833 breakout covers the whole drivetrain: channel A is the left track, channel B is the right.

WIRING of the DRV8833 breakout
---------------------------------------------------------------------------
The left column of the board reads top to bottom:
  NC, AIN2, AIN1, STBY, BIN1, BIN2, NC, GND

**AIN2 IS ABOVE AIN1.**

  MODULE PIN     GP        NOTE
  AIN2           GP12      left track, gets PWM going reverse
  AIN1           GP11      left track, gets PWM going forward
  STBY           GP13      nSLEEP for BOTH channels. HIGH or nothing moves.
  BIN1           GP14      right track, gets PWM going forward
  BIN2           GP15      right track, gets PWM going reverse

Right column, top to bottom: VM, NC, GND, AO1, AO2, BO2, BO1, GND

  AO1 / AO2      --        left track motor terminals
  BO1 / BO2      --        right track motor terminals
  VM             --        tank battery positive (stock ELEGOO pack)
  GND            --        common with Pico GND and battery negative

***DO NOT EXCEED 10.8V ON VM***

TRUTH TABLE (per channel)
  IN1  IN2   result
  0    0     coast
  1    0     forward
  0    1     reverse
  1    1     brake

WIRING PACK VOLTAGE DIVIDER
Reads the same pack that feeds VM. Nothing new is powered here, only measured. The pack has a 6.5V discharge floor and nothing used to watch it, so this is the number the controller's screen puts in front of you.

  FROM              TO                    PICO PHYS PIN   NOTE
  pack +            R1 (10k) one leg      --              same node as VM
  R1 other leg      R2 (4.7k) + GP28      34              the tap. ***THIS IS THE ADC PIN***
  R2 other leg      AGND                  33              analog ground, next door to GP28
  tap               100nF to AGND         33              filters the 20kHz PWM ripple
  pack -            Pico GND              38              ALREADY BONDED for the DRV8833

***R1 GOES ON TOP.*** 10k to pack +, 4.7k to ground. Swapped, the tap sits at 5.7V and GP28 does not survive it. Meter the tap before connecting GP28.

The divider ratio is 4.7 / 14.7 = 0.3197, so a 8.4V pack puts 2.69V on a 3.3V pin. It pegs at 10.32V, which is just under the DRV8833's VM limit, so a reading of 4095 means something is badly wrong with what got plugged in.

Leave the divider connected permanently. With the pack live and the Pico off, about 0.68mA flows into GP28's ESD clamp, which the 10k top resistor keeps inside what a clamp shrugs off. A jumper you have to remember to fit gives you 0.00V, which looks exactly like a flat pack.

***CALIBRATE PACK_MV_FULL BEFORE TRUSTING THE NUMBER.*** 5% resistors put the ratio up to 6.9% off, which is 0.55V at 7.89V, most of the margin you are trying to measure. Meter the pack, run `v` for the raw counts, then PACK_MV_FULL = metered_mV * 4095 / counts. That one constant absorbs the resistor tolerance and the ADC reference error together.

WIRING for STATUS LED
Same 5mm RGB LED and same pins as the controller, see pico_stuff/oled_test/oled_test.ino for the long version. Blue leg unwired, long leg is the common one.
    LED LEG   GP     PICO PHYS PIN   THROUGH
    red       GP16   21              220 ohm
    green     GP17   22              220 ohm
    common    --     23 or 38 (GND)  nothing
    blue      --     not wired

TELEMETRY
The tank answers five times a second, and it sends one line back to whoever last commanded it:
    s <left> <right> <pack mV> <estop> <uptime s>
*/

#include <WiFi.h>
#include <WiFiUdp.h>
#include "drv8833.h"

// Password must be at least 8 characters or softAP() refuses to come up
const char *AP_SSID = "tank-pico";
const char *AP_PASS = "tankpico1234";
const int   UDP_PORT = 4210;

WiFiUDP udp;

// CHECK PINS BEFORE FIRING!!!
const int L_IN2 = 12; // AIN2
const int L_IN1 = 11; // AIN1
const int M_STBY = 13; // shared by both channels
const int R_IN1 = 14; // BIN1
const int R_IN2 = 15; // BIN2

// Pack voltage sense, 10k/4.7k divider into GP28. See the wiring block at the top
const int VBAT_PIN = 28;

// *** REQUIRES CALIBRATION***, see `v`
const long PACK_MV_FULL = 10321;

const int  PACK_SAMPLES  = 8;
const long PACK_FLOOR_MV = 6500; // reported only

// Status LED, same wiring as the controller
const int LED_RED   = 16;
const int LED_GREEN = 17;
const bool COMMON_ANODE = false;

// Flip one of these if a track drives the wrong way
const bool LEFT_INVERT  = true;
const bool RIGHT_INVERT = false;

// Measured break-loose point, from `f` on the bench PSU at 7 to 8.2V. Below this the track just sits there. speed() maps 1..100 onto this..100 so the whole command range does something
const int LEFT_DEADBAND  = 70;
const int RIGHT_DEADBAND = 70;

// Dead-man timeout, split by where the last command came from
const unsigned long FAILSAFE_SERIAL_MS = 2000;
const unsigned long FAILSAFE_LINK_MS   = 300;

// Both objects are handed the same STBY pin on purpose. Either one can put the whole output stage to sleep, which is exactly what the E-stop wants
DRV8833 left("L", L_IN1, L_IN2, M_STBY);
DRV8833 right("R", R_IN1, R_IN2, M_STBY);

unsigned long lastCommandMs = 0;
bool lastCommandFromLink = false;
bool estopped = false;

// Who to answer. Learned off the first packet that arrives, never typed in
IPAddress peerIp;
uint16_t peerPort = 0;
bool peerKnown = false;

unsigned long lastTelemetryMs = 0;
const unsigned long TELEMETRY_MS = 200; // 5Hz, one reply per ten commands in

int lastPackMv = 0;


// Status LED
const int ST_RED   = 0;
const int ST_AMBER = 1;
const int ST_GREEN = 2;

void setStatusLed(int state) {
	bool red   = (state == ST_RED   || state == ST_AMBER);
	bool green = (state == ST_GREEN || state == ST_AMBER);

	if (COMMON_ANODE) {
		red   = !red;
		green = !green;
	}

	digitalWrite(LED_RED,   red   ? HIGH : LOW);
	digitalWrite(LED_GREEN, green ? HIGH : LOW);
}


// The invert flags live here rather than in the class, so drv8833.h stays the same file that is sitting in pico_stuff/classes/
int setLeft(int pct) {
	left.speed(LEFT_INVERT ? -pct : pct);
	return pct;
}

int setRight(int pct) {
	right.speed(RIGHT_INVERT ? -pct : pct);
	return pct;
}

// What the track is actually doing, with the invert undone so it reads back the way it was typed
int leftSpeed()  {return LEFT_INVERT  ? -left.speed()  : left.speed();}
int rightSpeed() {return RIGHT_INVERT ? -right.speed() : right.speed();}

void setBoth(int l, int r) {
	setLeft(l);
	setRight(r);
}

void brakeBoth() {
	left.brake();
	right.brake();
}

void coastBoth() {
	left.coast();
	right.coast();
}

bool moving() {return left.speed() != 0 || right.speed() != 0;}

void reportSpeeds() {
	Serial.print("  L=");
	Serial.print(leftSpeed());
	Serial.print("%  R=");
	Serial.print(rightSpeed());
	Serial.println("%");
}


// E-stop, coasts the inputs first, then cut STBY, so the chip's whole output stage is off
void estopEngage() {
	coastBoth();
	left.enable(false); // shared pin, drops both channels
	estopped = true;
	Serial.println("*** E-STOP! Outputs disabled at STBY. Tracks freewheeling. Send x to clear. ***");
}

void estopClear() {
	left.enable(true);
	right.enable(true);
	coastBoth();
	estopped = false;
	Serial.println("e-stop cleared");
}


// Abort for the blocking commands
bool aborted() {
	if (!Serial.available()) return false;

	// Drain everything sitting in the buffer, including the line ending
	while (Serial.available()) Serial.read();

	coastBoth();
	lastCommandMs = millis();
	Serial.println("aborted -- coasting");
	return true;
}

// Returns false if the run was aborted, so we can bail out
bool waitMs(unsigned long ms) {
	unsigned long start = millis();
	while (millis() - start < ms) {
		if (aborted()) return false;
	}
	return true;
}


// Deadband finder, creeps both tracks up together
void findMinSpeed(int step = 2, int dwellMs = 700) {
	int savedL = left.deadband();
	int savedR = right.deadband();
	left.deadband(0);
	right.deadband(0);

	Serial.println("Creeping both tracks up on raw duty, deadband compensation off.");
	Serial.println("Watch each track and note where it breaks loose.");

	bool finished = true;

	for (int pct = 0; pct <= 100; pct += step) {
		setBoth(pct, pct);
		Serial.print("  ");
		Serial.print(pct);
		Serial.println("%");
		if (!waitMs(dwellMs)) {
			finished = false;
			break;
		}
	}

	coastBoth();
	left.deadband(savedL);
	right.deadband(savedR);

	if (finished) Serial.println("Stopped (coasting).");

	Serial.print("deadband compensation back on: L=");
	Serial.print(savedL);
	Serial.print("%  R=");
	Serial.print(savedR);
	Serial.println("%");
}


// Radio link
void handleCommand(String cmd); // defined at bottom

// Reads one UDP datagram, if there is one, and runs it through the same parser the Serial Monitor uses. Called every loop
void serviceLink() {
	int size = udp.parsePacket();
	if (size <= 0) return;

	// Learning the reply address
	peerIp = udp.remoteIP();
	peerPort = udp.remotePort();
	peerKnown = true;

	char buf[64];
	int len = udp.read(buf, sizeof(buf) - 1);
	if (len <= 0) return;
	buf[len] = '\0';

	String cmd = String(buf);
	cmd.trim();
	if (cmd.length() == 0) return;

	// `f` blocks for over half a minute
	if (cmd.charAt(0) == 'f') {
		Serial.println("link: refusing f, run it from the Serial Monitor");
		return;
	}

	lastCommandMs = millis();
	lastCommandFromLink = true;
	handleCommand(cmd);
}


// Pack voltage and telemetry, pack millivolts through the divider
int readPackMv() {
	long total = 0;
	for (int i = 0; i < PACK_SAMPLES; i++) total += analogRead(VBAT_PIN);
	long counts = total / PACK_SAMPLES;
	return (int)(counts * PACK_MV_FULL / 4095);
}

void formatVolts(char *out, size_t n, int mv) {
	snprintf(out, n, "%d.%02dV", mv / 1000, (mv % 1000) / 10);
}


// What the LED should be showing. Uses the cached voltage so this does not re-read the ADC
int tankLedState() {
	if (estopped) return ST_RED;
	if (lastPackMv < PACK_FLOOR_MV || !peerKnown) return ST_AMBER;
	return ST_GREEN;
}


// ***MUST NEVER TOUCH lastCommandMs.*** The dead-man timer below compares against it, so a tank that counted its own replies as commands would never coast on a dropped radio. That is the worst thing that could go wrong lol
void sendTelemetry() {
	lastPackMv = readPackMv();

	if (!peerKnown) return;

	char buf[48];
	snprintf(buf, sizeof(buf), "s %d %d %d %d %lu", leftSpeed(), rightSpeed(), lastPackMv, estopped ? 1 : 0, millis() / 1000);

	udp.beginPacket(peerIp, peerPort);
	udp.write((const uint8_t *)buf, strlen(buf));
	udp.endPacket();
}

void printHelp() {
	Serial.println();
	Serial.println("Commands (Serial Monitor, line ending = Newline):");
	Serial.println("  <number>    both tracks, -100..100   e.g.  40   -65   0");
	Serial.println("  l <n>       left track only");
	Serial.println("  r <n>       right track only");
	Serial.println("  t <l> <r>   tank steer, both tracks at once   e.g.  t 60 -60");
	Serial.println("  b           brake both (hard stop)");
	Serial.println("  c           coast both (freewheel)");
	Serial.println("  f           find deadband, creeps both tracks up (compensation off)");
	Serial.println("  d <n>       set deadband on both tracks, 0..99");
	Serial.println("  v           pack voltage, raw counts and mV. Use it to calibrate.");
	Serial.println("  ?           this help");
	Serial.println("  x           E-STOP latch / clear (drops STBY)");
	Serial.println();
	Serial.println("While f is running, ANY input stops it. A bare Enter is quickest.");
	Serial.println();
}

void setup() {
	Serial.begin(115200);

	left.begin();
	right.begin();
	left.deadband(LEFT_DEADBAND);
	right.deadband(RIGHT_DEADBAND);
	pinMode(LED_BUILTIN, OUTPUT);

	pinMode(LED_RED,   OUTPUT);
	pinMode(LED_GREEN, OUTPUT);
	setStatusLed(ST_AMBER); // amber until somebody talks to us

	// ***THE CORE DEFAULTS TO 10 BIT.***
	analogReadResolution(12);

	// Give USB serial up to 3s to enumerate, then print the banner anyway.
	while (!Serial && millis() < 3000) {}

	Serial.println();
	Serial.println("Custom Conqueror; two tracks on one DRV8833");
	Serial.print("LEFT  AIN1=GP"); Serial.print(L_IN1);
	Serial.print("  AIN2=GP"); Serial.print(L_IN2);
	Serial.println(LEFT_INVERT ? "  (inverted)" : "");
	Serial.print("RIGHT BIN1=GP"); Serial.print(R_IN1);
	Serial.print("  BIN2=GP"); Serial.print(R_IN2);
	Serial.println(RIGHT_INVERT ? "  (inverted)" : "");
	Serial.print("STBY=GP"); Serial.println(M_STBY);
	Serial.print("Deadband L="); Serial.print(LEFT_DEADBAND);
	Serial.print("%  R="); Serial.print(RIGHT_DEADBAND);
	Serial.println("%");
	Serial.println("PWM at 20000 Hz");
	Serial.print("Failsafe "); Serial.print(FAILSAFE_SERIAL_MS);
	Serial.print(" ms serial, "); Serial.print(FAILSAFE_LINK_MS);
	Serial.println(" ms link");

	// Access point, so no router is involved and this works away from the house
	if (WiFi.softAP(AP_SSID, AP_PASS)) {
		udp.begin(UDP_PORT);
		Serial.print("AP up: SSID \""); Serial.print(AP_SSID);
		Serial.print("\"  IP "); Serial.print(WiFi.softAPIP());
		Serial.print("  UDP port "); Serial.println(UDP_PORT);
	} else {
		Serial.println("*** softAP FAILED. Serial control still works. ***");
	}
	// Read the pack once before anything moves, so a flat one is visible at the banner.
	lastPackMv = readPackMv();
	char volts[12];
	formatVolts(volts, sizeof(volts), lastPackMv);
	Serial.print("Pack ");
	Serial.print(volts);
	Serial.println(lastPackMv < PACK_FLOOR_MV ? "  *** UNDER THE 6.5V FLOOR ***" : "");

	Serial.println("VM must be 2.7V to 10.8V.");
	printHelp();

	lastCommandMs = millis();
}

void loop() {
	// Blink, proof of life. Solid when latched
	digitalWrite(LED_BUILTIN, estopped ? HIGH : (millis() / 500) % 2);

	serviceLink();

	// Dead-man timer. Quiet link + moving tank = STOP
	unsigned long limit = lastCommandFromLink ? FAILSAFE_LINK_MS : FAILSAFE_SERIAL_MS;

	if (!estopped && moving() && millis() - lastCommandMs > limit) {
		coastBoth();
		Serial.println("failsafe -- no command, coasting");
	}

	// Serial command parser
	static String line = "";

	while (Serial.available()) {
		char ch = Serial.read();

		if (ch == '\n' || ch == '\r') {
			line.trim();

			if (line.length() > 0) {
				lastCommandMs = millis();
				lastCommandFromLink = false;
				handleCommand(line);
			}

			line = "";
		} else {
			line += ch;
		}
	}

	// Telemetry, 5Hz
	if (millis() - lastTelemetryMs >= TELEMETRY_MS) {
		lastTelemetryMs = millis();
		sendTelemetry();
		setStatusLed(tankLedState());
	}
}


void handleCommand(String cmd) {
	char c = cmd.charAt(0);

	// "x" and "?" still work while latched; everything else is refused
	if (estopped && c != 'x' && c != '?') {
		Serial.println("E-STOPPED -- send x to clear");
		return;
	}

	if (c == 'x') {
		if (estopped) estopClear();
		else estopEngage();
	}
	else if (c == 'b') {
		brakeBoth();
		Serial.println("brake");
	}
	else if (c == 'c') {
		coastBoth();
		Serial.println("coast");
	}
	else if (c == 'f') {
		findMinSpeed();
	}
	else if (c == 'd') {
		left.deadband(cmd.substring(1).toInt());
		right.deadband(cmd.substring(1).toInt());
		Serial.print("deadband L=");
		Serial.print(left.deadband());
		Serial.print("%  R=");
		Serial.print(right.deadband());
		Serial.println("%");
	}
	else if (c == 'v') {
		// Raw counts are what the calibration needs: PACK_MV_FULL = ((metered_mV * 4095) / counts)
		long total = 0;
		for (int i = 0; i < PACK_SAMPLES; i++) total += analogRead(VBAT_PIN);
		long counts = total / PACK_SAMPLES;

		char volts[12];
		formatVolts(volts, sizeof(volts), (int)(counts * PACK_MV_FULL / 4095));

		Serial.print("pack ");
		Serial.print(volts);
		Serial.print("  (");
		Serial.print(counts);
		Serial.print(" counts, PACK_MV_FULL=");
		Serial.print(PACK_MV_FULL);
		Serial.println(")");
	}
	else if (c == '?') {
		printHelp();
	}
	else if (c == 'l') {
		setLeft(cmd.substring(1).toInt());
		reportSpeeds();
	}
	else if (c == 'r') {
		setRight(cmd.substring(1).toInt());
		reportSpeeds();
	}
	else if (c == 't') {
		// "t 60 -60" -> left 60, right -60. Needs both numbers, so the space is found first
		String rest = cmd.substring(1);
		rest.trim();
		int sp = rest.indexOf(' ');

		if (sp < 0) {
			Serial.println("t needs two numbers, e.g.  t 60 -60");
			return;
		}

		setBoth(rest.substring(0, sp).toInt(), rest.substring(sp + 1).toInt());
		reportSpeeds();
	}
	else if (c == '-' || (c >= '0' && c <= '9')) {
		// toInt() returns 0 on garbage, which is a safe place to land
		int pct = cmd.toInt();
		setBoth(pct, pct);
		reportSpeeds();
	}
	else {
		Serial.print("? unknown: ");
		Serial.println(cmd);
	}
}
