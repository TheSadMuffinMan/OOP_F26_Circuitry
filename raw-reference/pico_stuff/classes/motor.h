/*
Motor Class for one brushed DC motor on one H-bridge channel (L293D, L298N, TB6612, etc).

Class no longer reads PWM_FREQ / PWM_MAX out of the sketch. Instead it carries its own, so you can drop this header into any sketch.

WIRING (per channel, any H-bridge with an enable + two direction inputs)
---------------------------------------------------------------------------
  EN   --> a PWM-capable pin      speed
  A    --> any digital pin        direction A
  B    --> any digital pin        direction B
  Y/Y  --> the two motor terminals

TRUTH TABLE (per channel)
  A    B     result
  0    0     brake
  1    0     forward
  0    1     reverse
  1    1     brake

USAGE
  #include "motor.h"

  Motor m1("M1", 15, 14, 13); // deadband 20, 1000 Hz, 8-bit PWM.
  Motor m2("M2", 12, 11, 10, 25, 1000); // or spell it all out.

  void setup() { m1.begin(); m2.begin(); }
  void loop()  { m1.update(); m2.update(); } // only needed for rampStart().
*/

#pragma once

#include <Arduino.h>

// And they really have me in OOP rn lol.
class Motor {
	public:
		// deadband/pwmFreq/pwmMax default to what two_motors.ino used, so an old 5-argument call still works.
		Motor(const char *name, int enPin, int aPin, int bPin, int deadband = 20, int pwmFreq = 1000, int pwmMax = 255):
		    _name(name), _en(enPin), _inputA(aPin), _inputB(bPin),
		    _deadband(deadband), _pwmFreq(pwmFreq), _pwmMax(pwmMax), _speed(0),
		    _ramping(false), _rampFrom(0), _rampTo(0), _rampMs(0), _rampStartMs(0),
		    _inverted(false) {}

		// "Constructor".
		void begin() {
			pinMode(_inputA, OUTPUT);
			pinMode(_inputB, OUTPUT);
			digitalWrite(_inputA, LOW);
			digitalWrite(_inputB, LOW);

			// NOTE: on the Pico core analogWriteFreq() is board-wide, not per-pin.
			// The last Motor to begin() wins for every PWM pin on the chip. Fine while every motor wants the same carrier; remember it if one doesn't.
			analogWriteFreq(_pwmFreq);
			analogWrite(_en, 0); // Start stopped, always.
		}

		const char *name() {return _name;}

		// Cancels a rampStart() in progress; a direct order wins.
		int speed(int pct) {
			_ramping = false;
			return _apply(pct);
		}

		int speed() {return _speed;}

		int forward(int pct = 100) {return speed(abs(pct));}
		int reverse(int pct = 100) {return speed(-abs(pct));}

		// Both inputs low, enable full. Shorts the windings, stops it hard.
		void brake() {
			_ramping = false;
			_speed = 0;
			digitalWrite(_inputA, LOW);
			digitalWrite(_inputB, LOW);
			analogWrite(_en, _pwmMax);
		}

		// Enable off. Outputs go high-Z, motor freewheels.
		void coast() {
			_ramping = false;
			_speed = 0;
			analogWrite(_en, 0);
		}

		// Breaking stiction.
		int kick(int pct, int ms = 60) {
			speed(pct >= 0 ? 100 : -100);
			delay(ms);
			return speed(pct);
		}

		// Blocking, just like original code.
		int ramp(int target, int ms = 800, int steps = 50) {
			_ramping = false;
			int start = _speed;
			int gap   = ms / steps;
			if (gap < 1) gap = 1;

			for (int i = 1; i <= steps; i++) {
				_apply(start + (target - start) * i / steps);
				delay(gap);
			}
			return _apply(target);
		}

		// Non-blocking twin of ramp(). Returns immediately; call update() from loop() to actually move. Lets the E-stop and serial stay alive.
		void rampStart(int target, int ms = 800) {
			_rampFrom    = _speed;
			_rampTo      = _clamp(target);
			_rampMs      = (ms < 1) ? 1 : ms;
			_rampStartMs = millis();
			_ramping     = (_rampFrom != _rampTo);
		}

		// Advances a rampStart() by however much wall time has passed. Cheap no-op when nothing is ramping, so it is safe to call every loop.
		void update() {
			if (!_ramping) return;

			unsigned long elapsed = millis() - _rampStartMs;
			if (elapsed >= (unsigned long)_rampMs) {
				_ramping = false;
				_apply(_rampTo);
				return;
			}

			// (100 span) * (ms) overflows a 16-bit int on AVR.
			_apply(_rampFrom + (int)((long)(_rampTo - _rampFrom) * (long)elapsed / _rampMs));
		}

		bool ramping() {return _ramping;}

		// Abandon a rampStart() where it stands. Speed holds, motor keeps running.
		void rampCancel() {_ramping = false;}

		// Deadband, settable at runtime so `f` can report a number you type back in.
		void deadband(int pct) {_deadband = constrain(pct, 0, 99);}
		int  deadband() {return _deadband;}

		// Future/Forward thinking; used for a motor wired backwards. Flips forward/reverse in software so you don't have to unsolder anything (I'm real bad at unsoldering lol). Re-applies immediately.
		void invert(bool on) {
			if (on == _inverted) return;
			_inverted = on;
			_apply(_speed);
		}
		bool invert() {return _inverted;}

	// Private members --------------------------------------------------------------------
	private:
		int _clamp(int pct) {
			if (pct >  100) pct =  100;
			if (pct < -100) pct = -100;
			return pct;
		}

		// **The real speed()**; does not touch _ramping, so ramp()/update() can drive it without cancelling themselves on every step.
		int _apply(int pct) {
			pct = _clamp(pct);
			_speed = pct;

			int drive = _inverted ? -pct : pct;

			// Application of truth table.
			if (drive > 0) {
				digitalWrite(_inputA, HIGH);
				digitalWrite(_inputB, LOW);
			} else if (drive < 0) {
				digitalWrite(_inputA, LOW);
				digitalWrite(_inputB, HIGH);
			} else {
				digitalWrite(_inputA, LOW);
				digitalWrite(_inputB, LOW);
			}

			// Sign was already "spent" on the direction pins, so only magnitude here.
			int mag = abs(pct);
			int duty = 0;
			if (mag > 0) {
				// The division belongs to the second term ONLY. Wrapping the whole sum in it
				// scales _deadband down as well, so 100% came out at 100 - 0.99 * deadband
				// instead of 100 and the motor never reached full throttle. Fixed 2026-09-05,
				// found while porting the same mapping into drv8833.h.
				duty = _deadband + (int)((long)(100 - _deadband) * mag / 100);
			}
			analogWrite(_en, (int)((long)duty * _pwmMax / 100));
			return pct;
		}

		const char *_name;
		int _en, _inputA, _inputB;
		int _deadband;
		int _pwmFreq, _pwmMax;
		int _speed;

		// Non-blocking ramp state.
		bool _ramping;
		int  _rampFrom, _rampTo, _rampMs;
		unsigned long _rampStartMs;

		bool _inverted;
};
