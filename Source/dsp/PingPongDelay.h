#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace kuzko
{
// Delay stéréo ping-pong "tape" : feedback filtré (HP + LP) et soft-clippé (tanh)
// -> pas d'emballement même à feedback élevé. Léger wow de bande.
class PingPongDelay
{
public:
    void prepare (double sampleRate, double maxSeconds)
    {
        sr = sampleRate;
        int size = 1;
        while (size < (int) (sampleRate * maxSeconds) + 8)
            size <<= 1;
        bufL.assign ((size_t) size, 0.0f);
        bufR.assign ((size_t) size, 0.0f);
        mask = size - 1;
        maxDelay = (float) (size - 4);

        lpCoef = 1.0f - (float) std::exp (-2.0 * kPi * 4500.0 / sampleRate);
        hpCoef = 1.0f - (float) std::exp (-2.0 * kPi * 180.0 / sampleRate);
        wowInc = (float) (2.0 * kPi * 0.45 / sampleRate);
        wowDepth = (float) (0.0003 * sampleRate);
        reset();
    }

    void reset()
    {
        std::fill (bufL.begin(), bufL.end(), 0.0f);
        std::fill (bufR.begin(), bufR.end(), 0.0f);
        wp = 0;
        wowPhase = 0.0f;
        lpA = hpA = lpB = hpB = 0.0f;
    }

    void process (float inL, float inR, float delaySamples, float feedback,
                  float& outL, float& outR)
    {
        wowPhase += wowInc;
        if (wowPhase > 2.0f * (float) kPi)
            wowPhase -= 2.0f * (float) kPi;

        const float d = std::clamp (delaySamples + wowDepth * std::sin (wowPhase), 2.0f, maxDelay);
        const float dL = read (bufL, d);
        const float dR = read (bufR, d);

        // L -> R -> L : chaque aller-retour est atténué par `feedback`
        const float fbToL = filter (dR, lpA, hpA);
        const float fbToR = filter (dL, lpB, hpB);

        const float in = 0.5f * (inL + inR);
        bufL[(size_t) wp] = std::tanh (in + feedback * fbToL);
        bufR[(size_t) wp] = std::tanh (feedback * fbToR);
        wp = (wp + 1) & mask;

        outL = dL;
        outR = dR;
    }

private:
    static constexpr double kPi = 3.14159265358979323846;

    float read (const std::vector<float>& buf, float d) const
    {
        const float pos = (float) wp - d;
        const int i0 = (int) std::floor (pos);
        const float frac = pos - (float) i0;
        const float a = buf[(size_t) (i0 & mask)];
        const float b = buf[(size_t) ((i0 + 1) & mask)];
        return a + frac * (b - a);
    }

    float filter (float x, float& lp, float& hp) const
    {
        lp += lpCoef * (x - lp);
        float y = lp;
        hp += hpCoef * (y - hp);
        return y - hp;
    }

    std::vector<float> bufL, bufR;
    int mask = 0, wp = 0;
    double sr = 48000.0;
    float maxDelay = 1.0f;
    float lpCoef = 0.0f, hpCoef = 0.0f;
    float wowPhase = 0.0f, wowInc = 0.0f, wowDepth = 0.0f;
    float lpA = 0.0f, hpA = 0.0f, lpB = 0.0f, hpB = 0.0f;
};
} // namespace kuzko
