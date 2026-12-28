// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
#include "../../include/kbm.h"
#include <cstdio>
#include <cstdlib>
using namespace kbm;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)

static Config defaults()
{
    Config c;
    size_t count;
    const DefaultBinding *b = defaultBindings(count);
    for (size_t n = 0; n < count; ++n)
        for (int input : b[n].input)
            if (input) c.bindings[input] |= b[n].button;
    return c;
}

int main()
{
    size_t count, inputs = 0;
    const DefaultBinding *b = defaultBindings(count);
    CHECK(count == 22);
    for (size_t n = 0; n < count; ++n) inputs += (b[n].input[0] != 0) + (b[n].input[1] != 0);
    CHECK(defaults().bindings.size() == inputs); // no input bound twice

    CHECK(keyInput(0xe048) == 0x148 && keyInput(0x148) == 0x148 && keyInput(0x48) == 0x48);

    Engine e;
    e.start(defaults());
    // Opposite keys cancel, and releasing one leaves the other held.
    CHECK(e.input(0x1e, true) && e.output().left_x == -0x7fff);
    e.input(0x20, true);
    CHECK(e.output().left_x == 0);
    e.input(0x20, false);
    CHECK(e.output().left_x == -0x7fff);
    e.input(0x11, true); // diagonal stays on the unit circle
    CHECK(std::abs(e.output().left_x + 23170) <= 1 && std::abs(e.output().left_y + 23170) <= 1);
    CHECK(!e.input(0x44, true));

    e.input(MouseLeft, true);
    e.input(MouseRight, true);
    CHECK(e.output().r2 == 0xff && e.output().l2 == 0xff && e.output().buttons == 0);
    e.tune(Config()); // keeps the bindings and what is held
    CHECK(e.output().r2 == 0xff);
    e.input(MouseLeft, false);
    CHECK(e.output().r2 == 0 && e.output().l2 == 0xff);
    // Two keys on one button: it stays pressed until both are released.
    e.input(0x148, true); e.input(0x02, true); e.input(0x148, false);
    CHECK(e.output().buttons == DpadUp);
    e.start(defaults());
    CHECK(e.output().buttons == 0 && e.output().left_x == 0 && e.output().l2 == 0);

    // Mouse: starts above the game's dead zone, right and down are positive, and it stops.
    e.motion(1, 0);
    e.tick(4);
    CHECK(e.output().right_x > int(0.15 * 0x7fff) && e.output().right_x < int(0.2 * 0x7fff) && e.output().right_y == 0);
    int ticks = 0;
    for (; e.output().right_x && ticks < 100; ++ticks) e.tick(4);
    CHECK(ticks < 10);
    e.motion(0, 40);
    e.tick(4);
    CHECK(e.output().right_x == 0 && e.output().right_y > 0);

    // A steady 2 counts per ms is half of a full stick, whatever the tick length.
    for (double dt : {4.0, 8.0}) {
        Config linear = defaults();
        linear.deadzone = 0;
        e.start(linear);
        for (int n = 0; n < 50; ++n) { e.motion(int(2 * dt), 0); e.tick(dt); }
        CHECK(std::abs(e.output().right_x - 0x7fff / 2) < 100);
    }
    // Never above a full stick; a flick is carried over but for a bounded time.
    e.start(defaults());
    e.motion(100000, -100000);
    e.tick(4);
    CHECK(std::hypot(e.output().right_x, e.output().right_y) < 0x7fff + 2.0);
    CHECK(e.output().right_x == -e.output().right_y);
    for (ticks = 0; e.output().right_x && ticks < 1000; ++ticks) e.tick(4);
    CHECK(ticks * 4 > 50 && ticks * 4 < 140);

    // Wheel: unbound by default, otherwise one short press per notch.
    e.wheel(120); e.tick(4);
    CHECK(e.output().buttons == 0);
    Config c = defaults();
    c.bindings[WheelUp] = DpadRight;
    e.start(c);
    e.wheel(60); e.tick(4);
    CHECK(e.output().buttons == 0);
    e.wheel(60); e.wheel(120);
    int presses = 0; bool down = false;
    for (int n = 0; n < 200; ++n) {
        e.tick(4);
        const bool now = e.output().buttons == DpadRight;
        presses += now && !down;
        down = now;
    }
    CHECK(presses == 2 && !down);
    std::puts("kbm ok");
    return 0;
}
