#include "Dsp/Board.h"
#include "Dsp/Common.h"
#include "Dsp/Engine.h"
#include "Dsp/Presets.h"
#include "WindowFit.h"

#include <cmath>
#include <iostream>
#include <string>
#include <vector>

namespace
{

int fails = 0;

void check (bool ok, const char* expr, int line)
{
    if (! ok)
    {
        std::cerr << "FAIL line " << line << ": " << expr << "\n";
        ++fails;
    }
}

#define CHECK(cond) check ((cond), #cond, __LINE__)

float peak (const std::vector<float>& b)
{
    float m = 0.f;
    for (float x : b)
        m = std::max (m, std::fabs (x));
    return m;
}

float rms (const std::vector<float>& b, int a, int z)
{
    double s = 0.0;
    int n = 0;
    for (int i = a; i < z && i < (int) b.size(); ++i)
    {
        s += (double) b[(size_t) i] * (double) b[(size_t) i];
        ++n;
    }
    return n > 0 ? (float) std::sqrt (s / (double) n) : 0.f;
}

bool finiteBuffer (const std::vector<float>& b)
{
    for (float x : b)
        if (! std::isfinite (x))
            return false;
    return true;
}

std::vector<float> render (const gb::EngineState& state, const std::vector<float>& in, double sr = 48000.0)
{
    gb::Engine e;
    e.setState (state);
    e.setTempo (120.f);
    e.prepare (sr, 256);
    e.snap();
    std::vector<float> l = in;
    std::vector<float> r = in;
    int done = 0;
    while (done < (int) l.size())
    {
        const int n = std::min (128, (int) l.size() - done);
        float* ptrs[2] = { l.data() + done, r.data() + done };
        e.process (ptrs, 2, n);
        done += n;
    }
    for (size_t i = 0; i < l.size(); ++i)
        l[i] = 0.5f * (l[i] + r[i]);
    return l;
}

std::vector<float> sine (float hz, float amp, int n, double sr)
{
    std::vector<float> v ((size_t) n);
    for (int i = 0; i < n; ++i)
        v[(size_t) i] = amp * std::sin (2.0 * 3.141592653589793 * hz * (double) i / sr);
    return v;
}

float zeroCrossHz (const std::vector<float>& b, int a, int z, double sr)
{
    int crosses = 0;
    float prev = b[(size_t) a];
    for (int i = a + 1; i < z && i < (int) b.size(); ++i)
    {
        const float x = b[(size_t) i];
        if (prev <= 0.f && x > 0.f)
            ++crosses;
        prev = x;
    }
    const double seconds = (z - a) / sr;
    return seconds > 0.0 ? (float) (crosses / seconds) : 0.f;
}

int indexOf (const int* list, int n, int slot)
{
    for (int i = 0; i < n; ++i)
        if (list[i] == slot)
            return i;
    return -1;
}

void testSpec()
{
    const auto& sp = gb::specs();
    CHECK ((int) sp.size() == gb::kParamCount);
    CHECK (gb::kParamCount == gb::kGlobals + gb::kSlots * gb::kPerSlot);
    const gb::EngineState def = gb::defaultState();
    for (int i = 0; i < gb::kParamCount; ++i)
    {
        CHECK (! sp[(size_t) i].id.empty());
        CHECK (! sp[(size_t) i].name.empty());
        CHECK (sp[(size_t) i].min < sp[(size_t) i].max);
        CHECK (sp[(size_t) i].def >= sp[(size_t) i].min - 1.0e-3f);
        CHECK (sp[(size_t) i].def <= sp[(size_t) i].max + 1.0e-3f);
        CHECK (std::fabs (gb::stateGet (def, i) - sp[(size_t) i].def) < 1.0e-4f);
        for (int j = i + 1; j < gb::kParamCount; ++j)
            CHECK (sp[(size_t) i].id != sp[(size_t) j].id);
        if (sp[(size_t) i].kind == gb::Kind::Choice)
            CHECK (sp[(size_t) i].choices.size() >= 2u);
    }
    CHECK (sp[0].id == "in_db");
    CHECK (sp[7].id == "wall");
    CHECK (sp[gb::kGlobals].id == "s1_type");
    CHECK (sp[gb::kGlobals + 4].id == "s1_k1");
    CHECK (sp[gb::kParamCount - 1].id == "s12_k8");
    for (int t = 0; t < gb::TypeCount; ++t)
    {
        std::vector<std::string> names;
        for (int k = 0; k < gb::kKnobs; ++k)
        {
            const auto& info = gb::knobInfo (t, k);
            if (info.name == nullptr)
                continue;
            names.emplace_back (info.name);
            for (float norm : { 0.f, 0.25f, 0.5f, 0.75f, 1.f })
            {
                const float disp = gb::displayFromNorm (t, k, norm);
                const float rounded = std::round (disp * 1000000.f) / 1000000.f;
                const float back = gb::normFromDisplay (t, k, rounded);
                CHECK (std::fabs (back - norm) < 0.003f);
            }
        }
        for (size_t a = 0; a < names.size(); ++a)
            for (size_t b = a + 1; b < names.size(); ++b)
                CHECK (names[a] != names[b]);
    }
}

void testOrderStable()
{
    gb::EngineState s = gb::defaultState();
    const float knob = s.slot[2].k[0];
    const float pos2 = s.slot[2].pos;
    const float pos5 = s.slot[5].pos;
    auto before = gb::computeOrder (s);
    const int i2 = indexOf (before.series, before.nSeries, 2);
    const int i5 = indexOf (before.series, before.nSeries, 5);
    CHECK (i2 >= 0 && i5 > i2);
    std::swap (s.slot[2].pos, s.slot[5].pos);
    auto after = gb::computeOrder (s);
    CHECK (indexOf (after.series, after.nSeries, 2) == i5);
    CHECK (indexOf (after.series, after.nSeries, 5) == i2);
    CHECK (s.slot[2].k[0] == knob);
    CHECK (s.slot[2].type == gb::defaultState().slot[2].type);
    CHECK (s.slot[2].pos == pos5);
    CHECK (s.slot[5].pos == pos2);
    const auto& sp = gb::specs();
    int knobIndex = -1;
    for (int i = 0; i < gb::kParamCount; ++i)
        if (sp[(size_t) i].id == "s3_k1")
            knobIndex = i;
    CHECK (knobIndex == gb::kGlobals + 2 * gb::kPerSlot + 4);
    s.wall = 1.f;
    auto wall = gb::computeOrder (s);
    int rev = -1;
    int drive = -1;
    int amp = -1;
    for (int i = 0; i < wall.nSeries; ++i)
    {
        const int type = (int) std::lround (s.slot[wall.series[i]].type);
        if (rev < 0 && gb::categoryOf (type) == gb::CatReverb)
            rev = i;
        if (drive < 0 && gb::categoryOf (type) == gb::CatDrive)
            drive = i;
        if (amp < 0 && gb::categoryOf (type) == gb::CatAmp)
            amp = i;
    }
    CHECK (rev >= 0 && drive >= 0 && amp >= 0);
    CHECK (rev < drive);
    CHECK (rev < amp);
    CHECK (s.slot[2].k[0] == knob);
}

void testPresets()
{
    CHECK (gb::presetCount() >= 18);
    const gb::EngineState def = gb::defaultState();
    bool initMatches = true;
    for (int i = 0; i < gb::kParamCount; ++i)
        if (std::fabs (gb::stateGet (gb::preset (0).state, i) - gb::stateGet (def, i)) > 1.0e-4f)
            initMatches = false;
    CHECK (initMatches);
    CHECK (std::string (gb::preset (0).name) == "Init");
    for (int i = 0; i < gb::presetCount(); ++i)
    {
        const auto& p = gb::preset (i);
        CHECK (p.name != nullptr && p.name[0] != 0);
        CHECK (p.category != nullptr && p.category[0] != 0);
        CHECK (p.source != nullptr && p.source[0] != 0);
        CHECK (p.confidence != nullptr && p.confidence[0] != 0);
        for (int j = i + 1; j < gb::presetCount(); ++j)
            CHECK (std::string (p.name) != gb::preset (j).name);
        for (int s = 0; s < gb::kParamCount; ++s)
        {
            const float v = gb::stateGet (p.state, s);
            const auto& spec = gb::specs()[(size_t) s];
            CHECK (v >= spec.min - 0.05f);
            CHECK (v <= spec.max + 0.05f);
        }
        const auto chain = gb::computeOrder (p.state);
        CHECK (chain.nPost == 1);
        const int eq = chain.post[0];
        CHECK ((int) std::lround (p.state.slot[eq].type) == gb::Graphic);
        for (int k = 0; k < gb::kKnobs; ++k)
            CHECK (std::fabs (p.state.slot[eq].k[k] - 0.5f) < 1.0e-4f);
        for (int i = 0; i < chain.nSeries; ++i)
            CHECK ((int) std::lround (p.state.slot[chain.series[i]].type) != gb::Graphic);
        std::string name;
        gb::EngineState back;
        const std::string text = gb::writePresetText (p.name, p.state);
        CHECK (gb::readPresetText (text, name, back));
        CHECK (name == p.name);
        for (int s = 0; s < gb::kParamCount; ++s)
            CHECK (std::fabs (gb::stateGet (back, s) - gb::stateGet (p.state, s)) < 2.0e-4f);
    }
    CHECK (std::fabs (gb::delayTimeSeconds (gb::Digital, 3.f / 8.f, 1.f, 120.f) - 0.5f) < 1.0e-3f);
}

void testOversampler()
{
    gb::Oversampler2x os;
    os.prepare();
    std::vector<float> y (64, 0.f);
    for (int i = 0; i < 64; ++i)
        y[(size_t) i] = os.process (i == 0 ? 1.f : 0.f, [] (float s) { return s; });
    int at = 0;
    float best = 0.f;
    for (int i = 0; i < 64; ++i)
        if (std::fabs (y[(size_t) i]) > best)
        {
            best = std::fabs (y[(size_t) i]);
            at = i;
        }
    CHECK (at == os.latency);
    float sum = 0.f;
    for (float v : y)
        sum += v;
    if (! (best > 0.45f && std::fabs (sum - 1.f) < 0.08f))
        std::cerr << "oversampler peak " << best << " sum " << sum << "\n";
    CHECK (best > 0.45f);
    CHECK (std::fabs (sum - 1.f) < 0.08f);
    CHECK (finiteBuffer (y));
}

void testSilenceAndLimiter()
{
    const int n = 4800;
    std::vector<float> z ((size_t) n, 0.f);
    for (int i = 0; i < gb::presetCount(); ++i)
    {
        auto y = render (gb::preset (i).state, z);
        CHECK (finiteBuffer (y));
        CHECK (peak (y) < 1.0e-3f);
    }
    gb::EngineState hot = gb::defaultState();
    hot.inDb = 24.f;
    hot.slot[1].k[0] = 1.f;
    hot.slot[6].k[0] = 1.f;
    hot.limit = 1.f;
    auto y = render (hot, sine (220.f, 0.8f, 12000, 48000.0));
    CHECK (finiteBuffer (y));
    CHECK (peak (y) <= 0.92f);
}

void testDriveAndPitch()
{
    gb::EngineState s;
    s = gb::defaultState();
    for (int i = 0; i < gb::kSlots; ++i)
    {
        s.slot[i].type = gb::Empty;
        s.slot[i].bypass = 1.f;
    }
    s.slot[0].type = gb::Rodent;
    s.slot[0].bypass = 0.f;
    s.slot[0].pos = 0.f;
    s.slot[0].k[0] = 0.85f;
    s.slot[0].k[1] = 0.7f;
    s.slot[0].k[2] = 0.7f;
    auto y = render (s, sine (220.f, 0.45f, 8000, 48000.0));
    CHECK (finiteBuffer (y));
    const float crestIn = 1.4142f;
    const float p = peak (y);
    const float r = rms (y, 2000, 7000);
    CHECK (p > 0.05f);
    CHECK (r > 0.01f);
    if (r > 1.0e-4f)
        CHECK (p / r < crestIn * 0.92f);

    gb::EngineState dive = gb::defaultState();
    for (int i = 0; i < gb::kSlots; ++i)
    {
        dive.slot[i].type = gb::Empty;
        dive.slot[i].bypass = 1.f;
    }
    dive.slot[0].type = gb::Dive;
    dive.slot[0].bypass = 0.f;
    dive.slot[0].k[0] = 0.25f;
    dive.slot[0].k[1] = 1.f;
    dive.slot[0].k[2] = 1.f;
    dive.slot[0].k[3] = 0.f;
    auto pitched = render (dive, sine (440.f, 0.4f, 24000, 48000.0));
    CHECK (finiteBuffer (pitched));
    const float hz = zeroCrossHz (pitched, 8000, 22000, 48000.0);
    CHECK (hz > 160.f && hz < 280.f);
}

void testReverseSwell()
{
    gb::EngineState s = gb::defaultState();
    for (int i = 0; i < gb::kSlots; ++i)
    {
        s.slot[i].type = gb::Empty;
        s.slot[i].bypass = 1.f;
    }
    s.slot[0].type = gb::ReverseRoom;
    s.slot[0].bypass = 0.f;
    s.slot[0].pos = 0.f;
    s.slot[0].k[0] = 0.45f;
    s.slot[0].k[1] = 0.55f;
    s.slot[0].k[2] = 0.05f;
    s.slot[0].k[3] = 0.6f;
    s.slot[0].k[4] = 0.55f;
    s.slot[0].k[5] = 1.f;
    s.slot[0].k[6] = 0.7f;
    s.slot[0].k[7] = 0.5f;
    s.limit = 0.f;
    const double sr = 48000.0;
    const int G = gb::reverseSamples (gb::ReverseRoom, s.slot[0].k, sr);
    const int L = 2 * G;
    const int n = L + (int) (sr * 0.6);
    std::vector<float> burst ((size_t) n, 0.f);
    uint32_t rng = 9;
    for (int i = 0; i < (int) (0.03 * sr); ++i)
    {
        rng = rng * 1664525u + 1013904223u;
        burst[(size_t) i] = (((rng >> 8) & 0xffffff) / 8388607.f - 1.f) * 0.7f;
    }
    gb::Engine e;
    e.setState (s);
    e.prepare (sr, 256);
    e.snap();
    CHECK (e.latencySamples() >= L - 8);
    std::vector<float> l = burst;
    std::vector<float> r = burst;
    int done = 0;
    while (done < n)
    {
        const int block = std::min (128, n - done);
        float* ptrs[2] = { l.data() + done, r.data() + done };
        e.process (ptrs, 2, block);
        done += block;
    }
    for (int i = 0; i < n; ++i)
        l[(size_t) i] = 0.5f * (l[(size_t) i] + r[(size_t) i]);
    CHECK (finiteBuffer (l));
    const float early = rms (l, L / 8, L / 3);
    const float late = rms (l, (int) (L * 0.68), (int) (L * 0.95));
    CHECK (late > early * 1.25f);
    CHECK (late > 0.01f);
    CHECK (rms (l, 0, 300) < late * 0.7f);
}

void testBypassAndReorderSmooth()
{
    const double sr = 48000.0;
    gb::EngineState a = gb::defaultState();
    std::vector<float> input = sine (220.f, 0.25f, 12000, sr);
    gb::Engine e;
    e.setState (a);
    e.prepare (sr, 128);
    e.snap();
    std::vector<float> l = input;
    std::vector<float> r = input;
    float prev = 0.f;
    float maxJump = 0.f;
    auto consume = [&] (int from, int to)
    {
        int done = from;
        while (done < to)
        {
            const int block = std::min (64, to - done);
            float* ptrs[2] = { l.data() + done, r.data() + done };
            e.process (ptrs, 2, block);
            for (int i = done; i < done + block; ++i)
            {
                const float y = 0.5f * (l[(size_t) i] + r[(size_t) i]);
                maxJump = std::max (maxJump, std::fabs (y - prev));
                prev = y;
                l[(size_t) i] = input[(size_t) i];
                r[(size_t) i] = input[(size_t) i];
            }
            done += block;
        }
    };
    consume (0, 4000);
    a.slot[0].bypass = 1.f;
    e.setState (a);
    consume (4000, 8000);
    gb::EngineState b = a;
    std::swap (b.slot[3].pos, b.slot[5].pos);
    e.setState (b);
    consume (8000, 12000);
    CHECK (finiteBuffer (l));
    CHECK (maxJump < 0.08f);
}

void testRandomFinite()
{
    uint32_t rng = 42;
    auto next = [&] ()
    {
        rng = rng * 1664525u + 1013904223u;
        return (rng >> 8) / 16777215.f;
    };
    for (int trial = 0; trial < 12; ++trial)
    {
        gb::EngineState s = gb::defaultState();
        s.inDb = -6.f + next() * 18.f;
        s.outDb = -6.f + next() * 8.f;
        s.wall = next() > 0.7f ? 1.f : 0.f;
        s.split = next() > 0.6f ? 1.f : 0.f;
        s.limit = 1.f;
        for (int i = 0; i < gb::kSlots; ++i)
        {
            s.slot[i].type = (float) (int) (next() * (gb::TypeCount - 1));
            s.slot[i].bypass = next() > 0.85f ? 1.f : 0.f;
            s.slot[i].path = (float) (int) (next() * 2.99f);
            s.slot[i].pos = next() * 11.f;
            for (int k = 0; k < gb::kKnobs; ++k)
                s.slot[i].k[k] = next();
        }
        std::vector<float> in (3000);
        for (float& x : in)
            x = (next() * 2.f - 1.f) * 0.6f;
        auto y = render (s, in);
        CHECK (finiteBuffer (y));
        CHECK (peak (y) <= 1.01f);
    }
}

void testGraphicFlat()
{
    gb::EngineState s = gb::defaultState();
    for (int i = 0; i < gb::kSlots; ++i)
    {
        s.slot[i].type = gb::Empty;
        s.slot[i].bypass = 1.f;
    }
    s.slot[0].type = gb::Graphic;
    s.slot[0].bypass = 0.f;
    for (int k = 0; k < 8; ++k)
        s.slot[0].k[k] = 0.5f;
    s.limit = 0.f;
    s.width = 100.f;
    auto y = render (s, sine (440.f, 0.25f, 4000, 48000.0));
    const float err = rms ([&] {
        std::vector<float> d (4000);
        auto dry = sine (440.f, 0.25f, 4000, 48000.0);
        for (int i = 1500; i < 3500; ++i)
            d[(size_t) i] = y[(size_t) i] - dry[(size_t) i];
        return d;
    }(), 1500, 3500);
    CHECK (err < 0.02f);
}

gb::FitRequest requestOn (gb::PxRect frame, int contentW, int contentH, gb::Chrome chrome,
                        const gb::WorkArea* areas, int count)
{
    gb::FitRequest request;
    request.frame = frame;
    request.contentW = contentW;
    request.contentH = contentH;
    request.chrome = chrome;
    request.minW = 1180;
    request.minH = 740;
    request.maxW = 2400;
    request.maxH = 1500;
    request.aspect = 1480.0 / 940.0;
    request.areas = areas;
    request.areaCount = count;
    return request;
}

void testWindowFit()
{
    const gb::Chrome title { 0, 28, 0, 0 };
    const gb::WorkArea laptop[] = { { { 0, 25, 1440, 800 }, true } };
    const auto offscreen = gb::decideWindowFit (requestOn ({ 4000, 100, 1480, 968 }, 1480, 940, title, laptop, 1));
    CHECK (offscreen.move);
    CHECK (offscreen.resize);
    CHECK (! offscreen.lowerMinimum);
    CHECK (offscreen.contentW == 1215);
    CHECK (offscreen.contentH == 772);
    CHECK (offscreen.x == 217);
    CHECK (offscreen.y == 25);

    const gb::WorkArea pair[] = {
        { { 0, 0, 1280, 800 }, true },
        { { -1920, 0, 1920, 1080 }, false }
    };
    const auto secondary = gb::decideWindowFit (requestOn ({ -1700, 80, 800, 500 }, 800, 472, title, pair, 2));
    CHECK (! secondary.move);
    CHECK (! secondary.resize);

    const gb::WorkArea desk[] = { { { 0, 0, 1920, 1080 }, true } };
    const auto peek = gb::decideWindowFit (requestOn ({ 1800, 80, 1480, 968 }, 1480, 940, title, desk, 1));
    CHECK (peek.move);
    CHECK (! peek.resize);
    CHECK (peek.x == 432);
    CHECK (peek.y == 80);

    const gb::WorkArea belowBar[] = { { { 0, 40, 1920, 1000 }, true } };
    const auto above = gb::decideWindowFit (requestOn ({ 100, -20, 1480, 968 }, 1480, 940, title, belowBar, 1));
    CHECK (above.move);
    CHECK (! above.resize);
    CHECK (above.x == 100);
    CHECK (above.y == 48);

    const gb::WorkArea small[] = { { { 0, 0, 1100, 700 }, true } };
    const auto shrunk = gb::decideWindowFit (requestOn ({ 5000, 5000, 1480, 968 }, 1480, 940, title, small, 1));
    CHECK (shrunk.move);
    CHECK (shrunk.resize);
    CHECK (shrunk.lowerMinimum);
    CHECK (shrunk.minW == shrunk.contentW);
    CHECK (shrunk.minH == shrunk.contentH);
    CHECK (shrunk.contentW <= 1100);
    CHECK (shrunk.contentH + title.top <= 700);
    CHECK (shrunk.x >= 0);
    CHECK (shrunk.y == 0);

    const auto onSmall = gb::decideWindowFit (requestOn ({ 0, 0, 1480, 968 }, 1480, 940, title, small, 1));
    CHECK (onSmall.resize);
    CHECK (! onSmall.move);
    CHECK (onSmall.lowerMinimum);

    const gb::WorkArea wide[] = { { { 0, 0, 1600, 1000 }, true } };
    const auto hung = gb::decideWindowFit (requestOn ({ 500, 40, 2000, 1100 }, 2000, 1072, title, wide, 1));
    CHECK (hung.resize);
    CHECK (hung.move);
    CHECK (hung.x == 62);
    CHECK (hung.y == 0);
    CHECK (hung.contentW + title.left + title.right <= 1600);
    CHECK (hung.contentH + title.top + title.bottom <= 1000);
}

} // namespace

int main()
{
    testSpec();
    testWindowFit();
    testOrderStable();
    testPresets();
    testOversampler();
    testSilenceAndLimiter();
    testDriveAndPitch();
    testReverseSwell();
    testBypassAndReorderSmooth();
    testRandomFinite();
    testGraphicFlat();
    if (fails)
    {
        std::cerr << fails << " checks failed\n";
        return 1;
    }
    std::cout << "ok\n";
    return 0;
}
