// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
// Mouse and keyboard to controller conversion. No Qt or chiaki dependency, so it can be unit tested alone.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <map>
#include <set>

namespace kbm
{

// Same bit values as ChiakiControllerButton, ChiakiControllerAnalogButton and ControllerButtonExt.
enum Button : uint32_t
{
	Cross = 1u << 0, Circle = 1u << 1, Square = 1u << 2, Triangle = 1u << 3,
	DpadLeft = 1u << 4, DpadRight = 1u << 5, DpadUp = 1u << 6, DpadDown = 1u << 7,
	L1 = 1u << 8, R1 = 1u << 9, L3 = 1u << 10, R3 = 1u << 11,
	Options = 1u << 12, Share = 1u << 13, Touchpad = 1u << 14, Ps = 1u << 15,
	L2 = 1u << 16, R2 = 1u << 17,
	LeftStickRight = 1u << 18, LeftStickLeft = 1u << 19, LeftStickUp = 1u << 20, LeftStickDown = 1u << 21
};
const uint32_t DigitalButtons = 0xffff;

// An input is a keyboard scan code (0x100 set for extended keys), so a binding follows the
// physical key whatever the layout or modifiers, or one of these mouse inputs.
enum MouseInput : int
{
	MouseLeft = 0x1001, MouseRight, MouseMiddle, MouseBack, MouseForward, WheelUp, WheelDown
};

// Qt reports extended keys as 0xe0xx or 0x1xx depending on its version.
inline int keyInput(uint32_t native_scan_code)
{
	return int((native_scan_code & 0xff) | (native_scan_code & 0xff00 ? 0x100 : 0));
}

struct DefaultBinding
{
	uint32_t button;
	int input[2];
};

// Follows the default on-foot layout of recent third person shooters: L2 aim, R2 shoot, R1 cover, L3 run.
// Movement is the physical WASD block, which is ZQSD on AZERTY.
inline const DefaultBinding *defaultBindings(size_t &count)
{
	static const DefaultBinding bindings[] = {
		{ LeftStickUp, { 0x11, 0 } }, { LeftStickDown, { 0x1f, 0 } },
		{ LeftStickLeft, { 0x1e, 0 } }, { LeftStickRight, { 0x20, 0 } },
		{ L2, { MouseRight, 0 } }, { R2, { MouseLeft, 0 } },
		{ L1, { 0x0f, 0 } }, { R1, { 0x10, 0 } }, // Tab, Q (A on AZERTY)
		{ L3, { 0x2a, 0 } }, { R3, { MouseMiddle, 0 } }, // left Shift
		{ Cross, { 0x39, 0 } }, { Circle, { 0x1d, 0 } }, // Space, left Ctrl
		{ Square, { 0x13, 0 } }, { Triangle, { 0x21, 0 } }, // R, F
		{ DpadUp, { 0x148, 0x02 } }, { DpadDown, { 0x150, 0x03 } }, // arrows, digit row
		{ DpadLeft, { 0x14b, 0x04 } }, { DpadRight, { 0x14d, 0x05 } },
		{ Touchpad, { 0x2f, 0 } }, { Options, { 0x01, 0 } }, // V, Escape
		{ Share, { 0, 0 } }, { Ps, { 0x3b, 0 } }, // F1
	};
	count = sizeof(bindings) / sizeof(bindings[0]);
	return bindings;
}

struct Config
{
	double sensitivity_x = 1.0, sensitivity_y = 1.0;
	double deadzone = 0.15; // smallest stick deflection sent while the mouse moves
	double curve = 1.0; // exponent: below 1 boosts slow movement, above 1 softens it
	std::map<int, uint32_t> bindings;
};

struct Output
{
	uint32_t buttons = 0; // digital buttons only
	uint8_t l2 = 0, r2 = 0;
	int16_t left_x = 0, left_y = 0, right_x = 0, right_y = 0;
};

class Engine
{
	public:
		void start(const Config &c) { *this = Engine(); config = c; }

		// Changes the aiming settings without releasing what is held.
		void tune(const Config &c)
		{
			config.sensitivity_x = c.sensitivity_x;
			config.sensitivity_y = c.sensitivity_y;
			config.deadzone = c.deadzone;
			config.curve = c.curve;
		}

		// Returns whether the input is bound to a button.
		bool input(int code, bool pressed)
		{
			if(!config.bindings.count(code))
				return false;
			if(pressed)
				held.insert(code);
			else
				held.erase(code);
			return true;
		}

		// delta in eighths of a degree, 120 per notch. A notch has no release, so it is sent as a short press.
		void wheel(int delta)
		{
			if((delta > 0) != (wheel_delta > 0))
				wheel_delta = 0;
			wheel_delta += delta;
			for(; wheel_delta >= 120; wheel_delta -= 120)
				queueWheel(WheelUp);
			for(; wheel_delta <= -120; wheel_delta += 120)
				queueWheel(WheelDown);
		}

		void motion(int dx, int dy)
		{
			pending_x += dx * config.sensitivity_x;
			pending_y += dy * config.sensitivity_y;
		}

		// Advances by dt milliseconds.
		void tick(double dt)
		{
			dt = std::min(20.0, std::max(1.0, dt));
			tickWheel(dt);

			// Spend part of the pending movement each tick. This smooths the gaps between mouse
			// reports, and movement faster than a full stick is carried over instead of lost.
			const double part = 1.0 - std::exp(-dt / SmoothingMs);
			double take_x = pending_x * part, take_y = pending_y * part;
			const double length = std::hypot(take_x, take_y);
			if(length < MinCounts * part)
			{
				pending_x = pending_y = aim_x = aim_y = 0;
				return;
			}
			double magnitude = length / dt / FullStickCountsPerMs;
			if(magnitude > 1)
			{
				take_x /= magnitude;
				take_y /= magnitude;
				magnitude = 1;
			}
			pending_x -= take_x;
			pending_y -= take_y;
			const double left = std::hypot(pending_x, pending_y), limit = FullStickCountsPerMs * CarryMs;
			if(left > limit)
			{
				pending_x *= limit / left;
				pending_y *= limit / left;
			}
			const double out = config.deadzone + (1 - config.deadzone) * std::pow(magnitude, config.curve);
			const double taken = std::hypot(take_x, take_y);
			aim_x = take_x / taken * out;
			aim_y = take_y / taken * out;
		}

		Output output() const
		{
			uint32_t mask = 0;
			for(int code : held)
				mask |= config.bindings.at(code);
			if(wheel_press_ms > 0)
				mask |= config.bindings.at(wheel_code);

			Output o;
			o.buttons = mask & DigitalButtons;
			o.l2 = mask & L2 ? 0xff : 0;
			o.r2 = mask & R2 ? 0xff : 0;
			double x = bool(mask & LeftStickRight) - bool(mask & LeftStickLeft);
			double y = bool(mask & LeftStickDown) - bool(mask & LeftStickUp);
			if(x != 0 && y != 0)
			{
				x *= std::sqrt(0.5);
				y *= std::sqrt(0.5);
			}
			o.left_x = stick(x);
			o.left_y = stick(y);
			o.right_x = stick(aim_x);
			o.right_y = stick(aim_y);
			return o;
		}

	private:
		static constexpr double SmoothingMs = 8, FullStickCountsPerMs = 4, CarryMs = 60, MinCounts = 0.25;
		static constexpr double WheelPressMs = 60, WheelGapMs = 40;

		Config config;
		std::set<int> held;
		double pending_x = 0, pending_y = 0, aim_x = 0, aim_y = 0;
		int wheel_delta = 0, wheel_code = 0;
		double wheel_press_ms = 0, wheel_gap_ms = 0;
		std::deque<int> wheel_queue;

		static int16_t stick(double v) { return int16_t(std::lround(std::min(1.0, std::max(-1.0, v)) * 0x7fff)); }

		void queueWheel(int code)
		{
			if(config.bindings.count(code) && wheel_queue.size() < 4)
				wheel_queue.push_back(code);
		}

		void tickWheel(double dt)
		{
			if(wheel_press_ms > 0)
			{
				wheel_press_ms -= dt;
				if(wheel_press_ms <= 0)
					wheel_gap_ms = WheelGapMs;
			}
			else if(wheel_gap_ms > 0)
				wheel_gap_ms -= dt;
			else if(!wheel_queue.empty())
			{
				wheel_code = wheel_queue.front();
				wheel_queue.pop_front();
				wheel_press_ms = WheelPressMs;
			}
		}
};

}
