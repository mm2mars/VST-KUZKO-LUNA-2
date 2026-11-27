#pragma once
#include <cmath>

namespace kuzko
{
// Biquad RBJ (forme transposée II), 12 dB/oct. Coefficients recalculés sans allocation.
struct Biquad
{
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
    float z1 = 0.0f, z2 = 0.0f;

    void reset() { z1 = z2 = 0.0f; }

    void setLowPass (double sampleRate, double freq, double q)
    {
        const double w0 = 2.0 * 3.14159265358979323846 * clampFreq (freq, sampleRate) / sampleRate;
        const double c = std::cos (w0), s = std::sin (w0), alpha = s / (2.0 * q);
        set ((1.0 - c) * 0.5, 1.0 - c, (1.0 - c) * 0.5, 1.0 + alpha, -2.0 * c, 1.0 - alpha);
    }

    void setHighPass (double sampleRate, double freq, double q)
    {
        const double w0 = 2.0 * 3.14159265358979323846 * clampFreq (freq, sampleRate) / sampleRate;
        const double c = std::cos (w0), s = std::sin (w0), alpha = s / (2.0 * q);
        set ((1.0 + c) * 0.5, -(1.0 + c), (1.0 + c) * 0.5, 1.0 + alpha, -2.0 * c, 1.0 - alpha);
    }

    float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

private:
    static double clampFreq (double f, double sr)
    {
        return f < 10.0 ? 10.0 : (f > 0.45 * sr ? 0.45 * sr : f);
    }

    void set (double nb0, double nb1, double nb2, double a0, double na1, double na2)
    {
        b0 = (float) (nb0 / a0);
        b1 = (float) (nb1 / a0);
        b2 = (float) (nb2 / a0);
        a1 = (float) (na1 / a0);
        a2 = (float) (na2 / a0);
    }
};
} // namespace kuzko
