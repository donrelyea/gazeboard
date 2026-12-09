#pragma once

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace gb
{

inline float clampf (float x, float a, float b)
{
    return std::max (a, std::min (b, x));
}

inline float lerpf (float a, float b, float t)
{
    return a + (b - a) * t;
}

inline float flushDenorm (float x)
{
    return std::fabs (x) < 1.0e-18f ? 0.f : x;
}

inline float dbToGain (float db)
{
    return std::pow (10.f, clampf (db, -80.f, 40.f) / 20.f);
}

inline float smoothCoef (float ms, float sr)
{
    return 1.f - std::exp (-1.f / std::max (1.f, 0.001f * ms * sr));
}

inline int wrapi (int i, int n)
{
    if (n <= 1)
        return 0;
    i %= n;
    if (i < 0)
        i += n;
    return i;
}

inline float polyTan (float x)
{
    const float x2 = x * x;
    return x * (1.f + x2 * (1.f / 3.f + x2 * (2.f / 15.f)));
}

struct OnePole
{
    float z = 0.f;
    float a = 1.f;

    void reset() { z = 0.f; }

    void setLowpass (float sr, float hz)
    {
        hz = clampf (hz, 1.f, 0.45f * std::max (sr, 1.f));
        a = 1.f - std::exp (-2.f * 3.14159265f * hz / std::max (sr, 1.f));
    }

    float lowpass (float x)
    {
        z += a * (x - z);
        z = flushDenorm (z);
        return z;
    }

    float highpass (float x)
    {
        return x - lowpass (x);
    }
};

struct Biquad
{
    float b0 = 1.f, b1 = 0.f, b2 = 0.f, a1 = 0.f, a2 = 0.f;
    float z1 = 0.f, z2 = 0.f;

    void reset() { z1 = z2 = 0.f; }

    float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = flushDenorm (b1 * x - a1 * y + z2);
        z2 = flushDenorm (b2 * x - a2 * y);
        return y;
    }

    void setNormalized (float nb0, float nb1, float nb2, float na0, float na1, float na2)
    {
        const float inv = 1.f / (std::fabs (na0) < 1.0e-12f ? 1.f : na0);
        b0 = nb0 * inv;
        b1 = nb1 * inv;
        b2 = nb2 * inv;
        a1 = na1 * inv;
        a2 = na2 * inv;
    }

    void setLowpass (float sr, float freq, float q)
    {
        freq = clampf (freq, 5.f, 0.45f * sr);
        q = clampf (q, 0.05f, 12.f);
        const float w = 2.f * 3.14159265f * freq / sr;
        const float cw = std::cos (w);
        const float sw = std::sin (w);
        const float alpha = sw / (2.f * q);
        setNormalized ((1.f - cw) * 0.5f, 1.f - cw, (1.f - cw) * 0.5f,
                       1.f + alpha, -2.f * cw, 1.f - alpha);
    }

    void setHighpass (float sr, float freq, float q)
    {
        freq = clampf (freq, 5.f, 0.45f * sr);
        q = clampf (q, 0.05f, 12.f);
        const float w = 2.f * 3.14159265f * freq / sr;
        const float cw = std::cos (w);
        const float sw = std::sin (w);
        const float alpha = sw / (2.f * q);
        setNormalized ((1.f + cw) * 0.5f, -(1.f + cw), (1.f + cw) * 0.5f,
                       1.f + alpha, -2.f * cw, 1.f - alpha);
    }

    void setPeak (float sr, float freq, float q, float gainDb)
    {
        freq = clampf (freq, 5.f, 0.45f * sr);
        q = clampf (q, 0.05f, 12.f);
        gainDb = clampf (gainDb, -24.f, 24.f);
        const float A = std::pow (10.f, gainDb / 40.f);
        const float w = 2.f * 3.14159265f * freq / sr;
        const float cw = std::cos (w);
        const float sw = std::sin (w);
        const float alpha = sw / (2.f * q);
        setNormalized (1.f + alpha * A, -2.f * cw, 1.f - alpha * A,
                       1.f + alpha / A, -2.f * cw, 1.f - alpha / A);
    }
};

struct AllpassDelay
{
    std::vector<float> d;
    int w = 0;
    int len = 1;
    float g = 0.6f;

    void prepare (int n, float gain)
    {
        d.assign ((size_t) std::max (n, 2), 0.f);
        w = 0;
        len = (int) d.size();
        g = gain;
    }

    void reset()
    {
        std::fill (d.begin(), d.end(), 0.f);
        w = 0;
    }

    float process (float x)
    {
        if (d.empty())
            return x;
        const float buf = d[(size_t) w];
        const float y = -g * x + buf;
        d[(size_t) w] = flushDenorm (x + g * y);
        if (++w >= len)
            w = 0;
        return y;
    }
};

// 2x halfband oversampler. Latency is measured from an impulse so drive and
// amp stages can report it. The shaper runs at the high rate.
struct Oversampler2x
{
    static constexpr int kTaps = 31;

    float h[kTaps] {};
    float zu[kTaps] {};
    float zd[kTaps] {};
    int iu = 0;
    int id = 0;
    int latency = 0;
    bool designed = false;

    void design()
    {
        const int m = kTaps / 2;
        double sum = 0.0;
        for (int i = 0; i < kTaps; ++i)
        {
            const int k = i - m;
            const double window = 0.5 - 0.5 * std::cos (2.0 * 3.141592653589793 * i / (kTaps - 1));
            double sinc = 0.5;
            if (k != 0)
                sinc = std::sin (0.5 * 3.141592653589793 * k) / (3.141592653589793 * k);
            h[i] = (float) (sinc * window);
            sum += h[i];
        }
        const float inv = sum == 0.0 ? 1.f : (float) (1.0 / sum);
        for (int i = 0; i < kTaps; ++i)
            h[i] *= inv;
        designed = true;
    }

    void reset()
    {
        std::memset (zu, 0, sizeof (zu));
        std::memset (zd, 0, sizeof (zd));
        iu = id = 0;
    }

    float push (float* z, int& idx, float x) const
    {
        z[idx] = x;
        float y = 0.f;
        int j = idx;
        for (int n = 0; n < kTaps; ++n)
        {
            y += h[n] * z[j];
            if (--j < 0)
                j = kTaps - 1;
        }
        if (++idx == kTaps)
            idx = 0;
        return y;
    }

    template <typename Fn>
    float process (float x, Fn&& fn)
    {
        const float a = fn (push (zu, iu, x) * 2.f);
        const float b = fn (push (zu, iu, 0.f) * 2.f);
        push (zd, id, a);
        return push (zd, id, b);
    }

    void prepare()
    {
        if (! designed)
            design();
        reset();
        int peak = 0;
        float best = 0.f;
        for (int n = 0; n < 64; ++n)
        {
            const float y = process (n == 0 ? 1.f : 0.f, [] (float s) { return s; });
            const float a = std::fabs (y);
            if (a > best)
            {
                best = a;
                peak = n;
            }
        }
        latency = peak;
        reset();
    }
};

inline float readDelay (const std::vector<float>& buf, int w, float delay)
{
    const int n = (int) buf.size();
    if (n < 4)
        return 0.f;
    delay = clampf (delay, 1.f, (float) n - 2.f);
    const int i0 = (int) delay;
    const float f = delay - (float) i0;
    const int p0 = wrapi (w - i0, n);
    const int p1 = wrapi (p0 - 1, n);
    return buf[(size_t) p0] * (1.f - f) + buf[(size_t) p1] * f;
}

inline void writeDelay (std::vector<float>& buf, int& w, float x)
{
    if (buf.empty())
        return;
    buf[(size_t) w] = flushDenorm (x);
    if (++w >= (int) buf.size())
        w = 0;
}

} // namespace gb
