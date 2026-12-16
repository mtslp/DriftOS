// The empty editor includes the source chip and the input device in the strip; over a take the rotary moves past
// the rail into the waveform and zooms it about the visible centre, the overview jumps on touch and drags, and
// dragging the waveform pans it (as on PLAYBACK).
#include "snapshot/Screens.h"

#include "gui/screens/playback/SampleView.h"

TEST_CASE("snapshot.sampling_edit: SAMPLING/EDIT matches the reference frame", "[snapshot]")
{
    snapshot::ShellFixture fx;
    snapshot::checkScreen(fx, "sampling.edit", "sampling_edit");
}

TEST_CASE("snapshot.sampling_edit: the selector reaches the waveform and zooms about the visible centre; the "
          "overview and the waveform pan it",
          "[snapshot]")
{
    using enum hal::Control;
    using enum hal::ControlEvent::Kind;

    const gui::WaveOverview overview {.levels = {}, .frames = 44100};
    gui::screens::SampleViews samples;
    samples.tracks[0] = {&overview, overview.frames};
    snapshot::ShellFixture fx;
    fx.views["samples"] = &samples;
    auto& shell = *fx.shell;
    REQUIRE(shell.open("sampling.edit"));
    fx.settle(1);

    // The overview's window frame: the only 2-px stroke at the overview's height (inner span 352…1160).
    const auto window = [&]() -> gui::RectF {
        fx.settle(1);
        for (const auto& c : fx.dl.commands())
            if (c.op == gui::DrawCmd::Op::Stroke && c.rect.y == 530 && c.rect.h == 60)
                return c.rect;
        return {-1, 0, 0, 0};
    };
    const auto windowX = [&] { return window().x; };
    const auto turn = [&](std::int16_t detents) { shell.dispatch({Turn, Selector, detents}, ++fx.now); };
    const auto focusRail = [&] {
        shell.dispatch({Press, Shift}, ++fx.now);
        shell.dispatch({Press, SelectorPush}, ++fx.now);
        shell.dispatch({Release, Shift}, ++fx.now);
    };
    // Touch coordinates are logical 800 × 480 points (canvas × 1.6): the overview is y 330…370 there.
    const auto touch = [&](std::int16_t kind, int x, int y)
    {
        hal::ControlEvent e;
        e.kind = Touch;
        e.control = Screen;
        e.value = kind;
        e.x = static_cast<std::int16_t>(x);
        e.y = static_cast<std::int16_t>(y);
        shell.dispatch(e, ++fx.now);
    };

    // The whole sample at first; the rotary walks the rail (REC, SOFT LIMITER, EDIT, SAVE CHANGES) and the turn past
    // SAVE CHANGES puts it on the waveform.
    CHECK(window().w == Catch::Approx(808.0f).margin(1.0));
    focusRail();
    REQUIRE(shell.focus().focused == 0);
    for (int item = 1; item < 4; ++item)
    {
        turn(1);
        CHECK(shell.focus().focused == item);
    }
    CHECK(window().w == Catch::Approx(808.0f).margin(1.0)); // still on the rail: no zoom yet
    turn(1);
    CHECK(shell.focus().focused == -1);

    // ×4 zoomed: a quarter wide, centred on the overview (not at START / END).
    for (int i = 0; i < 4; ++i)
        turn(1);
    auto w = window();
    CHECK(w.w == Catch::Approx(808.0f / 4.0f).margin(1.0));
    CHECK(w.x + w.w / 2 == Catch::Approx(352.0f + 808.0f / 2.0f).margin(1.0));

    // A touch on the overview jumps the window to that point at once (no wait for the lift); a drag goes on from
    // there.
    touch(gui::touch::kDown, 600, 350);
    const float xTap = windowX();
    touch(gui::touch::kUp, 600, 350);
    CHECK(xTap == Catch::Approx(352.0f + (600.0f * 1.6f - 352.0f) - window().w / 2).margin(2.0));
    CHECK(xTap > 756.0f + 100.0f);
    touch(gui::touch::kDown, 300, 350);
    const float xDown = windowX();
    CHECK(xDown == Catch::Approx(352.0f + (300.0f * 1.6f - 352.0f) - window().w / 2).margin(2.0));
    float last = xDown;
    for (int x = 310; x <= 360; x += 10)
    {
        touch(gui::touch::kDrag, x, 350);
        const float now = windowX();
        CHECK(now > last); // every small step moves the window on, smoothly
        last = now;
    }
    touch(gui::touch::kUp, 360, 350);
    CHECK(windowX() == Catch::Approx(last));

    // Zooming further in and back out keeps the window's centre where it is.
    w = window();
    const float centreX = w.x + w.w / 2;
    turn(2);
    auto w2 = window();
    CHECK(w2.w == Catch::Approx(w.w / 2.0f).margin(1.0));
    CHECK(w2.x + w2.w / 2 == Catch::Approx(centreX).margin(1.5));
    turn(-2);
    auto w3 = window();
    CHECK(w3.w == Catch::Approx(w.w).margin(1.0));
    CHECK(w3.x + w3.w / 2 == Catch::Approx(centreX).margin(1.5));

    // Dragging the waveform away from the flags pans it 1:1 (the waveform follows the finger).
    const float beforeWave = windowX();
    touch(gui::touch::kDown, 400, 150);
    touch(gui::touch::kDrag, 350, 150);
    const float afterWave = windowX();
    touch(gui::touch::kUp, 350, 150);
    CHECK(afterWave > beforeWave);
    // The window stays inside the sample: dragging past the end clamps it, with no dead zone on the way back.
    touch(gui::touch::kDown, 700, 350);
    touch(gui::touch::kDrag, 900, 350);
    touch(gui::touch::kUp, 900, 350);
    const float endX = windowX();
    CHECK(endX + window().w == Catch::Approx(352 + 808).margin(2.0)); // the frame's right edge at the sample end
    touch(gui::touch::kDown, 700, 350);
    touch(gui::touch::kDrag, 690, 350);
    touch(gui::touch::kUp, 690, 350);
    CHECK(windowX() < endX); // the window moves back at once (no out-of-range dead zone)
}

TEST_CASE("snapshot.sampling_edit: an empty editor keeps the selector on the rail", "[snapshot]")
{
    using enum hal::Control;
    using enum hal::ControlEvent::Kind;

    snapshot::ShellFixture fx;
    auto& shell = *fx.shell;
    REQUIRE(shell.open("sampling.edit"));
    fx.settle(1);
    const auto turn = [&](std::int16_t detents) { shell.dispatch({Turn, Selector, detents}, ++fx.now); };
    shell.dispatch({Press, Shift}, ++fx.now);
    shell.dispatch({Press, SelectorPush}, ++fx.now);
    shell.dispatch({Release, Shift}, ++fx.now);
    REQUIRE(shell.focus().focused == 0);
    for (int item = 1; item < 4; ++item)
    {
        turn(1);
        CHECK(shell.focus().focused == item);
    }
    turn(1);
    CHECK(shell.focus().focused == 3); // no sample: nothing to zoom
}
