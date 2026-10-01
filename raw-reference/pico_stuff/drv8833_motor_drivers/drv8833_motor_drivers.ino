/*
One brushed DC motor on a DRV8833 breakout  --  Pico W / Arduino

First light for the DRV8833!! Driven from the Serial Monitor: 115200 baud, line ending = Newline. Class lives in drv8833.h.

WIRING of DRV8833 breakout module
---------------------------------------------------------------------------

  MODULE PIN     GP        WAS (L293D)          NOTE
  AIN1           GP14      pin 10 (3A)          gets PWM when going forward
  AIN2           GP13      pin 15 (4A)          gets PWM when going reverse
  STBY           GP15      pin 9  (EN3,4)       nSLEEP. HIGH or nothing moves.
  AO1            --        pin 11 (3Y)          motor terminal 1
  AO2            --        pin 14 (4Y)          motor terminal 2
  VM             --        pin 8  (Vcc2)        bench PSU positive
  GND            --        pins 4,5,12,13       common with Pico GND and PSU neg
  (no logic pin) --        pin 16 (Vcc1)        DRV8833 regulates its own logic

This board's left column reads, top to bottom:
  NC, AIN2, AIN1, STBY, BIN1, BIN2, NC, GND
**AIN2 IS ABOVE AIN1**

Right column, top to bottom:
  VM, NC, GND, AO1, AO2, BO2, BO1, GND

***DO NOT EXCEED 10.8V***

TRUTH TABLE (per channel)
  IN1  IN2   result
  0    0     coast
  1    0     forward
  0    1     reverse
  1    1     brake
*/

#include "drv8833.h"

// ---------------------------------------------------------------------------
// CHECK PINS BEFORE FIRING!!!
// ---------------------------------------------------------------------------
const int M_IN1 = 14;
const int M_IN2 = 13;
const int M_STBY = 15;

const int PIN_ESTOP = 16; // Wired to GND, internal pull-up.

const unsigned long FAILSAFE_MS = 2000;

DRV8833 m("A", M_IN1, M_IN2, M_STBY);

unsigned long lastCommandMs = 0;
bool estopped = false;

// E-stop button state.
const unsigned long DEBOUNCE_MS = 50;
int lastBtnReading = HIGH;
int btnState = HIGH;
unsigned long lastBtnChangeMs = 0;


// Latch the E-stop. Coasts the inputs first, then cuts STBY, so the chip's whole output stage is off
void estopEngage() {
	m.coast();
	m.enable(false);
	estopped = true;
	Serial.println("*** E-STOP! Outputs disabled at STBY. Motor freewheeling. Press again to clear. ***");
}

void estopClear() {
	m.enable(true);
	m.coast();
	estopped = false;
	Serial.println("e-stop cleared");
}

// Reads the button, debounced, and toggles the latch. Pulled out of loop() so the blocking demos can call it too
void serviceEstop() {
	int reading = digitalRead(PIN_ESTOP);

	if (reading != lastBtnReading) { // Still moving, restart the timer.
		lastBtnChangeMs = millis();
		lastBtnReading  = reading;
	}

	if (millis() - lastBtnChangeMs > DEBOUNCE_MS && reading != btnState) {
		btnState = reading; // Settled, is a real change, proceed.

		if (btnState == LOW) { // Button pressed...
			if (estopped) estopClear();
			else          estopEngage();
		}
	}
}

// Returns false if the E-stop fired, so the caller can bail out
bool waitMs(unsigned long ms) {
	unsigned long start = millis();
	while (millis() - start < ms) {
		serviceEstop();
		if (estopped) return false;
	}
	return true;
}


// Class ramp() is blocking and does not watch the button, so the demos use this instead. Same math, waitMs() in place of delay()
bool rampWatched(int target, int ms = 800, int steps = 50) {
	int start = m.speed();
	int gap   = ms / steps;
	if (gap < 1) gap = 1;

	for (int i = 1; i <= steps; i++) {
		m.speed(start + (target - start) * i / steps);
		if (!waitMs(gap)) return false;
	}
	m.speed(target);
	return true;
}

// Deadpan finder
void findMinSpeed(int step = 2, int dwellMs = 700) {
	Serial.println("Creeping up. Watch the shaft, note when it breaks loose.");

	for (int pct = 0; pct <= 100; pct += step) {
		m.speed(pct);
		Serial.print("  ");
		Serial.print(pct);
		Serial.println("%");
		if (!waitMs(dwellMs)) return;
	}

	m.coast();
	Serial.println("Stopped (coasting).");
}

// Ramp up, back down, flip direction, repeat
void sweep(int cycles = 2) {
	for (int n = 1; n <= cycles; n++) {
		Serial.print("cycle "); Serial.print(n); Serial.println(" - forward");
		if (!rampWatched(100, 1500)) return;
		if (!rampWatched(0, 1500)) return;

		Serial.print("cycle "); Serial.print(n); Serial.println(" - reverse");
		if (!rampWatched(-100, 1500)) return;
		if (!rampWatched(0, 1500)) return;
	}
	m.coast();
}


void printHelp() {
	Serial.println();
	Serial.println("Commands (Serial Monitor, line ending = Newline):");
	Serial.println("  <number>   set speed, -100..100   e.g.  40   -65   0");
	Serial.println("  b          brake (hard stop, both inputs high)");
	Serial.println("  c          coast (freewheel)");
	Serial.println("  k <n>      kick-start then hold at n");
	Serial.println("  f          find min speed / deadband");
	Serial.println("  s          sweep demo");
	Serial.println("  x          E-STOP latch / clear (drops STBY)");
	Serial.println("  ?          this help");
	Serial.println();
}

void handleCommand(String cmd);

void setup() {
	Serial.begin(115200);

	m.begin();
	pinMode(PIN_ESTOP, INPUT_PULLUP);
	pinMode(LED_BUILTIN, OUTPUT);

	// Seed the button state from the pin as it actually sits right now
	lastBtnReading = btnState = digitalRead(PIN_ESTOP);
	lastBtnChangeMs = millis();

	// Give USB serial up to 3s to enumerate, then print the banner anyway
	while (!Serial && millis() < 3000) {}

	Serial.println();
	Serial.println("DRV8833 single motor test -- channel A");
	Serial.print("AIN1=GP");  Serial.print(M_IN1);
	Serial.print("  AIN2=GP"); Serial.print(M_IN2);
	Serial.print("  STBY=GP"); Serial.println(M_STBY);
	Serial.print("E-stop button on GP"); Serial.print(PIN_ESTOP);
	Serial.println(btnState == LOW ? "  *** READING LOW -- STUCK OR MISWIRED ***" : "  (idle, reads HIGH)");
	Serial.println("PWM at 20000 Hz");
	Serial.print("Failsafe "); Serial.print(FAILSAFE_MS); Serial.println(" ms");
	Serial.println("VM must be 2.7V to 10.8V. Start at 5V, PSU limit 500mA.");
	printHelp();

	lastCommandMs = millis();
}

void loop() {
	// Blink, proof of life. Solid when latched
	digitalWrite(LED_BUILTIN, estopped ? HIGH : (millis() / 500) % 2);

	serviceEstop();

	// Dead-man timer. Quiet link + moving motor = stop
	if (!estopped && m.speed() != 0 && millis() - lastCommandMs > FAILSAFE_MS) {
		m.coast();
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
				handleCommand(line);
			}

			line = "";
		} else {
			line += ch;
		}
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
		m.brake();
		Serial.println("brake");
	}
	else if (c == 'c') {
		m.coast();
		Serial.println("coast");
	}
	else if (c == 'f') {
		findMinSpeed();
	}
	else if (c == 's') {
		sweep();
	}
	else if (c == '?') {
		printHelp();
	}
	else if (c == 'k') {
		// "k 20" -> kick then hold at 20
		int pct = m.kick(cmd.substring(1).toInt());
		Serial.print("kick -> ");
		Serial.print(pct);
		Serial.println("%");
	}
	else if (c == '-' || (c >= '0' && c <= '9')) {
		// toInt() returns 0 on garbage, which is a safe place to land
		int pct = m.speed(cmd.toInt());
		Serial.print("speed ");
		Serial.print(pct);
		Serial.println("%");
	}
	else {
		Serial.print("? unknown: ");
		Serial.println(cmd);
	}
}
