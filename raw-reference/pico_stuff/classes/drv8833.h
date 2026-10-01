/*
DRV8833 Class for one brushed DC motor on one channel of a DRV8833.

WIRING (per channel)
---------------------------------------------------------------------------
  IN1   --> any GPIO      \  both must be PWM capable (on Pico every GP is)
  IN2   --> any GPIO      /
  STBY  --> any GPIO      chip nSLEEP. MUST BE HIGH OR NOTHING MOVES.
  OUT1  --> motor terminal 1
  OUT2  --> motor terminal 2
  VM    --> 2.7V to 10.8V motor supply.
  GND   --> shared with MCU GND and PSU negative

  There is no logic supply pin. The DRV8833 regulates its own logic off VM, so the second Vcc wire the L293D needed does not exist here.

TRUTH TABLE (per channel, straight from the datasheet)
  IN1  IN2   result
  0    0     coast   (outputs high-Z)
  1    0     forward
  0    1     reverse
  1    1     brake   (both outputs pulled low, windings shorted)

DEADBAND
  A motor does nothing at all until it gets enough voltage to break stiction, so on a geared
  chassis the bottom of the command range is wasted. Hand the measured break-loose percentage to
  deadband() and speed() maps 1..100 onto that percentage..100 instead, which makes 1% the
  slowest the motor will actually turn.

  Defaults to 0, which is a straight passthrough, so a sketch that never calls deadband() gets
  exactly the old behavior.

USAGE
  #include "drv8833.h"

  DRV8833 m("A", 14, 13, 15);   // IN1, IN2, STBY

  void setup() { m.begin(); m.deadband(70); }
  void loop()  { ... m.speed(40); ... }
*/

#pragma once

#include <Arduino.h>

class DRV8833 {
	public:
		// PWM defaults to 20 kHz.
		DRV8833(const char *name, int in1Pin, int in2Pin, int stbyPin, int pwmFreq = 20000, int pwmMax = 255):
		    _name(name), _in1(in1Pin), _in2(in2Pin), _stby(stbyPin), _pwmFreq(pwmFreq), _pwmMax(pwmMax), _speed(0), _enabled(false), _deadband(0) {}

		// "Constructor".
		void begin() {
			pinMode(_stby, OUTPUT);
			digitalWrite(_stby, LOW); // Asleep until told otherwise.
			_enabled = false;

			analogWriteFreq(_pwmFreq);
			analogWriteRange(_pwmMax);

			analogWrite(_in1, 0);
			analogWrite(_in2, 0); // Start stopped, always.

			enable(true);
		}

		const char *name() {return _name;}

		// STBY / nSLEEP. Low disables the whole output stage and the motor freewheels.
		void enable(bool on) {
			_enabled = on;
			digitalWrite(_stby, on ? HIGH : LOW);
			if (!on) {
				_speed = 0;
				analogWrite(_in1, 0);
				analogWrite(_in2, 0);
			}
		}
		bool enabled() {return _enabled;}

		// Measured break-loose percentage, 0 to 99. 0 disables the mapping.
		void deadband(int pct) {
			if (pct < 0)  pct = 0;
			if (pct > 99) pct = 99;
			_deadband = pct;
		}
		int deadband() {return _deadband;}

		int speed(int pct) {
			if (pct >  100) pct =  100;
			if (pct < -100) pct = -100;
			_speed = pct;

			// Zero stays zero, so a stop is still a real stop rather than a crawl.
			int mag = abs(pct);
			int duty = 0;

			if (mag > 0) {
				// Command 1..100 lands on duty _deadband..100. Watch the grouping: the division
				// belongs to the second term only. Adding _deadband before dividing scales it
				// down as well and the motor never reaches full throttle.
				int scaled = _deadband + (int)((long)(100 - _deadband) * mag / 100);
				duty = (int)((long)scaled * _pwmMax / 100);
			}

			// Application of truth table. The sign picks WHICH pin gets the PWM; the magnitude is the duty.
			if (pct > 0) {
				analogWrite(_in1, duty);
				analogWrite(_in2, 0);
			} else if (pct < 0) {
				analogWrite(_in1, 0);
				analogWrite(_in2, duty);
			} else {
				analogWrite(_in1, 0);
				analogWrite(_in2, 0); // 0,0 is coast on this chip.
			}
			return pct;
		}

		int speed() {return _speed;}

		int forward(int pct = 100) {return speed(abs(pct));}
		int reverse(int pct = 100) {return speed(-abs(pct));}

		void brake() {
			_speed = 0;
			analogWrite(_in1, _pwmMax);
			analogWrite(_in2, _pwmMax);
		}

		// Both inputs LOW. Outputs high-Z, motor freewheels.
		void coast() {
			_speed = 0;
			analogWrite(_in1, 0);
			analogWrite(_in2, 0);
		}

		// Breaking stiction.
		int kick(int pct, int ms = 60) {
			speed(pct >= 0 ? 100 : -100);
			delay(ms);
			return speed(pct);
		}

		// Walks to target instead of jumping, which keeps the inrush spike off the PSU.
		int ramp(int target, int ms = 800, int steps = 50) {
			int start = _speed;
			int gap   = ms / steps;
			if (gap < 1) gap = 1;

			for (int i = 1; i <= steps; i++) {
				speed(start + (target - start) * i / steps);
				delay(gap);
			}
			return speed(target);
		}

	// Private members --------------------------------------------------------------------
	private:
		const char *_name;
		int _in1, _in2, _stby;
		int _pwmFreq, _pwmMax;
		int _speed;
		bool _enabled;
		int _deadband;
};
