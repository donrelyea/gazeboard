#include "Dsp/Engine.h"
#include "Dsp/Common.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>

namespace gb
{
namespace
{

constexpr float kPi = 3.14159265f;

int measuredOsLatency()
{
    static int n = -1;
    if (n < 0)
    {
        Oversampler2x os;
        os.prepare();
        n = std::max (0, os.latency);
    }
    return n;
}

float coefFromMs (float ms, float sr)
{
    return 1.f - std::exp (-1.f / std::max (1.f, 0.001f * ms * sr));
}

} // namespace

struct Engine::Impl
{
    struct Grain
    {
        int start = 0;
        int pos = 0;
        int on = 0;
    };

    struct Line
    {
        std::vector<float> d;
        int w = 0;
        float lp = 0.f;
    };

    struct Slot
    {
        float kSm[kKnobs] {};
        float engaged = 0.f;
        Oversampler2x osL, osR;
        Biquad bq[16];
        OnePole op[10];
        AllpassDelay apL[4], apR[4];
        Line line[8];
        int lenLine[8] {};
        std::vector<float> bufL, bufR, preL, preR, alL, alR;
        int w = 0;
        int preW = 0;
        int alW = 0;
        float lfo = 0.f;
        float lfo2 = 1.3f;
        float env = 0.f;
        float env2 = 0.f;
        float bloom = 0.f;
        float dSm = 400.f;
        float glide = 0.f;
        float d0 = 1536.f;
        float d0R = 1700.f;
        float envFast = 0.f;
        float envSlow = 0.f;
        int cool = 0;
        int launch = 0;
        Grain grain[2];
        float release = 0.f;
        float dcX[2] {};
        float dcY[2] {};
        float dampA = 0.2f;
        float ringL[64] {};
        float ringR[64] {};
        int ringW = 0;
        float lastPh = 0.f;
    };

    struct BusDelay
    {
        std::vector<float> l, r;
        int w = 0;
        void prepare (int n)
        {
            l.assign ((size_t) std::max (n, 4), 0.f);
            r.assign (l.size(), 0.f);
            w = 0;
        }
        void reset()
        {
            std::fill (l.begin(), l.end(), 0.f);
            std::fill (r.begin(), r.end(), 0.f);
            w = 0;
        }
        void run (float& a, float& b, int delay)
        {
            const int n = (int) l.size();
            if (n < 2)
                return;
            l[(size_t) w] = a;
            r[(size_t) w] = b;
            delay = std::max (0, std::min (n - 1, delay));
            const int i = wrapi (w - delay, n);
            a = l[(size_t) i];
            b = r[(size_t) i];
            if (++w >= n)
                w = 0;
        }
    };

    EngineState desired;
    EngineState applied;
    Slot slot[kSlots];
    BusDelay compA, compB;
    OrderList order;
    double sr = 48000.0;
    float tempo = 120.f;
    float dip = 1.f;
    int dipDir = 0;
    bool ready = false;
    int latency = 0;
    float inSm = 1.f;
    float outSm = 1.f;
    float widthSm = 100.f;
    float mixSm = 0.5f;
    float wetHp = 30.f;
    float wetLp = 18000.f;
    std::atomic<float> meterIn { 0.f };
    std::atomic<float> meterOut { 0.f };

    void zeroSlotAudio (Slot& s)
    {
        for (auto& b : s.bq)
            b.reset();
        for (auto& o : s.op)
            o.reset();
        for (int i = 0; i < 4; ++i)
        {
            s.apL[i].reset();
            s.apR[i].reset();
        }
        for (auto& ln : s.line)
        {
            std::fill (ln.d.begin(), ln.d.end(), 0.f);
            ln.w = 0;
            ln.lp = 0.f;
        }
        auto clear = [] (std::vector<float>& v, int& w)
        {
            std::fill (v.begin(), v.end(), 0.f);
            w = 0;
        };
        clear (s.bufL, s.w);
        std::fill (s.bufR.begin(), s.bufR.end(), 0.f);
        clear (s.preL, s.preW);
        std::fill (s.preR.begin(), s.preR.end(), 0.f);
        clear (s.alL, s.alW);
        std::fill (s.alR.begin(), s.alR.end(), 0.f);
        s.osL.reset();
        s.osR.reset();
        s.lfo = 0.f;
        s.lfo2 = 1.3f;
        s.env = s.env2 = s.bloom = 0.f;
        s.dSm = 400.f;
        s.glide = 0.f;
        s.d0 = (float) kPitchDelay - 512.f;
        s.d0R = (float) kPitchDelay - 200.f;
        s.envFast = s.envSlow = 0.f;
        s.cool = 0;
        s.launch = 0;
        s.grain[0] = {};
        s.grain[1] = {};
        s.release = 0.f;
        s.dcX[0] = s.dcX[1] = s.dcY[0] = s.dcY[1] = 0.f;
        std::memset (s.ringL, 0, sizeof (s.ringL));
        std::memset (s.ringR, 0, sizeof (s.ringR));
        s.ringW = 0;
        s.lastPh = 0.f;
    }

    void prepareSlots()
    {
        const int delayN = (int) (sr * 2.55) + 16;
        const int histN = (int) (sr * 1.7) + 16;
        const int fdnN = (int) (sr * 0.38) + 16;
        const float apMs[4] = { 4.1f, 6.9f, 9.7f, 13.1f };
        const float apG[4] = { 0.62f, 0.57f, 0.52f, 0.48f };
        for (auto& s : slot)
        {
            s.bufL.assign ((size_t) delayN, 0.f);
            s.bufR.assign ((size_t) delayN, 0.f);
            s.preL.assign ((size_t) histN, 0.f);
            s.preR.assign ((size_t) histN, 0.f);
            s.alL.assign ((size_t) histN, 0.f);
            s.alR.assign ((size_t) histN, 0.f);
            for (auto& ln : s.line)
                ln.d.assign ((size_t) fdnN, 0.f);
            for (int i = 0; i < 4; ++i)
            {
                const int n = std::max (8, (int) std::lround (apMs[i] * 0.001 * sr));
                s.apL[i].prepare (n, apG[i]);
                s.apR[i].prepare (n, apG[i]);
            }
            if (! s.osL.designed)
                s.osL.design();
            if (! s.osR.designed)
                s.osR.design();
            s.osL.latency = measuredOsLatency();
            s.osR.latency = s.osL.latency;
            zeroSlotAudio (s);
        }
        compA.prepare (histN);
        compB.prepare (histN);
        compA.reset();
        compB.reset();
    }

    static int typeOf (const EngineState::Slot& s)
    {
        const int t = (int) std::lround (s.type);
        if (t < 0 || t >= TypeCount)
            return Empty;
        return t;
    }

    int slotLatency (const Slot& audio, int type) const
    {
        int n = 0;
        if (isNonlinear (type))
            n += measuredOsLatency();
        if (isPitchType (type))
            n += kPitchDelay;
        if (isReverseType (type))
            n += 2 * reverseSamples (type, audio.kSm, sr);
        return n;
    }

    int listLatency (const int* idx, int n) const
    {
        int sum = 0;
        for (int i = 0; i < n; ++i)
            sum += slotLatency (slot[idx[i]], typeOf (applied.slot[idx[i]]));
        return sum;
    }

    void rebuildOrder()
    {
        order = computeOrder (applied);
    }

    bool topoDiffers() const
    {
        if ((applied.wall >= 0.5f) != (desired.wall >= 0.5f))
            return true;
        if ((applied.split >= 0.5f) != (desired.split >= 0.5f))
            return true;
        for (int i = 0; i < kSlots; ++i)
        {
            if (typeOf (applied.slot[i]) != typeOf (desired.slot[i]))
                return true;
            if ((int) std::lround (applied.slot[i].path) != (int) std::lround (desired.slot[i].path))
                return true;
            if (std::fabs (applied.slot[i].pos - desired.slot[i].pos) > 0.02f)
                return true;
        }
        return false;
    }

    void commit()
    {
        for (int i = 0; i < kSlots; ++i)
        {
            const int oldT = typeOf (applied.slot[i]);
            const int newT = typeOf (desired.slot[i]);
            applied.slot[i].type = desired.slot[i].type;
            applied.slot[i].path = desired.slot[i].path;
            applied.slot[i].pos = desired.slot[i].pos;
            if (oldT != newT)
                zeroSlotAudio (slot[i]);
        }
        applied.wall = desired.wall;
        applied.split = desired.split;
        rebuildOrder();
    }

    void syncKnobs (bool immediate)
    {
        const float c = immediate ? 1.f : smoothCoef (18.f, (float) sr);
        const float b = immediate ? 1.f : smoothCoef (8.f, (float) sr);
        inSm += (dbToGain (desired.inDb) - inSm) * (immediate ? 1.f : smoothCoef (20.f, (float) sr));
        outSm += (dbToGain (desired.outDb) - outSm) * (immediate ? 1.f : smoothCoef (20.f, (float) sr));
        widthSm += (desired.width - widthSm) * (immediate ? 1.f : smoothCoef (20.f, (float) sr));
        mixSm += ((desired.abMix / 100.f) - mixSm) * (immediate ? 1.f : smoothCoef (20.f, (float) sr));
        wetHp += (desired.wetHp - wetHp) * (immediate ? 1.f : c);
        wetLp += (desired.wetLp - wetLp) * (immediate ? 1.f : c);
        for (int i = 0; i < kSlots; ++i)
        {
            auto& a = slot[i];
            const float target = desired.slot[i].bypass >= 0.5f ? 0.f : 1.f;
            a.engaged += (target - a.engaged) * b;
            for (int k = 0; k < kKnobs; ++k)
                a.kSm[k] += (desired.slot[i].k[k] - a.kSm[k]) * c;
        }
    }

    void updateCoeffs()
    {
        const float srF = (float) sr;
        for (int si = 0; si < kSlots; ++si)
        {
            auto& s = slot[si];
            const int type = typeOf (applied.slot[si]);
            const float* k = s.kSm;
            if (categoryOf (type) == CatReverb)
            {
                float size = 0.42f + clampf (k[0], 0.f, 1.f) * 1.65f;
                if (type == DarkVast)
                    size *= 1.65f;
                const int base[8] = { 1009, 1231, 1453, 1693, 1901, 2141, 2393, 2689 };
                for (int i = 0; i < 8; ++i)
                {
                    const int maxN = (int) s.line[i].d.size();
                    const float scaled = (float) base[i] * (srF / 48000.f) * size;
                    s.lenLine[i] = std::max (8, std::min (maxN - 4, (int) std::lround (scaled)));
                }
                float dampHz = 700.f + clampf (k[3], 0.f, 1.f) * 12000.f;
                if (type == DarkVast)
                    dampHz *= 0.45f;
                if (type == Bloom)
                    dampHz = std::min (dampHz, 6500.f);
                s.dampA = 1.f - std::exp (-2.f * kPi * clampf (dampHz, 80.f, 16000.f) / srF);
            }
            if (type == Muffin)
            {
                s.bq[0].setLowpass (srF, lerpf (350.f, 4200.f, k[1]), 0.7f);
                s.bq[1].setLowpass (srF, lerpf (350.f, 4200.f, k[1]), 0.7f);
                const float scoop = -10.f * (1.f - std::fabs (k[1] - 0.5f) * 2.f);
                s.bq[2].setPeak (srF, 980.f, 0.8f, scoop);
                s.bq[3].setPeak (srF, 980.f, 0.8f, scoop);
            }
            else if (type == Bender || type == Companion)
            {
                const float hz = type == Companion ? lerpf (900.f, 7000.f, k[1]) : lerpf (500.f, 5000.f, k[1]);
                s.bq[0].setLowpass (srF, hz, 0.7f);
                s.bq[1].setLowpass (srF, hz, 0.7f);
                if (type == Companion)
                {
                    s.bq[2].setHighpass (srF, lerpf (200.f, 1600.f, k[1]), 0.7f);
                    s.bq[3].setHighpass (srF, lerpf (200.f, 1600.f, k[1]), 0.7f);
                }
            }
            else if (type == Rodent)
            {
                const float hz = lerpf (650.f, 7600.f, k[1]);
                s.bq[0].setLowpass (srF, hz, 0.7f);
                s.bq[1].setLowpass (srF, hz, 0.7f);
            }
            else if (type == Screamer)
            {
                s.bq[0].setHighpass (srF, 680.f, 0.7f);
                s.bq[1].setHighpass (srF, 680.f, 0.7f);
                const float hz = lerpf (700.f, 6200.f, k[1]);
                s.bq[2].setLowpass (srF, hz, 0.7f);
                s.bq[3].setLowpass (srF, hz, 0.7f);
            }
            else if (type == Stack || type == Combo)
            {
                s.bq[0].setPeak (srF, type == Stack ? 750.f : 900.f, 0.8f, displayFromNorm (type, type == Stack ? 2 : 1, type == Stack ? k[2] : k[1]));
                s.bq[1].setPeak (srF, type == Stack ? 750.f : 900.f, 0.8f, displayFromNorm (type, type == Stack ? 2 : 1, type == Stack ? k[2] : k[1]));
                s.bq[2].setPeak (srF, type == Stack ? 115.f : 110.f, type == Stack ? 1.05f : 0.8f, type == Stack ? 6.0f : 2.f);
                s.bq[3].setPeak (srF, type == Stack ? 115.f : 110.f, type == Stack ? 1.05f : 0.8f, type == Stack ? 6.0f : 2.f);
                s.bq[4].setPeak (srF, 2400.f, 0.9f, type == Stack ? 0.6f : 3.4f);
                s.bq[5].setPeak (srF, 2400.f, 0.9f, type == Stack ? 0.6f : 3.4f);
                const float lp = type == Stack ? 5400.f : lerpf (8600.f, 2400.f, k[3]);
                s.bq[6].setLowpass (srF, lp, type == Stack ? 0.6f : 0.7f);
                s.bq[7].setLowpass (srF, lp, type == Stack ? 0.6f : 0.7f);
                s.bq[8].setHighpass (srF, type == Stack ? 40.f : 90.f, 0.7f);
                s.bq[9].setHighpass (srF, type == Stack ? 40.f : 90.f, 0.7f);
                if (type == Stack)
                {
                    s.bq[10].setPeak (srF, 320.f, 0.7f, 3.2f);
                    s.bq[11].setPeak (srF, 320.f, 0.7f, 3.2f);
                }
                if (type == Combo)
                {
                    s.bq[10].setHighpass (srF, 1800.f, 0.7f);
                    s.bq[11].setHighpass (srF, 1800.f, 0.7f);
                }
            }
            else if (type == Graphic)
            {
                const float f[7] = { 100.f, 200.f, 400.f, 800.f, 1600.f, 3200.f, 6400.f };
                for (int i = 0; i < 7; ++i)
                {
                    const float db = displayFromNorm (Graphic, i, k[i]);
                    s.bq[i].setPeak (srF, f[i], 1.5f, db);
                    s.bq[i + 7].setPeak (srF, f[i], 1.5f, db);
                }
            }
            else if (type == Squeeze || type == Lift)
            {
                s.op[6].setLowpass (srF, 1400.f);
                s.op[7].setLowpass (srF, 1400.f);
            }
            if (isTimeType (type))
            {
                s.op[4].setLowpass (srF, clampf (wetLp, 800.f, 20000.f));
                s.op[5].setLowpass (srF, clampf (wetLp, 800.f, 20000.f));
                s.op[2].setLowpass (srF, clampf (wetHp, 15.f, 2000.f));
                s.op[3].setLowpass (srF, clampf (wetHp, 15.f, 2000.f));
                s.op[0].setLowpass (srF, 1100.f);
                s.op[1].setLowpass (srF, 1100.f);
                if (type == Bloom)
                {
                    s.bq[12].setLowpass (srF, 7200.f, 0.7f);
                    s.bq[13].setLowpass (srF, 7200.f, 0.7f);
                }
                if (type == SoftFocus || type == DarkVast)
                {
                    s.bq[12].setLowpass (srF, type == DarkVast ? 4500.f : 6500.f, 0.7f);
                    s.bq[13].setLowpass (srF, type == DarkVast ? 4500.f : 6500.f, 0.7f);
                }
            }
            if (type == Tape)
            {
                s.op[8].setLowpass (srF, 2800.f);
                s.op[9].setLowpass (srF, 2800.f);
            }
        }
    }

    void refreshLatency()
    {
        const int series = listLatency (order.series, order.nSeries);
        const int a = listLatency (order.pathA, order.nA);
        const int b = listLatency (order.pathB, order.nB);
        const int post = listLatency (order.post, order.nPost);
        if (order.nA == 0 && order.nB == 0)
            latency = series + post;
        else if (order.nA == 0)
            latency = series + b + post;
        else if (order.nB == 0)
            latency = series + a + post;
        else
            latency = series + std::max (a, b) + post;
    }

    void writeBuf (Slot& s, float l, float r)
    {
        if (s.bufL.empty())
            return;
        s.bufL[(size_t) s.w] = flushDenorm (l);
        s.bufR[(size_t) s.w] = flushDenorm (r);
        if (++s.w >= (int) s.bufL.size())
            s.w = 0;
    }

    void writePre (Slot& s, float l, float r)
    {
        if (s.preL.empty())
            return;
        s.preL[(size_t) s.preW] = flushDenorm (l);
        s.preR[(size_t) s.preW] = flushDenorm (r);
        if (++s.preW >= (int) s.preL.size())
            s.preW = 0;
    }

    float dc (Slot& s, int ch, float x)
    {
        const float y = x - s.dcX[ch] + 0.995f * s.dcY[ch];
        s.dcX[ch] = x;
        s.dcY[ch] = flushDenorm (y);
        return y;
    }

    void pushRing (Slot& s, float l, float r)
    {
        s.ringL[s.ringW] = l;
        s.ringR[s.ringW] = r;
        s.ringW = (s.ringW + 1) & 63;
    }

    float readRing (const Slot& s, int ch, int delay) const
    {
        delay = std::max (0, std::min (63, delay));
        const int i = (s.ringW - 1 - delay) & 63;
        return ch == 0 ? s.ringL[i] : s.ringR[i];
    }

    float pitchRead (Slot& s, int ch, float& dState, float x, float ratio)
    {
        auto& buf = ch == 0 ? s.bufL : s.bufR;
        const float center = (float) kPitchDelay;
        const float grain = 2048.f;
        const float lo = center - grain * 0.5f;
        const float hi = center + grain * 0.5f;
        if (std::fabs (ratio - 1.f) < 1.0e-4f)
            return readDelay (buf, s.w, center);
        dState += 1.f - ratio;
        while (dState < lo)
            dState += grain;
        while (dState > hi)
            dState -= grain;
        float d1 = dState + grain * 0.5f;
        if (d1 > hi)
            d1 -= grain;
        auto hann = [&] (float d)
        {
            float p = (d - lo) / grain;
            p = clampf (p, 0.f, 1.f);
            return 0.5f - 0.5f * std::cos (2.f * kPi * p);
        };
        return readDelay (buf, s.w, dState) * hann (dState) + readDelay (buf, s.w, d1) * hann (d1);
    }

    void tilt (Slot& s, float tone, float& l, float& r)
    {
        const float lpL = s.op[6].lowpass (l);
        const float lpR = s.op[7].lowpass (r);
        const float t = clampf (tone, 0.f, 1.f);
        l = lerpf (lpL, l - lpL, t) * 2.f;
        r = lerpf (lpR, r - lpR, t) * 2.f;
    }

    void gate (Slot& s, float amount, float& l, float& r)
    {
        const float e = std::max (std::fabs (l), std::fabs (r));
        if (e > s.env)
            s.env += 0.25f * (e - s.env);
        else
            s.env += lerpf (0.0015f, 0.02f, amount) * (e - s.env);
        s.env = flushDenorm (s.env);
        const float th = 0.003f + amount * amount * 0.22f;
        float g = s.env >= th ? 1.f : s.env / std::max (1.0e-5f, th);
        g = clampf (g, 0.f, 1.f);
        g = g * g * (3.f - 2.f * g);
        l *= g;
        r *= g;
    }

    void shapeDrive (Slot& s, int type, const float* k, float& l, float& r)
    {
        const int osLat = measuredOsLatency();
        if (type == Screamer || type == Combo)
        {
            const float preL = type == Screamer ? s.bq[0].process (l) : (l + 0.5f * s.bq[10].process (l));
            const float preR = type == Screamer ? s.bq[1].process (r) : (r + 0.5f * s.bq[11].process (r));
            l = preL;
            r = preR;
        }
        const float drive = k[0];
        auto shaper = [&] (float x)
        {
            switch (type)
            {
                case Muffin:
                {
                    float y = std::tanh (x * (1.f + drive * 70.f));
                    return std::tanh (y * (2.1f + drive * 3.2f));
                }
                case Bender:
                {
                    const float y = x * (1.f + drive * 95.f);
                    if (y >= 0.f)
                        return std::tanh (y);
                    return -std::tanh (-y * 0.52f) * 0.72f;
                }
                case Rodent:
                    return std::tanh (clampf (x * (1.f + drive * 110.f), -1.4f, 1.4f) * 1.25f);
                case Screamer:
                {
                    const float y = x * (1.f + drive * 36.f);
                    if (y >= 0.f)
                        return std::tanh (y);
                    return -std::tanh (-y * 0.65f) * 0.8f;
                }
                case Companion:
                {
                    const float y = std::tanh (x * (6.f + drive * 130.f));
                    const float rect = std::tanh (std::fabs (x) * (10.f + drive * 40.f));
                    return std::tanh (y + 0.55f * rect);
                }
                case Stack:
                {
                    // Softer and slightly asymmetric. Bass is not high-passed
                    // before this stage, so the low strings still reach the clip.
                    const float g = 0.85f + drive * 36.f;
                    float y = x * g;
                    if (y >= 0.f)
                        y = std::tanh (y * 0.9f);
                    else
                        y = -std::tanh (-y * 0.62f) * 0.9f;
                    return std::tanh (y * 1.2f);
                }
                case Combo:
                {
                    float y = std::tanh (x * (1.f + drive * 20.f));
                    return std::tanh (y * 1.25f);
                }
                default:
                    return std::tanh (x);
            }
        };
        const float inL = l;
        const float inR = r;
        l = s.osL.process (inL, shaper);
        r = s.osR.process (inR, shaper);
        pushRing (s, inL, inR);
        if (type == Screamer)
        {
            l = l * 0.85f + readRing (s, 0, osLat) * 0.42f;
            r = r * 0.85f + readRing (s, 1, osLat) * 0.42f;
        }
        l = dc (s, 0, l);
        r = dc (s, 1, r);
    }

    void wetFilter (Slot& s, float tone, float& l, float& r)
    {
        const float tL = s.op[0].lowpass (l);
        const float tR = s.op[1].lowpass (r);
        const float t = clampf (tone, 0.f, 1.f);
        l = lerpf (tL, l - tL, t) * 2.f;
        r = lerpf (tR, r - tR, t) * 2.f;
        const float hpL = l - s.op[2].lowpass (l);
        const float hpR = r - s.op[3].lowpass (r);
        l = s.op[4].lowpass (hpL);
        r = s.op[5].lowpass (hpR);
    }

    void widthOf (float amount, float& l, float& r)
    {
        const float m = 0.5f * (l + r);
        const float s = 0.5f * (l - r) * clampf (amount, 0.f, 1.5f);
        l = m + s;
        r = m - s;
    }

    void fdn (Slot& s, int type, const float* k, float inL, float inR, float& oL, float& oR)
    {
        if (type == Bloom)
        {
            const float e = 0.5f * (std::fabs (inL) + std::fabs (inR));
            const float atk = coefFromMs (30.f + k[4] * 420.f, (float) sr);
            if (e > s.bloom)
                s.bloom += atk * (e - s.bloom);
            else
                s.bloom += 0.0012f * (e - s.bloom);
            const float open = s.bloom / (s.bloom + 0.06f);
            const float g = 0.22f + 0.78f * open;
            inL *= g;
            inR *= g;
        }
        float dL = inL;
        float dR = inR;
        for (int i = 0; i < 4; ++i)
        {
            dL = s.apL[i].process (dL);
            dR = s.apR[i].process (dR);
        }
        s.lfo += 2.f * kPi * (type == DarkVast ? 0.07f : 0.13f) / (float) sr;
        if (s.lfo > 100.f)
            s.lfo -= 100.f;
        float modAmt = 0.0035f;
        if (type == DarkVast)
            modAmt = 0.0025f + k[4] * 0.012f;
        else if (type == SoftFocus)
            modAmt = 0.002f + k[4] * 0.008f;
        const float rt = std::max (0.08f, displayFromNorm (type, 1, k[1]));
        float x[8];
        float raw = 0.f;
        for (int i = 0; i < 8; ++i)
        {
            const float mod = 1.f + modAmt * std::sin (s.lfo * (1.f + 0.05f * (float) i) + (float) i);
            const float delay = clampf ((float) s.lenLine[i] * mod, 4.f, (float) s.line[i].d.size() - 3.f);
            const float tap = readDelay (s.line[i].d, s.line[i].w, delay);
            s.line[i].lp += s.dampA * (tap - s.line[i].lp);
            s.line[i].lp = flushDenorm (s.line[i].lp);
            x[i] = s.line[i].lp;
            raw += x[i];
        }
        const float house = raw * 0.25f;
        float accL = 0.f;
        float accR = 0.f;
        for (int i = 0; i < 8; ++i)
        {
            const float delaySec = (float) s.lenLine[i] / (float) sr;
            float g = std::exp (-6.907755f * delaySec / rt);
            g = clampf (g, 0.f, 0.9992f);
            const float inject = (i < 4 ? dL : dR) * 0.42f;
            const float fb = (x[i] - house) * g + inject;
            auto& ln = s.line[i];
            if (! ln.d.empty())
            {
                ln.d[(size_t) ln.w] = flushDenorm (fb);
                if (++ln.w >= (int) ln.d.size())
                    ln.w = 0;
            }
            if (i & 1)
                accR += x[i];
            else
                accL += x[i];
        }
        oL = accL * 0.42f;
        oR = accR * 0.42f;
        if (type == Bloom)
        {
            oL = std::floor (oL * 1536.f + 0.5f) / 1536.f;
            oR = std::floor (oR * 1536.f + 0.5f) / 1536.f;
            oL = s.bq[12].process (oL);
            oR = s.bq[13].process (oR);
        }
        else if (type == DarkVast || type == SoftFocus)
        {
            oL = s.bq[12].process (oL);
            oR = s.bq[13].process (oR);
        }
    }

    void reverseGrain (Slot& s, int type, int G, float tL, float tR, float& oL, float& oR)
    {
        if (s.bufL.empty())
        {
            oL = tL;
            oR = tR;
            return;
        }
        const int n = (int) s.bufL.size();
        const int w = s.w;
        s.bufL[(size_t) w] = flushDenorm (tL);
        s.bufR[(size_t) w] = flushDenorm (tR);
        if (++s.w >= n)
            s.w = 0;
        const int hop = std::max (8, G / 2);
        s.launch++;
        if (s.launch >= hop)
        {
            s.launch = 0;
            int idx = 0;
            if (s.grain[0].on && ! s.grain[1].on)
                idx = 1;
            else if (s.grain[0].on && s.grain[1].on)
                idx = s.grain[0].pos >= s.grain[1].pos ? 0 : 1;
            Grain& g = s.grain[idx];
            g.on = 1;
            g.pos = 0;
            g.start = wrapi (w - G + 1, n);
        }
        const int fade = std::max (8, (int) std::lround (0.007 * sr));
        oL = 0.f;
        oR = 0.f;
        for (auto& g : s.grain)
        {
            if (! g.on)
                continue;
            const int src = wrapi (g.start + (G - 1 - g.pos), n);
            const float p = (float) g.pos / (float) std::max (1, G);
            float win = p * p;
            if (g.pos < fade)
                win *= (float) g.pos / (float) fade;
            const int endFade = type == GatedReverse ? std::max (fade * 3, G / 7) : fade;
            if (g.pos > G - endFade)
                win *= (float) (G - g.pos) / (float) std::max (1, endFade);
            oL += s.bufL[(size_t) src] * win;
            oR += s.bufR[(size_t) src] * win;
            if (++g.pos >= G)
                g.on = 0;
        }
        oL *= 2.4f;
        oR *= 2.4f;
    }

    void render (Slot& s, int type, float inL, float inR, float& oL, float& oR)
    {
        const float* k = s.kSm;
        const float srF = (float) sr;
        oL = inL;
        oR = inR;
        switch (type)
        {
            case Squeeze:
            {
                const float e = std::max (std::fabs (inL), std::fabs (inR));
                const float atk = coefFromMs (std::max (0.2f, displayFromNorm (type, 3, k[3])), srF);
                const float rel = coefFromMs (std::max (5.f, displayFromNorm (type, 4, k[4])), srF);
                s.env += (e > s.env ? atk : rel) * (e - s.env);
                const float sustain = clampf (k[0], 0.f, 1.f);
                const float thresh = lerpf (0.55f, 0.035f, sustain);
                const float ratio = lerpf (1.4f, 14.f, sustain);
                float gr = 1.f;
                if (s.env > thresh)
                    gr = std::pow (s.env / thresh, (1.f / ratio) - 1.f);
                gr = clampf (gr, 0.03f, 8.f);
                float wL = std::tanh (inL * gr * 1.6f);
                float wR = std::tanh (inR * gr * 1.6f);
                tilt (s, k[5], wL, wR);
                const float lvl = dbToGain (displayFromNorm (type, 1, k[1]));
                wL *= lvl;
                wR *= lvl;
                const float dry = clampf (k[2], 0.f, 1.f);
                oL = wL * (1.f - dry) + inL * dry;
                oR = wR * (1.f - dry) + inR * dry;
                break;
            }
            case Lift:
            {
                const float g = dbToGain (displayFromNorm (type, 0, k[0]));
                float wL = std::tanh (inL * g * 0.9f) / std::tanh (0.9f);
                float wR = std::tanh (inR * g * 0.9f) / std::tanh (0.9f);
                tilt (s, k[1], wL, wR);
                oL = wL;
                oR = wR;
                break;
            }
            case Muffin:
            case Bender:
            case Rodent:
            case Screamer:
            case Companion:
            {
                float wL = inL;
                float wR = inR;
                shapeDrive (s, type, k, wL, wR);
                if (type == Muffin)
                {
                    const float lpL = s.bq[0].process (wL);
                    const float lpR = s.bq[1].process (wR);
                    wL = lerpf (lpL, wL - lpL, k[1]) * 2.f;
                    wR = lerpf (lpR, wR - lpR, k[1]) * 2.f;
                    wL = s.bq[2].process (wL);
                    wR = s.bq[3].process (wR);
                    const float lvl = dbToGain (displayFromNorm (type, 2, k[2]));
                    oL = wL * lvl;
                    oR = wR * lvl;
                }
                else if (type == Bender)
                {
                    const float octL = std::fabs (wL);
                    const float octR = std::fabs (wR);
                    wL = lerpf (wL, octL, clampf (k[4], 0.f, 1.f));
                    wR = lerpf (wR, octR, clampf (k[4], 0.f, 1.f));
                    wL = s.bq[0].process (wL);
                    wR = s.bq[1].process (wR);
                    gate (s, k[3], wL, wR);
                    const float lvl = dbToGain (displayFromNorm (type, 2, k[2]));
                    oL = wL * lvl;
                    oR = wR * lvl;
                }
                else if (type == Rodent)
                {
                    wL = s.bq[0].process (wL);
                    wR = s.bq[1].process (wR);
                    const float lvl = dbToGain (displayFromNorm (type, 2, k[2]));
                    oL = wL * lvl;
                    oR = wR * lvl;
                }
                else if (type == Screamer)
                {
                    wL = s.bq[2].process (wL);
                    wR = s.bq[3].process (wR);
                    const float lvl = dbToGain (displayFromNorm (type, 2, k[2]));
                    oL = wL * lvl;
                    oR = wR * lvl;
                }
                else
                {
                    wL = s.bq[2].process (wL);
                    wR = s.bq[3].process (wR);
                    wL = s.bq[0].process (wL);
                    wR = s.bq[1].process (wR);
                    gate (s, k[3], wL, wR);
                    const float lvl = dbToGain (displayFromNorm (type, 2, k[3] >= 0 ? k[2] : k[2]));
                    oL = wL * lvl;
                    oR = wR * lvl;
                }
                break;
            }
            case Dive:
            case Detune:
            case Glide:
            {
                float semiL = 0.f;
                float semiR = 0.f;
                if (type == Dive)
                {
                    float semi = displayFromNorm (Dive, 0, k[0]) * clampf (k[2], 0.f, 1.f);
                    if (k[3] >= 0.5f)
                        semi = -std::fabs (semi);
                    semiL = semiR = semi;
                }
                else if (type == Detune)
                {
                    const float c = displayFromNorm (Detune, 0, k[0]) / 100.f;
                    semiL = -c;
                    semiR = c;
                }
                else
                {
                    const float period = std::max (0.05f, displayFromNorm (Glide, 1, k[1]) * 0.001f);
                    s.glide += 1.f / (period * srF);
                    if (s.glide >= 1.f)
                        s.glide -= 1.f;
                    const float fall = s.glide < 0.84f ? s.glide / 0.84f : (1.f - (s.glide - 0.84f) / 0.16f);
                    const float semi = -displayFromNorm (Glide, 0, k[0]) * fall;
                    semiL = semiR = semi;
                }
                const float ratioL = std::pow (2.f, clampf (semiL, -24.f, 24.f) / 12.f);
                const float ratioR = std::pow (2.f, clampf (semiR, -24.f, 24.f) / 12.f);
                const float wetL = pitchRead (s, 0, s.d0, inL, ratioL);
                const float wetR = pitchRead (s, 1, s.d0R, inR, ratioR);
                writeBuf (s, inL, inR);
                const float dryL = readDelay (s.bufL, s.w, (float) kPitchDelay);
                const float dryR = readDelay (s.bufR, s.w, (float) kPitchDelay);
                const int mixKnob = type == Detune ? 1 : 2;
                const float mix = clampf (k[mixKnob], 0.f, 1.f);
                oL = dryL * (1.f - mix) + wetL * mix;
                oR = dryR * (1.f - mix) + wetR * mix;
                break;
            }
            case Ensemble:
            case Dimension:
            {
                s.lfo += 2.f * kPi * (type == Ensemble ? std::max (0.05f, displayFromNorm (type, 0, k[0])) : 0.18f) / srF;
                const float depth = type == Ensemble ? k[1] : 0.28f + 0.2f * ((int) std::lround (clampf (displayFromNorm (Dimension, 0, k[0]), 1.f, 4.f)) - 1) * 0.15f;
                const float base = type == Ensemble ? 0.0072f : 0.006f + 0.0022f * clampf (k[0], 0.f, 1.f);
                const float dL = (base + 0.0032f * depth * std::sin (s.lfo)) * srF;
                const float dR = (base * 1.17f + 0.0032f * depth * std::sin (s.lfo + 2.2f)) * srF;
                writeBuf (s, inL, inR);
                float wL = readDelay (s.bufL, s.w, dL);
                float wR = readDelay (s.bufR, s.w, dR);
                if (type == Dimension)
                {
                    wL = 0.6f * wL + 0.4f * readDelay (s.bufL, s.w, dL * 1.6f);
                    wR = 0.6f * wR + 0.4f * readDelay (s.bufR, s.w, dR * 1.55f);
                    wL = s.op[0].lowpass (wL);
                    wR = s.op[1].lowpass (wR);
                }
                const float mix = clampf (type == Ensemble ? k[2] : k[1], 0.f, 1.f);
                oL = inL * (1.f - mix) + wL * mix;
                oR = inR * (1.f - mix) + wR * mix;
                break;
            }
            case Jet:
            {
                const float rate = std::max (0.02f, displayFromNorm (type, 0, k[0]));
                s.lfo += 2.f * kPi * rate / srF;
                const float d = (0.0007f + 0.0065f * clampf (k[1], 0.f, 1.f) * (0.5f + 0.5f * std::sin (s.lfo))) * srF;
                const float fb = clampf (k[2], 0.f, 1.f) * 1.15f;
                const float recL = readDelay (s.bufL, s.w, d);
                const float recR = readDelay (s.bufR, s.w, d);
                writeBuf (s, inL + std::tanh (recL) * fb, inR + std::tanh (recR) * fb);
                const float mix = clampf (k[3], 0.f, 1.f);
                oL = inL * (1.f - mix) + recL * mix;
                oR = inR * (1.f - mix) + recR * mix;
                break;
            }
            case Phase:
            {
                const float rate = std::max (0.02f, displayFromNorm (type, 0, k[0]));
                s.lfo += 2.f * kPi * rate / srF;
                const float depth = clampf (k[1], 0.f, 1.f);
                const float fc = 220.f * std::pow (18.f, clampf (0.5f + 0.5f * std::sin (s.lfo) * depth, 0.f, 1.f));
                const float t = std::tan (kPi * clampf (fc, 40.f, 0.45f * srF) / srF);
                const float a = (1.f - t) / (1.f + t);
                const float fb = clampf (k[2], 0.f, 1.f) * 0.72f;
                float yL = inL + fb * s.lastPh;
                float yR = inR + fb * s.lastPh;
                for (int i = 0; i < 4; ++i)
                {
                    const float bL = s.ringL[i];
                    const float oL1 = -a * yL + bL;
                    s.ringL[i] = flushDenorm (yL + a * oL1);
                    yL = oL1;
                    const float bR = s.ringR[i];
                    const float oR1 = -a * yR + bR;
                    s.ringR[i] = flushDenorm (yR + a * oR1);
                    yR = oR1;
                }
                s.lastPh = 0.5f * (yL + yR);
                const float mix = clampf (k[3], 0.f, 1.f);
                oL = inL * (1.f - mix) + yL * mix;
                oR = inR * (1.f - mix) + yR * mix;
                break;
            }
            case Wobble:
            {
                const float rate = std::max (0.05f, displayFromNorm (type, 0, k[0]));
                s.lfo += 2.f * kPi * rate / srF;
                float sL = std::sin (s.lfo);
                const float shape = clampf (k[2], 0.f, 1.f);
                sL = lerpf (sL, sL >= 0.f ? 1.f : -1.f, shape);
                const float depth = clampf (k[1], 0.f, 1.f);
                if (k[3] < 0.5f)
                {
                    const float m = 1.f - depth * (0.5f + 0.5f * sL);
                    oL = inL * m;
                    oR = inR * m;
                }
                else
                {
                    const float d = (0.0035f + 0.003f * depth * sL) * srF;
                    writeBuf (s, inL, inR);
                    const float wL = readDelay (s.bufL, s.w, std::fabs (d));
                    const float wR = readDelay (s.bufR, s.w, std::fabs (d) * 1.01f);
                    oL = lerpf (inL, wL, depth);
                    oR = lerpf (inR, wR, depth);
                }
                break;
            }
            case PanTrem:
            {
                const float rate = std::max (0.05f, displayFromNorm (type, 0, k[0]));
                s.lfo += 2.f * kPi * rate / srF;
                const float sL = std::sin (s.lfo);
                const float depth = clampf (k[1], 0.f, 1.f);
                if (k[2] < 0.5f)
                {
                    oL = inL * (1.f - depth * (0.5f + 0.5f * sL));
                    oR = inR * (1.f - depth * (0.5f - 0.5f * sL));
                }
                else
                {
                    const float m = 1.f - depth * (0.5f + 0.5f * sL);
                    oL = inL * m;
                    oR = inR * m;
                }
                break;
            }
            case Digital:
            case Tape:
            {
                const float seconds = delayTimeSeconds (type, k[0], k[4], tempo);
                const float target = clampf ((float) (seconds * sr), 2.f, (float) s.bufL.size() - 6.f);
                s.dSm += (target - s.dSm) * 0.0018f;
                const float rate = type == Tape ? 0.45f : 0.25f;
                s.lfo += 2.f * kPi * rate / srF;
                s.lfo2 += 2.f * kPi * (type == Tape ? 5.5f : 0.15f) / srF;
                float mod = std::sin (s.lfo);
                if (type == Tape)
                    mod = mod * 0.75f + std::sin (s.lfo2) * 0.25f;
                const float modSamp = mod * clampf (k[3], 0.f, 1.f) * (type == Tape ? 0.012f : 0.004f) * srF;
                const float d = clampf (s.dSm + modSamp, 2.f, (float) s.bufL.size() - 6.f);
                float repL = readDelay (s.bufL, s.w, d);
                float repR = readDelay (s.bufR, s.w, d);
                if (type == Tape)
                {
                    repL = s.op[8].lowpass (repL);
                    repR = s.op[9].lowpass (repR);
                }
                const bool hold = k[5] >= 0.5f;
                const float fb = hold ? 1.f : clampf (k[1], 0.f, 1.f) * 1.18f;
                float recL = repL * fb;
                float recR = repR * fb;
                if (std::fabs (recL) > 0.9f)
                    recL = std::tanh (recL);
                if (std::fabs (recR) > 0.9f)
                    recR = std::tanh (recR);
                if (! hold)
                {
                    recL += inL;
                    recR += inR;
                }
                writeBuf (s, recL, recR);
                wetFilter (s, 0.55f, repL, repR);
                const float mix = clampf (k[2], 0.f, 1.f);
                oL = inL * (1.f - mix) + repL * mix;
                oR = inR * (1.f - mix) + repR * mix;
                break;
            }
            case ReverseRoom:
            case GatedReverse:
            case Bloom:
            case DarkVast:
            case SoftFocus:
            {
                const int preN = (int) std::lround (displayFromNorm (type, 2, k[2]) * 0.001 * sr);
                writePre (s, inL, inR);
                const float pdL = readDelay (s.preL, s.preW, (float) std::max (1, preN));
                const float pdR = readDelay (s.preR, s.preW, (float) std::max (1, preN));
                float tL = 0.f;
                float tR = 0.f;
                fdn (s, type, k, pdL, pdR, tL, tR);
                float wL = tL;
                float wR = tR;
                if (type == SoftFocus)
                {
                    s.lfo2 += 2.f * kPi * 0.35f / srF;
                    const float depth = 0.002f + k[4] * 0.006f;
                    const float d = (0.012f + depth * std::sin (s.lfo2)) * srF;
                    writeBuf (s, tL, tR);
                    wL = tL * 0.62f + readDelay (s.bufL, s.w, d) * 0.55f;
                    wR = tR * 0.62f + readDelay (s.bufR, s.w, d * 1.07f + 7.f) * 0.55f;
                }
                else if (isReverseType (type))
                {
                    const int G = std::max (32, reverseSamples (type, k, sr));
                    reverseGrain (s, type, G, tL, tR, wL, wR);
                }
                wetFilter (s, k[7], wL, wR);
                widthOf (k[6], wL, wR);
                const float mix = clampf (k[5], 0.f, 1.f);
                if (isReverseType (type))
                {
                    const int G = std::max (32, reverseSamples (type, k, sr));
                    const float dryL = readDelay (s.preL, s.preW, (float) std::min ((int) s.preL.size() - 2, 2 * G));
                    const float dryR = readDelay (s.preR, s.preW, (float) std::min ((int) s.preR.size() - 2, 2 * G));
                    oL = dryL * (1.f - mix) + wL * mix;
                    oR = dryR * (1.f - mix) + wR * mix;
                }
                else
                {
                    oL = inL * (1.f - mix) + wL * mix;
                    oR = inR * (1.f - mix) + wR * mix;
                }
                break;
            }
            case Stack:
            case Combo:
            {
                float wL = inL;
                float wR = inR;
                shapeDrive (s, type, k, wL, wR);
                auto shelf = [&] (float x, int ch, float db, float hz, bool low)
                {
                    OnePole& p = s.op[ch];
                    p.setLowpass (srF, hz);
                    const float lp = p.lowpass (x);
                    const float g = dbToGain (db);
                    return low ? lp * g + (x - lp) : (x - lp) * g + lp;
                };
                if (type == Stack)
                {
                    wL = shelf (wL, 0, displayFromNorm (Stack, 1, k[1]), 140.f, true);
                    wR = shelf (wR, 1, displayFromNorm (Stack, 1, k[1]), 140.f, true);
                    wL = s.bq[10].process (wL);
                    wR = s.bq[11].process (wR);
                    wL = s.bq[0].process (wL);
                    wR = s.bq[1].process (wR);
                    wL = shelf (wL, 2, displayFromNorm (Stack, 3, k[3]), 2200.f, false);
                    wR = shelf (wR, 3, displayFromNorm (Stack, 3, k[3]), 2200.f, false);
                    wL = shelf (wL, 4, displayFromNorm (Stack, 4, k[4]), 4200.f, false);
                    wR = shelf (wR, 5, displayFromNorm (Stack, 4, k[4]), 4200.f, false);
                }
                else
                {
                    wL = shelf (wL, 0, displayFromNorm (Combo, 1, k[1]), 140.f, true);
                    wR = shelf (wR, 1, displayFromNorm (Combo, 1, k[1]), 140.f, true);
                    wL = shelf (wL, 2, displayFromNorm (Combo, 2, k[2]), 2500.f, false);
                    wR = shelf (wR, 3, displayFromNorm (Combo, 2, k[2]), 2500.f, false);
                }
                wL = s.bq[6].process (wL);
                wR = s.bq[7].process (wR);
                wL = s.bq[8].process (wL);
                wR = s.bq[9].process (wR);
                wL = s.bq[2].process (wL);
                wR = s.bq[3].process (wR);
                wL = s.bq[4].process (wL);
                wR = s.bq[5].process (wR);
                const float master = dbToGain (displayFromNorm (type, type == Stack ? 5 : 4, type == Stack ? k[5] : k[4]));
                if (type == Stack)
                {
                    // The cab low-pass is the last tone stage. A hard clip here
                    // would put the fizz back, so only catch peaks past full scale.
                    auto keep = [] (float x)
                    {
                        const float ax = std::fabs (x);
                        if (ax <= 1.05f)
                            return x;
                        const float sign = x < 0.f ? -1.f : 1.f;
                        return sign * (1.05f + 0.08f * std::tanh ((ax - 1.05f) / 0.08f));
                    };
                    oL = keep (wL) * master;
                    oR = keep (wR) * master;
                }
                else
                {
                    oL = std::tanh (wL * 1.15f) * master;
                    oR = std::tanh (wR * 1.15f) * master;
                }
                break;
            }
            case Graphic:
            {
                float wL = inL;
                float wR = inR;
                for (int i = 0; i < 7; ++i)
                {
                    wL = s.bq[i].process (wL);
                    wR = s.bq[i + 7].process (wR);
                }
                const float lvl = dbToGain (displayFromNorm (Graphic, 7, k[7]));
                oL = wL * lvl;
                oR = wR * lvl;
                break;
            }
            default:
                break;
        }
        if (! std::isfinite (oL))
            oL = 0.f;
        if (! std::isfinite (oR))
            oR = 0.f;
        oL = clampf (oL, -4.f, 4.f);
        oR = clampf (oR, -4.f, 4.f);
    }

    void alignIn (Slot& s, float& l, float& r, int delay)
    {
        if (s.alL.empty())
            return;
        const int n = (int) s.alL.size();
        s.alL[(size_t) s.alW] = l;
        s.alR[(size_t) s.alW] = r;
        delay = std::max (0, std::min (n - 1, delay));
        const int i = wrapi (s.alW - delay, n);
        l = s.alL[(size_t) i];
        r = s.alR[(size_t) i];
        if (++s.alW >= n)
            s.alW = 0;
    }

    void runSlot (int index, float& l, float& r)
    {
        const int type = typeOf (applied.slot[index]);
        if (type == Empty)
            return;
        auto& s = slot[index];
        float wL = 0.f;
        float wR = 0.f;
        render (s, type, l, r, wL, wR);
        const int lat = slotLatency (s, type);
        float dL = l;
        float dR = r;
        alignIn (s, dL, dR, lat);
        const float g = clampf (s.engaged, 0.f, 1.f);
        l = dL * (1.f - g) + wL * g;
        r = dR * (1.f - g) + wR * g;
    }

    void runList (const int* idx, int n, float& l, float& r)
    {
        for (int i = 0; i < n; ++i)
            runSlot (idx[i], l, r);
    }

    static float softLimit (float x, float ceil)
    {
        const float ax = std::fabs (x);
        const float knee = ceil * 0.72f;
        if (ax <= knee)
            return x;
        const float sign = x < 0.f ? -1.f : 1.f;
        const float over = (ax - knee) / std::max (1.0e-4f, ceil - knee);
        const float y = knee + (ceil - knee) * std::tanh (over);
        return sign * std::min (y, ceil);
    }
};

Engine::Engine() : impl (std::make_unique<Impl>()) {}
Engine::~Engine() = default;

void Engine::prepare (double sampleRate, int)
{
    impl->sr = sampleRate < 1.0 ? 44100.0 : sampleRate;
    impl->prepareSlots();
    impl->commit();
    impl->syncKnobs (true);
    impl->dip = 1.f;
    impl->dipDir = 0;
    impl->updateCoeffs();
    impl->refreshLatency();
    impl->ready = true;
}

void Engine::reset()
{
    if (impl == nullptr)
        return;
    for (auto& s : impl->slot)
        impl->zeroSlotAudio (s);
    impl->compA.reset();
    impl->compB.reset();
    impl->dip = 1.f;
    impl->dipDir = 0;
}

void Engine::setState (const EngineState& state)
{
    impl->desired = state;
}

void Engine::setTempo (float bpm)
{
    impl->tempo = clampf (bpm, 20.f, 400.f);
}

void Engine::snap()
{
    impl->commit();
    impl->syncKnobs (true);
    impl->dip = 1.f;
    impl->dipDir = 0;
    impl->updateCoeffs();
    impl->refreshLatency();
}

int Engine::latencySamples() const
{
    return impl->ready ? impl->latency : 0;
}

float Engine::meterInput() const
{
    return impl->meterIn.load();
}

float Engine::meterOutput() const
{
    return impl->meterOut.load();
}

void Engine::process (float** channels, int numChannels, int numSamples)
{
    if (channels == nullptr || numChannels <= 0 || numSamples <= 0)
        return;
    if (! impl->ready)
    {
        for (int c = 0; c < numChannels; ++c)
            if (channels[c] != nullptr)
                std::fill (channels[c], channels[c] + numSamples, 0.f);
        return;
    }

    auto& e = *impl;
    const float dipStep = 1.f / (float) std::max (1.0, 0.012 * e.sr);
    float peakIn = 0.f;
    float peakOut = 0.f;
    e.updateCoeffs();

    for (int n = 0; n < numSamples; ++n)
    {
        if (e.dipDir == 0 && e.topoDiffers())
            e.dipDir = -1;
        if (e.dipDir < 0)
        {
            e.dip -= dipStep;
            if (e.dip <= 0.f)
            {
                e.dip = 0.f;
                e.commit();
                e.dipDir = 1;
            }
        }
        else if (e.dipDir > 0)
        {
            if (e.topoDiffers())
                e.dipDir = -1;
            else
            {
                e.dip += dipStep;
                if (e.dip >= 1.f)
                {
                    e.dip = 1.f;
                    e.dipDir = 0;
                }
            }
        }

        e.syncKnobs (false);
        float l = channels[0] != nullptr ? channels[0][n] : 0.f;
        float r = numChannels > 1 && channels[1] != nullptr ? channels[1][n] : l;
        if (! std::isfinite (l))
            l = 0.f;
        if (! std::isfinite (r))
            r = 0.f;
        peakIn = std::max (peakIn, std::max (std::fabs (l), std::fabs (r)));
        l *= e.inSm;
        r *= e.inSm;

        e.runList (e.order.series, e.order.nSeries, l, r);
        if (e.order.nA > 0 || e.order.nB > 0)
        {
            float aL = l;
            float aR = r;
            float bL = l;
            float bR = r;
            e.runList (e.order.pathA, e.order.nA, aL, aR);
            e.runList (e.order.pathB, e.order.nB, bL, bR);
            const int latA = e.listLatency (e.order.pathA, e.order.nA);
            const int latB = e.listLatency (e.order.pathB, e.order.nB);
            const int m = std::max (latA, latB);
            e.compA.run (aL, aR, m - latA);
            e.compB.run (bL, bR, m - latB);
            if (e.order.nA == 0)
            {
                l = bL;
                r = bR;
            }
            else if (e.order.nB == 0)
            {
                l = aL;
                r = aR;
            }
            else
            {
                const float mix = clampf (e.mixSm, 0.f, 1.f);
                l = aL * (1.f - mix) + bL * mix;
                r = aR * (1.f - mix) + bR * mix;
            }
        }

        e.runList (e.order.post, e.order.nPost, l, r);

        const float w = clampf (e.widthSm / 100.f, 0.f, 2.f);
        const float mid = 0.5f * (l + r);
        const float side = 0.5f * (l - r) * w;
        l = (mid + side) * e.outSm;
        r = (mid - side) * e.outSm;
        const float ceil = e.desired.limit >= 0.5f ? 0.89f : 0.98f;
        l = Impl::softLimit (l, ceil);
        r = Impl::softLimit (r, ceil);
        l *= clampf (e.dip, 0.f, 1.f);
        r *= clampf (e.dip, 0.f, 1.f);
        if (! std::isfinite (l))
            l = 0.f;
        if (! std::isfinite (r))
            r = 0.f;
        if (channels[0] != nullptr)
            channels[0][n] = l;
        if (numChannels > 1 && channels[1] != nullptr)
            channels[1][n] = r;
        peakOut = std::max (peakOut, std::max (std::fabs (l), std::fabs (r)));
    }

    e.refreshLatency();
    e.meterIn.store (peakIn);
    e.meterOut.store (peakOut);
}

} // namespace gb
