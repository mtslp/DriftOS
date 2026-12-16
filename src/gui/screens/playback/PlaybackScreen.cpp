// PLAYBACK (07-ui-design/screens/playback.md; UI-235…239, UI-344, UID-700…714; v1 ui/screens/playback). Template
// rail+content, context bar trackContext (BACK + track box). WaveformEditor + OverviewStrip + ZoomGauge of the
// selected track's sample; rail SET SLICE · SET SCALE · REVERSE · GRID SNAP; strip PITCH, START, LOOP START, LENGTH,
// LOOP, TRIGGER MODE (the voice parameters).
//   - TIME STRETCH GRAIN: SHIFT shows the GRAIN page (JITTER, SPEED, SIZE, DENSITY, SPRAY, SPREAD; lockable while a
//     step is held, like the other columns), and the waveform shows the sounding note's grains (amber, by their
//     window) and the cloud's position.
//   - TIME STRETCH WAVE: SHIFT shows the WAVE page (POSITION, SCAN, FRAME SIZE, MORPH, DETUNE, TONE; all but FRAME SIZE
//     lockable while a step is held), and the waveform shades the frame the sounding note plays nearest its position.
//   - START / LOOP START / LENGTH are always stored in sample frames (the engine's unit); END = START + LENGTH.
//     GRID SNAP snaps a dragged START / LOOP START / END flag to the drawn slice grid (the equal grid of N =
//     gridCount, or the moved / added points, SLC-011), PLY-004.
//   - The active cursor is the flag whose value changed last (encoder, lock or drag); the rotary zooms in time about
//     it, SHIFT + rotary zooms vertically (UI-237); a tap on the overview moves the window (M p.36); a drag on a flag
//     moves it with snapping (UI-209).
//   - While a step is held, locked S / L / E positions show as mod ghost flags (UID-707).
// v2: the sample comes from the "samples" view, the slice grid from "slices" (gui/screens/setslice/SliceView.h).
// v1's playback.gridSnap has no catalogue row yet: GRID SNAP reads OFF until the domain provides the key.
#include "gui/screens/playback/SampleView.h"
#include "gui/screens/setslice/SliceView.h"

#include "gui/core/Feeds.h"
#include "gui/core/Layout.h"
#include "gui/core/Owners.h"
#include "gui/core/Touch.h"
#include "gui/screens/Screens.h"
#include "gui/screens/TrackInfo.h"
#include "gui/widgets/Button.h"
#include "gui/widgets/WaveformEditor.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>

namespace gui::screens
{
namespace
{
namespace L = layout;
using Kind = hal::ControlEvent::Kind;
constexpr std::string_view kCursorIds[] = {"playback.start", "playback.loopStart", "playback.length"};
constexpr int kMaxSlices = base::kSlices; // SET SLICE: up to 64 slices (SLC-001)
constexpr float kV1FrameSpan = 16777215.0f;         // 2^24 − 1
constexpr float kStretchGrain = 3.0f;                // playback.stretch: GRAIN
constexpr float kStretchWave = 4.0f;                 // playback.stretch: WAVE
// The strip of a GRAIN track: the screen's columns, and the GRAIN page under SHIFT.
constexpr std::array<std::string_view, base::kKnobs> kPlaybackColumns {
    "playback.pitch", "playback.start", "playback.loopStart", "playback.length", "playback.loop", "track.triggerMode"};
constexpr StripSpec kGrainStrip {"PLAYBACK",
                                 kPlaybackColumns,
                                 0,
                                 {"playback.grain.jitter", "playback.grain.speed", "playback.grain.size",
                                  "playback.grain.density", "playback.grain.spray", "playback.grain.spread"},
                                 "GRAIN"};
constexpr StripSpec kWaveStrip {"PLAYBACK",
                                kPlaybackColumns,
                                0,
                                {"playback.wave.position", "playback.wave.scan", "playback.wave.frameSize",
                                 "playback.wave.morph", "playback.wave.detune", "playback.wave.tone"},
                                "WAVE"};

class PlaybackBody final : public Widget, public RailOwner, public StripOwner
{
public:
    // START / LOOP START / LENGTH step 441 frames a detent: the panel encoder's acceleration is capped by the selected
    // track's sample instead.
    long long stripSteps(int column0, const ColumnSpec& spec, bool fine) const override
    {
        if (column0 < 1 || column0 > 3 || host_ == nullptr || grainPage())
            return -1;
        if (fine || ! (spec.coarseStep > 0))
            return 0;
        const auto frames = sampleOf(*host_, host_->state().selectedTrack).frames;
        return std::llround(static_cast<double>(frames) / static_cast<double>(spec.coarseStep));
    }

    // START / LOOP START / LENGTH draw their value track over v1's frame span (2^24 − 1 frames, v1's ParamSpec
    // range) while v2 stores up to 2·10^9 frames: a display-only copy of the column's spec, turns keep the catalogue's.
    void stripColumn(int column0, ParamColumnModel& c) const override
    {
        if (column0 < 1 || column0 > 3 || c.spec == nullptr || grainPage())
            return;
        auto& shown = shownSpecs_[static_cast<std::size_t>(column0 - 1)];
        shown = *c.spec;
        shown.maxValue = std::min(shown.maxValue, kV1FrameSpan);
        c.spec = &shown;
    }

    // A GRAIN (WAVE) track's strip has the GRAIN (WAVE) page under SHIFT.
    const StripSpec* contextualStrip() const override
    {
        const float s = stretch();
        return s == kStretchGrain ? &kGrainStrip : (s == kStretchWave ? &kWaveStrip : nullptr);
    }

    // Turning past GRID SNAP gives the rotary back to waveform zoom only when there is a sample.
    bool railFocusEnter(int) override
    {
        return host_ != nullptr && ! sampleOf(*host_, host_->state().selectedTrack).empty();
    }

    explicit PlaybackBody(const BodyArgs& a) noexcept : host_(a.host) {}
    RectF bounds() const noexcept override { return {224, L::contentTop, 1040, L::contentH}; }

    // The editor model of the selected track now (also used by the tests).
    WaveformModel model() const
    {
        WaveformModel m;
        if (host_ == nullptr)
            return m;
        auto& h = *host_;
        const auto& st = h.state();
        const int t = st.selectedTrack;
        view_ = sampleOf(h, t);
        m.colour = padInk(h, t);
        m.overview = view_.empty() ? nullptr : view_.overview;
        m.frames = view_.frames;
        m.gridSnap = trackFlag(h, "playback.gridSnap", t);
        m.gridCount = SliceView {}.gridCount;
        if (const auto* sl = h.viewAs<SliceView>("slices")) // the track's slice grid and its points (SLC-011)
        {
            m.gridCount = sl->gridCount;
            const auto n = std::min<std::size_t>(sl->starts.size(), kMaxSlices);
            if (n > 0 && sl->customPoints)
            {
                std::copy_n(sl->starts.begin(), n, points_.begin());
                points_[n] = view_.frames;
                m.slicePoints = {points_.data(), n + 1};
            }
        }
        m.loop = trackFlag(h, "playback.loop", t);
        m.reverse = trackFlag(h, "playback.reverse", t);
        const float vs = trackParam(h, "playback.start", t), vl = trackParam(h, "playback.loopStart", t);
        float vn = trackParam(h, "playback.length", t, static_cast<float>(m.frames));
        if (vn <= 0.0f) // LENGTH 0 (a fresh track) is the whole sample
            vn = static_cast<float>(m.frames);
        m.start = toFrames(vs, m);
        m.loopStart = std::max(m.start, toFrames(vl, m));
        m.end = std::clamp<std::int64_t>(m.start + static_cast<std::int64_t>(vn), m.start, m.frames);
        if (m.end <= m.start)
            m.end = m.frames;
        m.loopStart = std::min(m.loopStart, std::max<std::int64_t>(m.start, m.end - 1));
        const float pos = h.feeds().position(t);
        m.play = pos >= 0 && m.frames > 0 ? static_cast<std::int64_t>(pos * static_cast<float>(m.frames)) : -1;
        if (const auto& g = h.feeds().grains(t); g.head >= 0 && m.frames > 0) // the GRAIN note's cloud
        {
            const auto frames = static_cast<double>(m.frames);
            const int n = std::clamp(g.count, 0, GrainMarks::kGrains);
            for (int i = 0; i < n; ++i)
            {
                grainFrames_[static_cast<std::size_t>(i)] =
                    static_cast<std::int64_t>(static_cast<double>(g.pos[static_cast<std::size_t>(i)]) * frames);
                grainLevels_[static_cast<std::size_t>(i)] = g.level[static_cast<std::size_t>(i)];
            }
            m.grainFrames = {grainFrames_.data(), static_cast<std::size_t>(n)};
            m.grainLevels = {grainLevels_.data(), static_cast<std::size_t>(n)};
            m.cloudHead = static_cast<std::int64_t>(static_cast<double>(g.head) * frames);
            if (g.band0 >= 0 && g.band1 > g.band0) // the WAVE note's frame
            {
                m.waveFrom = static_cast<std::int64_t>(static_cast<double>(g.band0) * frames);
                m.waveTo = static_cast<std::int64_t>(static_cast<double>(g.band1) * frames);
            }
        }
        // Active cursor: the value that changed last (UID-704).
        const float now[3] = {vs, vl, vn};
        for (int k = 0; k < 3; ++k)
        {
            if (now[k] != last_[k] && seen_)
                active_ = k;
            last_[k] = now[k];
        }
        seen_ = true;
        m.activeCursor = active_;
        // Step hold: the locked positions as ghosts.
        if (st.stepHeld > 0)
            for (int k = 0; k < 3; ++k)
            {
                float v = 0;
                if (h.values().lockOf(kCursorIds[k], st.trackScope(), st.heldPatternStep(), v))
                {
                    m.ghostMask |= static_cast<std::uint8_t>(1u << k);
                    m.lockGhosts[static_cast<std::size_t>(k)] =
                        k == 2 ? std::min(m.frames, m.start + static_cast<std::int64_t>(v)) : toFrames(v, m);
                }
            }
        const double maxZoom = m.frames > 0 ? std::max(1.0, static_cast<double>(m.frames) / 944.0) : 1.0;
        m.zoomX = std::clamp(zoomX_, 1.0, maxZoom);
        m.zoomY = zoomY_;
        m.zoomCentre = clampCentre(centre_, m.frames, m.zoomX);
        return m;
    }

    void build(DrawList& dl, const UiContext& ctx) const override
    {
        const auto m = model();
        WaveformEditor::drawEditor(dl, ctx, WaveformEditor::kEditor, m);
        WaveformEditor::drawOverview(dl, ctx, WaveformEditor::kOverview, m);
        WaveformEditor::drawZoomGauge(dl, ctx, WaveformEditor::kGaugeX, WaveformEditor::kGaugeY, zoomLevel());
    }

    bool dirty(double) const override
    {
        return host_ != nullptr && host_->feeds().position(host_->state().selectedTrack) >= 0;
    }

    bool handle(const hal::ControlEvent& e, UiContext&) override
    {
        if (host_ == nullptr)
            return false;
        if (e.control == hal::Control::Selector && e.kind == Kind::Turn)
            return zoom(e.value, host_->state().shift);
        if (touch::isTouch(e))
            return touchAt(e);
        return false;
    }

private:
    float stretch() const noexcept
    {
        return host_ != nullptr ? trackParam(*host_, "playback.stretch", host_->state().selectedTrack) : 0.0f;
    }
    // SHIFT on a GRAIN or WAVE track: the strip shows that mode's page.
    bool grainPage() const noexcept
    {
        return host_ != nullptr && host_->state().shift && (stretch() == kStretchGrain || stretch() == kStretchWave);
    }

    static std::int64_t toFrames(float v, const WaveformModel& m) noexcept
    {
        return std::clamp<std::int64_t>(static_cast<std::int64_t>(v), 0, m.frames);
    }
    // GRID SNAP: the grid behind the waveform is lines 0 … lineCount − 1 (start frames) plus the sample end as line
    // `lineCount` (an END may reach it). Line frames are the moved / added slice points or the equal grid.
    static bool hasGrid(const WaveformModel& m) noexcept
    {
        return m.gridSnap && m.frames > 0 && (m.slicePoints.size() >= 2 || m.gridCount > 1);
    }
    static int lineCount(const WaveformModel& m) noexcept
    {
        return m.slicePoints.size() >= 2 ? static_cast<int>(m.slicePoints.size()) - 1 : std::max(1, m.gridCount);
    }
    static std::int64_t lineFrame(int line, const WaveformModel& m) noexcept
    {
        const int n = lineCount(m);
        line = std::clamp(line, 0, n);
        if (m.slicePoints.size() >= 2)
            return m.slicePoints[static_cast<std::size_t>(line)];
        return line == n ? m.frames : static_cast<std::int64_t>(line) * m.frames / n;
    }
    // The line whose frame is nearest to f, between `lo` and `hi`.
    static int nearestLine(std::int64_t f, const WaveformModel& m, int lo, int hi) noexcept
    {
        const int n = lineCount(m);
        if (m.slicePoints.size() >= 2)
        {
            int best = lo;
            for (int k = lo; k <= hi; ++k)
                if (std::llabs(lineFrame(k, m) - f) < std::llabs(lineFrame(best, m) - f))
                    best = k;
            return best;
        }
        const int g = static_cast<int>(std::clamp<std::int64_t>(
            std::llround(static_cast<double>(f) * n / static_cast<double>(m.frames)), lo, hi));
        return g;
    }
    // The grid frame nearest to f while GRID SNAP is on; LOOP START stays at or after START, END strictly after it.
    static std::int64_t snapFrame(std::int64_t f, const WaveformModel& m, int cursor) noexcept
    {
        if (! hasGrid(m))
            return f;
        const int n = lineCount(m);
        int lo = 0, hi = n;
        if (cursor == 1) // LOOP START: from the first line at or after START
            while (lo < n && lineFrame(lo, m) < m.start)
                ++lo;
        else if (cursor == 2) // END: from the first line past START
            while (lo < n && lineFrame(lo, m) <= m.start)
                ++lo;
        hi = std::max(lo, hi);
        return lineFrame(nearestLine(f, m, lo, hi), m);
    }
    // One detent on START / LOOP START / LENGTH with GRID SNAP on moves the flag one grid line (the same line
    // sequence the flags snap to), instead of 441 frames that would snap back to the same line.
    static bool gridTurn(int column, int detents, bool fine, const WaveformModel& m, std::int64_t& frame,
                         bool lengthZero = false) noexcept
    {
        if (! hasGrid(m) || fine || column < 1 || column > 3)
            return false;
        const int cursor = column - 1;
        const std::int64_t cur = cursor == 0 ? m.start : cursor == 1 ? m.loopStart : (lengthZero ? m.frames : m.end);
        const int n = lineCount(m);
        int lo = 0;
        if (cursor == 1)
            while (lo < n && lineFrame(lo, m) < m.start)
                ++lo;
        else if (cursor == 2)
            while (lo < n && lineFrame(lo, m) <= m.start)
                ++lo;
        const int line = nearestLine(cur, m, lo, n);
        frame = lineFrame(std::clamp(line + detents, lo, n), m);
        return true;
    }
    float zoomLevel() const noexcept
    {
        const double maxZoom = std::max(2.0, static_cast<double>(view_.frames) / 944.0);
        return static_cast<float>(std::log2(zoomX_) / std::log2(maxZoom));
    }
    // The window's centre kept so the whole window stays inside the sample: no dead zone at the ends when panning.
    static double clampCentre(double c, std::int64_t frames, double zoomX) noexcept
    {
        if (frames <= 0)
            return 0.5;
        const double f = static_cast<double>(frames), len = f / std::max(1.0, zoomX);
        if (len >= f)
            return 0.5;
        const double half = len / 2.0;
        return std::clamp(c * f, half, f - half) / f;
    }
    bool zoom(int detents, bool vertical)
    {
        const auto m = model();
        if (m.overview == nullptr)
            return false; // Let the shell move focus onto the rail on an empty pad.
        if (vertical)
            zoomY_ = std::clamp(zoomY_ * std::pow(2.0, detents / 4.0), 1.0, 8.0);
        else
        {
            const double maxZoom = std::max(1.0, static_cast<double>(m.frames) / 944.0);
            zoomX_ = std::clamp(m.zoomX * std::pow(2.0, detents / 2.0), 1.0, maxZoom);
            // Zoom about the active cursor (UI-237), kept inside the sample.
            const std::int64_t at = active_ == 0 ? m.start : active_ == 1 ? m.loopStart : m.end;
            centre_ = clampCentre(static_cast<double>(at) / static_cast<double>(m.frames), m.frames, zoomX_);
        }
        return true;
    }
    bool touchAt(const hal::ControlEvent& e)
    {
        const float x = touch::x(e), y = touch::y(e);
        const auto m = model();
        constexpr RectF plot {232, 152, 944, 360};
        if (e.value == touch::kUp)
        {
            if (pan_ == 1 && ! panMoved_) // a tap on the overview moves the window there (M p.36)
                centre_ = clampCentre(static_cast<double>(tapCentre_), m.frames, m.zoomX);
            drag_ = -1;
            pan_ = 0;
            panMoved_ = false;
            return true;
        }
        if (e.value == touch::kDrag)
        {
            if (drag_ >= 0)
            {
                moveCursor(drag_, WaveformEditor::frameAt(m, plot, x + grabDx_), m);
                return true;
            }
            if (pan_ != 0 && m.frames > 0) // drag the window: the waveform follows the finger 1:1
            {
                const double wl = WaveformEditor::windowLength(m);
                const double span = pan_ == 1 ? static_cast<double>(WaveformEditor::kOverview.w) - 48.0 : static_cast<double>(plot.w);
                const double spanFrames = pan_ == 1 ? static_cast<double>(m.frames) : wl;
                const double dx = static_cast<double>(x - panX0_);
                // The overview's frame follows the finger; on the waveform the waveform itself does (the window
                // moves the other way).
                const double ws = std::clamp(panStart_ + (pan_ == 1 ? dx : -dx) / span * spanFrames, 0.0,
                                             std::max(0.0, static_cast<double>(m.frames) - wl));
                centre_ = (ws + wl / 2.0) / static_cast<double>(m.frames);
                panMoved_ = true;
                return true;
            }
            return false;
        }
        if (e.value != touch::kDown)
            return false;
        const auto ov = WaveformEditor::kOverview;
        if (contains(ov, x, y) && m.frames > 0)
        {
            pan_ = 1;
            panX0_ = x;
            panStart_ = WaveformEditor::windowStart(m);
            panMoved_ = false;
            tapCentre_ = std::clamp((x - ov.x - 24) / (ov.w - 48), 0.0f, 1.0f);
            return true;
        }
        if (! contains(WaveformEditor::kEditor, x, y) || m.frames <= 0)
            return contains(WaveformEditor::kEditor, x, y);
        const float xs = WaveformEditor::xOf(m, plot, m.start), xl = WaveformEditor::xOf(m, plot, m.loopStart),
                    xe = WaveformEditor::xOf(m, plot, m.end);
        const bool top = y < 152 + 180;
        int best = -1;
        float bestD = 28;
        const float cand[3] = {xs + 12, xl + 12, xe - 12};
        for (int k = 0; k < 3; ++k)
        {
            if ((k == 1 && ! m.loop) || (k == 0) != top)
                continue;
            const float d = std::fabs(cand[k] - x);
            if (d < bestD)
                bestD = d, best = k;
        }
        if (best >= 0)
        {
            drag_ = best;
            active_ = best;
            grabDx_ = (best == 0 ? xs : best == 1 ? xl : xe) - x; // the marker keeps its offset from the finger
        }
        else // away from the flags: dragging pans the zoomed waveform
        {
            pan_ = 2;
            panX0_ = x;
            panStart_ = WaveformEditor::windowStart(m);
            panMoved_ = false;
        }
        return true;
    }
    void moveCursor(int k, std::int64_t frame, const WaveformModel& m)
    {
        frame = std::clamp<std::int64_t>(snapFrame(frame, m, k), 0, m.frames);
        writeCursor(k, frame, m);
    }
    void writeCursor(int k, std::int64_t frame, const WaveformModel& m)
    {
        const int t = host_->state().selectedTrack;
        const auto& st = host_->state();
        const float v = k == 2 ? static_cast<float>(std::max<std::int64_t>(1, frame - m.start)) : static_cast<float>(frame);
        if (st.stepHeld > 0)
        {
            const auto scope = st.trackScope(t);
            float cur = 0;
            if (host_->values().lockOf(kCursorIds[k], scope, st.heldPatternStep(), cur))
                host_->values().setLock(kCursorIds[k], scope, st.heldPatternStep(), v);
            else
                setTrackParam(*host_, kCursorIds[k], t, v);
            return;
        }
        setTrackParam(*host_, kCursorIds[k], t, v);
    }
    // START / LOOP START / LENGTH with GRID SNAP on: a detent moves the flag one grid line.
    bool stripTurn(int column0, const ColumnSpec& spec, int detents, bool fine) override
    {
        (void) spec;
        if (host_ == nullptr || grainPage() || column0 < 1 || column0 > 3)
            return false;
        const auto m = model();
        const int t = host_->state().selectedTrack;
        const bool lengthZero = column0 == 3 && trackParam(*host_, "playback.length", t, 1.0f) <= 0.0f;
        std::int64_t frame = 0;
        if (! gridTurn(column0, detents, fine, m, frame, lengthZero))
            return false;
        active_ = column0 - 1;
        writeCursor(column0 - 1, frame, m);
        return true;
    }

    ScreenHost* host_;
    double zoomX_ = 1, zoomY_ = 1, centre_ = 0.5;
    int drag_ = -1;
    float grabDx_ = 0;
    // Pan gesture: 0 none, 1 on the overview (the window frame follows the finger), 2 on the waveform (the waveform
    // follows the finger). panStart_ is the window's start frame when the touch went down.
    int pan_ = 0;
    float panX0_ = 0;
    double panStart_ = 0;
    bool panMoved_ = false;
    float tapCentre_ = 0.5f;
    mutable SampleView view_ {};
    mutable std::array<std::int64_t, kMaxSlices + 1> points_ {};
    mutable std::array<ColumnSpec, 3> shownSpecs_ {};
    mutable std::array<std::int64_t, GrainMarks::kGrains> grainFrames_ {};
    mutable std::array<float, GrainMarks::kGrains> grainLevels_ {};
    mutable float last_[3] = {0, 0, 0};
    mutable bool seen_ = false;
    mutable int active_ = 0;
};

std::unique_ptr<Widget> makeWaveformEditor(const ScreenSpec&, const BodyArgs& a)
{
    return std::make_unique<PlaybackBody>(a);
}
constexpr RailItemSpec kPlaybackRail[] = {{RailItemSpec::Kind::Button, "SET SLICE", "track.playback.setSlice"},
                                          {RailItemSpec::Kind::Button, "SET SCALE", "track.playback.setScale"},
                                          {RailItemSpec::Kind::Toggle, "REVERSE", {}, "playback.reverse"},
                                          {RailItemSpec::Kind::Toggle, "GRID SNAP", {}, "playback.gridSnap"}};
} // namespace

void registerPlayback(ScreenRegistry& screens, BodyRegistry& bodies)
{
    bodies.add("WaveformEditor", &makeWaveformEditor);
    screens.add(ScreenSpec {.id = "track.playback",
                            .title = "PLAYBACK",
                            .parent = "track.menu",
                            .body = BodyTemplate::RailContent,
                            .contextBar = ContextBarKind::TrackContext,
                            .rail = kPlaybackRail,
                            .bodyComponent = "WaveformEditor",
                            .strip = {"PLAYBACK", kPlaybackColumns}});
}
} // namespace gui::screens
