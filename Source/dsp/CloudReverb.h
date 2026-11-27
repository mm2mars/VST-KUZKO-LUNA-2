#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace kuzko
{
// Réverbe FDN 8 lignes (matrice de Hadamard), diffusion d'entrée par allpass,
// lignes modulées, amortissement des aigus. Decay réglable en continu (RT60).
// Alloue uniquement dans prepare().
class CloudReverb
{
public:
    static constexpr int N = 8;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        const double scale = sampleRate / 48000.0;
        static const int base[N] = { 1553, 1907, 2243, 2579, 2999, 3359, 3797, 4211 };
        static const float rate[N] = { 0.11f, 0.17f, 0.23f, 0.29f, 0.13f, 0.19f, 0.31f, 0.07f };

        meanLenSec = 0.0f;
        for (int i = 0; i < N; ++i)
        {
            Line& ln = lines[i];
            ln.len = (float) (base[i] * scale);
            ln.depth = (float) (7.0 * scale);
            int size = 1;
            while (size < (int) (ln.len + ln.depth) + 8)
                size <<= 1;
            ln.buf.assign ((size_t) size, 0.0f);
            ln.mask = size - 1;
            ln.lfoInc = (float) (2.0 * kPi * rate[i] / sampleRate);
            ln.lfoPhase = (float) i * 0.785f;
            meanLenSec += ln.len / (float) sampleRate;
        }
        meanLenSec /= (float) N;

        static const int apL[4] = { 142, 107, 379, 277 };
        static const int apR[4] = { 151, 113, 401, 263 };
        for (int i = 0; i < 4; ++i)
        {
            diffL[i].prepare ((int) (apL[i] * scale) + 1);
            diffR[i].prepare ((int) (apR[i] * scale) + 1);
        }

        setDecaySeconds (6.0f);
        setDampingHz (8000.0f);
        reset();
    }

    void reset()
    {
        for (auto& ln : lines)
        {
            std::fill (ln.buf.begin(), ln.buf.end(), 0.0f);
            ln.wp = 0;
            ln.lp = 0.0f;
        }
        for (int i = 0; i < 4; ++i)
        {
            diffL[i].reset();
            diffR[i].reset();
        }
    }

    void setDecaySeconds (float rt60)
    {
        rt60 = std::max (rt60, 0.1f);
        for (auto& ln : lines)
            ln.gain = std::pow (10.0f, -3.0f * (ln.len / (float) sr) / rt60);

        // compense l'accumulation d'énergie : niveau à peu près constant quel que soit le decay
        const float g = std::pow (10.0f, -3.0f * meanLenSec / rt60);
        inGain = inputTrim * std::sqrt (std::max (1.0f - g * g, 0.0005f));
    }

    void setDampingHz (float hz)
    {
        dampCoef = 1.0f - (float) std::exp (-2.0 * kPi * std::min (hz, 0.45f * (float) sr) / sr);
    }

    void process (float inL, float inR, float& outL, float& outR)
    {
        float dl = inL * inGain, dr = inR * inGain;
        for (int i = 0; i < 4; ++i)
        {
            dl = diffL[i].process (dl, 0.6f);
            dr = diffR[i].process (dr, 0.6f);
        }

        float s[N], m[N];
        float sumL = 0.0f, sumR = 0.0f;
        for (int i = 0; i < N; ++i)
        {
            Line& ln = lines[i];
            ln.lfoPhase += ln.lfoInc;
            if (ln.lfoPhase > 2.0f * (float) kPi)
                ln.lfoPhase -= 2.0f * (float) kPi;

            const float d = ln.len + ln.depth * std::sin (ln.lfoPhase);
            const float pos = (float) ln.wp - d;
            const int i0 = (int) std::floor (pos);
            const float frac = pos - (float) i0;
            const float a = ln.buf[(size_t) (i0 & ln.mask)];
            const float b = ln.buf[(size_t) ((i0 + 1) & ln.mask)];
            const float v = a + frac * (b - a);

            ln.lp += dampCoef * (v - ln.lp);
            s[i] = ln.lp * ln.gain;
            m[i] = s[i];

            const float sign = ((i >> 1) & 1) ? -1.0f : 1.0f;
            if (i & 1) sumR += sign * s[i];
            else       sumL += sign * s[i];
        }

        hadamard (m);

        for (int i = 0; i < N; ++i)
        {
            Line& ln = lines[i];
            ln.buf[(size_t) ln.wp] = m[i] + ((i & 1) ? dr : dl);
            ln.wp = (ln.wp + 1) & ln.mask;
        }

        outL = sumL * outScale;
        outR = sumR * outScale;
    }

private:
    static constexpr double kPi = 3.14159265358979323846;
    static constexpr float inputTrim = 1.0f;
    static constexpr float outScale = 0.5f;

    struct Line
    {
        std::vector<float> buf;
        int mask = 0, wp = 0;
        float len = 0.0f, depth = 0.0f, lp = 0.0f, gain = 0.0f;
        float lfoPhase = 0.0f, lfoInc = 0.0f;
    };

    struct Allpass
    {
        std::vector<float> buf;
        int idx = 0;

        void prepare (int length) { buf.assign ((size_t) std::max (length, 2), 0.0f); idx = 0; }
        void reset() { std::fill (buf.begin(), buf.end(), 0.0f); idx = 0; }

        float process (float x, float g)
        {
            const float z = buf[(size_t) idx];
            const float v = x - g * z;
            buf[(size_t) idx] = v;
            if (++idx >= (int) buf.size())
                idx = 0;
            return z + g * v;
        }
    };

    static void hadamard (float* x)
    {
        for (int h = 1; h < N; h <<= 1)
            for (int i = 0; i < N; i += h * 2)
                for (int j = i; j < i + h; ++j)
                {
                    const float a = x[j], b = x[j + h];
                    x[j] = a + b;
                    x[j + h] = a - b;
                }
        for (int i = 0; i < N; ++i)
            x[i] *= 0.35355339f;
    }

    Line lines[N];
    Allpass diffL[4], diffR[4];
    double sr = 48000.0;
    float meanLenSec = 0.06f;
    float dampCoef = 0.5f, inGain = 0.2f;
};
} // namespace kuzko
