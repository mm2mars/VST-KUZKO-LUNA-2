#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace kuzko
{
// Pitch shifter à deux grains (ligne à retard à phase glissante, fondu sin²).
// Alloue uniquement dans prepare().
class PitchShifter
{
public:
    void prepare (double sampleRate, double windowMs)
    {
        window = (float) (sampleRate * windowMs * 0.001);
        int size = 1;
        while (size < (int) window * 2 + 8)
            size <<= 1;
        buffer.assign ((size_t) size, 0.0f);
        mask = size - 1;
        writePos = 0;
        phase = 0.0f;
    }

    void reset()
    {
        std::fill (buffer.begin(), buffer.end(), 0.0f);
        writePos = 0;
        phase = 0.0f;
    }

    // ratio < 1 : plus grave, ratio > 1 : plus aigu
    float process (float x, float ratio)
    {
        buffer[(size_t) writePos] = x;

        phase += (1.0f - ratio) / window;
        phase -= std::floor (phase);

        float p2 = phase + 0.5f;
        if (p2 >= 1.0f)
            p2 -= 1.0f;

        const float s1 = std::sin (kPi * phase);
        const float s2 = std::sin (kPi * p2);
        const float y = s1 * s1 * readDelayed (phase * window)
                      + s2 * s2 * readDelayed (p2 * window);

        writePos = (writePos + 1) & mask;
        return y;
    }

private:
    static constexpr float kPi = 3.14159265358979f;

    float readDelayed (float delaySamples) const
    {
        const float pos = (float) writePos - delaySamples;
        const int i0 = (int) std::floor (pos);
        const float frac = pos - (float) i0;
        const float a = buffer[(size_t) (i0 & mask)];
        const float b = buffer[(size_t) ((i0 + 1) & mask)];
        return a + frac * (b - a);
    }

    std::vector<float> buffer;
    int mask = 0, writePos = 0;
    float window = 1.0f, phase = 0.0f;
};
} // namespace kuzko
