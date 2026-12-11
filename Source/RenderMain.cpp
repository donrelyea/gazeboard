#include "Dsp/Engine.h"
#include "Dsp/Presets.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace
{

constexpr int kRate = 44100;

void writeWav (const std::string& path, const std::vector<float>& left, const std::vector<float>& right)
{
    const uint32_t frames = (uint32_t) std::min (left.size(), right.size());
    const uint16_t channels = 2;
    const uint16_t bits = 16;
    const uint32_t dataBytes = frames * channels * (bits / 8);
    std::ofstream out (path, std::ios::binary);
    auto u16 = [&] (uint16_t v)
    {
        out.put ((char) (v & 0xff));
        out.put ((char) ((v >> 8) & 0xff));
    };
    auto u32 = [&] (uint32_t v)
    {
        for (int i = 0; i < 4; ++i)
            out.put ((char) ((v >> (8 * i)) & 0xff));
    };
    out.write ("RIFF", 4);
    u32 (36 + dataBytes);
    out.write ("WAVE", 4);
    out.write ("fmt ", 4);
    u32 (16);
    u16 (1);
    u16 (channels);
    u32 ((uint32_t) kRate);
    u32 ((uint32_t) kRate * channels * bits / 8);
    u16 (channels * bits / 8);
    u16 (bits);
    out.write ("data", 4);
    u32 (dataBytes);
    for (uint32_t i = 0; i < frames; ++i)
    {
        for (float x : { left[i], right[i] })
        {
            const int s = (int) std::lrint (std::clamp (x, -1.f, 1.f) * 32767.f);
            u16 ((uint16_t) (int16_t) std::clamp (s, -32768, 32767));
        }
    }
}

float rnd (uint32_t& s)
{
    s = s * 1664525u + 1013904223u;
    return ((s >> 8) & 0xffffff) / 8388607.f - 1.f;
}

void pluck (std::vector<float>& y, int at, float hz, float amp, float decay, uint32_t seed)
{
    const int n = (int) y.size();
    const int period = std::max (8, (int) std::lround ((double) kRate / hz));
    std::vector<float> buf ((size_t) period);
    uint32_t rng = seed;
    for (int i = 0; i < period; ++i)
        buf[(size_t) i] = rnd (rng) * amp;
    int i = 0;
    float prev = 0.f;
    const float damp = std::clamp (decay, 0.9f, 0.9995f);
    for (int t = at; t < n; ++t)
    {
        const float x = buf[(size_t) i];
        const float z = damp * 0.5f * (x + prev);
        buf[(size_t) i] = z;
        prev = x;
        y[(size_t) t] += z;
        if (++i >= period)
            i = 0;
        if (std::fabs (z) < 1.0e-5f && t > at + kRate / 2)
            break;
    }
}

std::vector<float> guitar (double seconds)
{
    const int n = (int) std::llround (seconds * kRate);
    std::vector<float> y ((size_t) n, 0.f);
    const float chords[][6] = {
        { 82.4f, 123.5f, 164.8f, 196.0f, 246.9f, 329.6f },
        { 73.4f, 110.0f, 146.8f, 220.0f, 293.7f, 349.2f },
        { 98.0f, 146.8f, 196.0f, 246.9f, 293.7f, 392.0f },
        { 87.3f, 130.8f, 174.6f, 220.0f, 261.6f, 349.2f }
    };
    const double beat = 60.0 / 86.0;
    uint32_t seed = 17;
    for (int step = 0; step < (int) (seconds / (beat * 0.5)); ++step)
    {
        const int chord = (step / 8) % 4;
        const int at = (int) std::llround (step * beat * 0.5 * kRate);
        const int string = step % 6;
        const float amp = (step % 2 == 0 ? 0.22f : 0.14f);
        pluck (y, at, chords[chord][string], amp, 0.992f, seed++);
        if (step % 8 == 0)
            pluck (y, at, chords[chord][0] * 0.5f, 0.18f, 0.996f, seed++);
    }
    float maxA = 1.0e-6f;
    for (float x : y)
        maxA = std::max (maxA, std::fabs (x));
    for (float& x : y)
        x = 0.85f * x / maxA;
    return y;
}

struct Stereo
{
    std::vector<float> l, r;
};

Stereo process (const gb::EngineState& state, const std::vector<float>& in)
{
    gb::Engine e;
    e.setState (state);
    e.setTempo (86.f);
    e.prepare (kRate, 256);
    e.snap();
    Stereo out;
    out.l = in;
    out.r = in;
    int done = 0;
    const int n = (int) in.size();
    while (done < n)
    {
        const int block = std::min (256, n - done);
        float* ptrs[2] = { out.l.data() + done, out.r.data() + done };
        e.process (ptrs, 2, block);
        done += block;
    }
    const int tail = (int) (kRate * 2.5);
    out.l.resize (out.l.size() + (size_t) tail);
    out.r.resize (out.r.size() + (size_t) tail);
    int extra = 0;
    while (extra < tail)
    {
        const int block = std::min (256, tail - extra);
        float* ptrs[2] = { out.l.data() + n + extra, out.r.data() + n + extra };
        e.process (ptrs, 2, block);
        extra += block;
    }
    return out;
}

void normalisePair (Stereo& a, Stereo& b)
{
    float peak = 1.0e-6f;
    for (const auto* s : { &a, &b })
        for (const auto* ch : { &s->l, &s->r })
            for (float x : *ch)
                peak = std::max (peak, std::fabs (x));
    const float g = 0.89f / peak;
    for (auto* s : { &a, &b })
        for (auto* ch : { &s->l, &s->r })
            for (float& x : *ch)
                x *= g;
}

int findPreset (const char* name)
{
    for (int i = 0; i < gb::presetCount(); ++i)
        if (std::string (gb::preset (i).name) == name)
            return i;
    return -1;
}

void renderPair (const std::string& dir, const char* id, const char* presetName, const std::vector<float>& dry)
{
    const int index = findPreset (presetName);
    if (index < 0)
    {
        std::cerr << "missing preset " << presetName << "\n";
        return;
    }
    gb::EngineState bypass = gb::preset (index).state;
    for (int i = 0; i < gb::kSlots; ++i)
        bypass.slot[i].bypass = 1.f;
    bypass.limit = 1.f;
    auto before = process (bypass, dry);
    auto after = process (gb::preset (index).state, dry);
    normalisePair (before, after);
    writeWav (dir + "/" + id + "-before.wav", before.l, before.r);
    writeWav (dir + "/" + id + "-after.wav", after.l, after.r);
    std::cout << "rendered " << id << "\n";
}

} // namespace

int main (int argc, char** argv)
{
    std::string dir = "demos";
    for (int i = 1; i < argc; ++i)
    {
        if (std::string (argv[i]) == "--demos" && i + 1 < argc)
            dir = argv[++i];
    }
    const auto dry = guitar (8.0);
    renderPair (dir, "shields-reverse", "Shields Reverse", dry);
    renderPair (dir, "slowdive-savill", "Slowdive Savill", dry);
    renderPair (dir, "guthrie-garlands", "Guthrie Garlands", dry);
    renderPair (dir, "ride-bell", "Ride Bell", dry);
    renderPair (dir, "mary-chain", "Mary Chain", dry);
    renderPair (dir, "glide", "Glide", dry);
    renderPair (dir, "fuzz-gate", "Fuzz Gate Chug", dry);

    gb::EngineState stack = gb::defaultState();
    for (int i = 0; i < gb::kSlots; ++i)
    {
        stack.slot[i].type = gb::Empty;
        stack.slot[i].bypass = 1.f;
        stack.slot[i].pos = (float) i;
    }
    stack.slot[0].type = gb::Stack;
    stack.slot[0].bypass = 0.f;
    stack.slot[0].pos = 0.f;
    const float stackKnobs[6] = { 0.72f, 0.56f, 0.58f, 0.52f, 0.48f, 0.58f };
    for (int k = 0; k < 6; ++k)
        stack.slot[0].k[k] = stackKnobs[k];
    stack.limit = 1.f;
    auto stackOut = process (stack, dry);
    float peak = 1.0e-6f;
    for (const auto* ch : { &stackOut.l, &stackOut.r })
        for (float x : *ch)
            peak = std::max (peak, std::fabs (x));
    const float g = 0.89f / peak;
    for (auto* ch : { &stackOut.l, &stackOut.r })
        for (float& x : *ch)
            x *= g;
    writeWav (dir + "/stack-after.wav", stackOut.l, stackOut.r);
    std::cout << "rendered stack\n";
    return 0;
}
