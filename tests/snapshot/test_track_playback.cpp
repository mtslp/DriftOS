// PLAYBACK against v1's frame (tests/snapshot/v1/track_playback.dl): track 1 (Kick_01) with no sample overview — the
// empty editor, overview and zoom gauge, the rail and the PLAYBACK strip with v1's defaults.
#include "snapshot/Screens.h"

#include "gui/screens/playback/SampleView.h"

#include <algorithm>

TEST_CASE("snapshot.track_playback: PLAYBACK is v1's frame pixel for pixel", "[snapshot]")
{
    snapshot::ShellFixture fx;
    snapshot::v1PlaybackDefaults(fx);
    snapshot::checkScreen(fx, "track.playback", "track_playback");
}

TEST_CASE("snapshot.track_playback: the selector takes waveform focus only on loaded pads", "[snapshot]")
{
    using enum hal::Control;
    using enum hal::ControlEvent::Kind;

    const gui::WaveOverview overview {.levels = {}, .frames = 44100};
    gui::screens::SampleViews samples;
    samples.tracks[0] = {&overview, overview.frames};
    snapshot::ShellFixture fx;
    fx.views["samples"] = &samples;
    auto& shell = *fx.shell;
    const auto turn = [&](std::int16_t detents) { shell.dispatch({Turn, Selector, detents}, ++fx.now); };
    const auto focusRail = [&] {
        shell.dispatch({Press, Shift}, ++fx.now);
        shell.dispatch({Press, SelectorPush}, ++fx.now);
        shell.dispatch({Release, Shift}, ++fx.now);
    };

    REQUIRE(shell.open("track.menu"));
    fx.settle(1);
    REQUIRE(shell.open("track.playback"));
    fx.settle(1);

    SECTION("An empty pad keeps the selector on the rail")
    {
        shell.dispatch({Press, Pad4, 100}, ++fx.now);
        REQUIRE(shell.state().selectedTrack == 4);
        SECTION("Turning from the empty waveform focuses Set Slice")
        {
            turn(1);
            CHECK(shell.focus().focused == 0);
        }
        SECTION("Turning past Grid Snap keeps its focus")
        {
            focusRail();
            REQUIRE(shell.focus().focused == 0);
            for (int item = 1; item < 4; ++item)
            {
                turn(1);
                CHECK(shell.focus().focused == item);
            }
            turn(1);
            CHECK(shell.focus().focused == 3);
            turn(4);
            CHECK(shell.focus().focused == 3);
            turn(-1);
            CHECK(shell.focus().focused == 2);
        }
    }

    SECTION("A loaded pad still gives the selector to the waveform")
    {
        turn(2);
        CHECK(shell.focus().focused == -1);
        focusRail();
        REQUIRE(shell.focus().focused == 0);
        turn(3);
        REQUIRE(shell.focus().focused == 3);
        turn(1);
        CHECK(shell.focus().focused == -1);
    }
}

TEST_CASE("snapshot.track_playback: zooming keeps the centre of the visible window", "[snapshot]")
{
    using enum hal::Control;
    using enum hal::ControlEvent::Kind;

    const gui::WaveOverview overview {.levels = {}, .frames = 44100};
    gui::screens::SampleViews samples;
    samples.tracks[0] = {&overview, overview.frames};
    snapshot::ShellFixture fx;
    fx.views["samples"] = &samples;
    auto& shell = *fx.shell;
    REQUIRE(shell.open("track.menu"));
    fx.settle(1);
    REQUIRE(shell.open("track.playback"));
    fx.settle(1);

    // The overview's window frame: the only 2-px stroke at the overview's height (inner span 248…1160).
    const auto window = [&]() -> gui::RectF {
        fx.settle(1);
        for (const auto& c : fx.dl.commands())
            if (c.op == gui::DrawCmd::Op::Stroke && c.rect.y == 530 && c.rect.h == 60)
                return c.rect;
        return {-1, 0, 0, 0};
    };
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

    // Zooming in from the whole sample stays in the middle (not at START, the active cursor): ×4 → a quarter wide,
    // centred on the overview.
    for (int i = 0; i < 4; ++i)
        shell.dispatch({Turn, Selector, 1}, ++fx.now);
    auto w = window();
    CHECK(w.w == Catch::Approx(912.0f / 4.0f).margin(1.0));
    CHECK(w.x + w.w / 2 == Catch::Approx(248.0f + 912.0f / 2.0f).margin(1.0));

    // Move the window to a point off the centre (a touch on the overview jumps there), then zoom further in and
    // back out: the window's centre stays at that point.
    touch(gui::touch::kDown, 600, 350);
    touch(gui::touch::kUp, 600, 350);
    w = window();
    const float centreX = w.x + w.w / 2;
    CHECK(centreX > 248.0f + 912.0f * 0.7f);
    for (int i = 0; i < 2; ++i)
        shell.dispatch({Turn, Selector, 1}, ++fx.now);
    auto w2 = window();
    CHECK(w2.w == Catch::Approx(w.w / 2.0f).margin(1.0));
    CHECK(w2.x + w2.w / 2 == Catch::Approx(centreX).margin(1.5));
    for (int i = 0; i < 2; ++i)
        shell.dispatch({Turn, Selector, -1}, ++fx.now);
    auto w3 = window();
    CHECK(w3.w == Catch::Approx(w.w).margin(1.0));
    CHECK(w3.x + w3.w / 2 == Catch::Approx(centreX).margin(1.5));
}

TEST_CASE("snapshot.track_playback: the overview and the waveform pan the zoomed window smoothly", "[snapshot]")
{
    using enum hal::Control;
    using enum hal::ControlEvent::Kind;

    const gui::WaveOverview overview {.levels = {}, .frames = 44100};
    gui::screens::SampleViews samples;
    samples.tracks[0] = {&overview, overview.frames};
    snapshot::ShellFixture fx;
    fx.views["samples"] = &samples;
    auto& shell = *fx.shell;
    REQUIRE(shell.open("track.menu"));
    fx.settle(1);
    REQUIRE(shell.open("track.playback"));
    fx.settle(1);
    for (int i = 0; i < 4; ++i) // zoom ×4 about the centre: the middle quarter of the sample
        shell.dispatch({Turn, Selector, 1}, ++fx.now);
    fx.settle(1);

    // The overview's window frame: the only 2-px stroke at the overview's height (inner span 248…1160).
    const auto window = [&]() -> gui::RectF {
        fx.settle(1);
        for (const auto& c : fx.dl.commands())
            if (c.op == gui::DrawCmd::Op::Stroke && c.rect.y == 530 && c.rect.h == 60)
                return c.rect;
        return {-1, 0, 0, 0};
    };
    const auto windowX = [&] { return window().x; };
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
    // A touch on the overview jumps the window to that point at once (no wait for the lift).
    touch(gui::touch::kDown, 600, 350);
    const float xTap = windowX();
    touch(gui::touch::kUp, 600, 350);
    CHECK(xTap == Catch::Approx(248.0f + (600.0f * 1.6f - 248.0f) / 912.0f * 912.0f - window().w / 2).margin(2.0));
    CHECK(xTap > 590.0f + 100.0f);
    // A drag goes on from where the press put the frame: the frame follows the finger, a little at a time.
    touch(gui::touch::kDown, 300, 350);
    const float xDown = windowX();
    CHECK(xDown == Catch::Approx(248.0f + (300.0f * 1.6f - 248.0f) - window().w / 2).margin(2.0));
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
    // Dragging the waveform away from the flags pans it 1:1: the same finger distance moves it the same pixels.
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
    CHECK(endX + window().w == Catch::Approx(248 + 912).margin(2.0)); // the frame's right edge at the sample end
    touch(gui::touch::kDown, 700, 350);
    touch(gui::touch::kDrag, 690, 350);
    touch(gui::touch::kUp, 690, 350);
    CHECK(windowX() < endX); // the window moves back at once (no out-of-range dead zone)
}
