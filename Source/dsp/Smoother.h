#pragma once
#include <cmath>

namespace kuzko
{
// Lissage exponentiel (un pôle) : pas de saut, pas de clic, aucune allocation.
struct Smoother
{
    float current = 0.0f;
    float target  = 0.0f;
    float coef    = 0.0f;

    void prepare (double sampleRate, double timeConstantSeconds)
    {
        coef = (float) std::exp (-1.0 / (timeConstantSeconds * sampleRate));
    }

    void snap (float v)      { current = target = v; }
    void setTarget (float v) { target = v; }

    float next()
    {
        current = target + (current - target) * coef;
        if (std::abs (current - target) < 1.0e-7f)
            current = target;
        return current;
    }
};
} // namespace kuzko
