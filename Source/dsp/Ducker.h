#pragma once
#include <algorithm>
#include <cmath>

namespace kuzko
{
// Détecteur d'enveloppe sur l'entrée sèche -> gain à appliquer à la queue (wet).
// Attaque rapide, release lent et fluide.
class Ducker
{
public:
    void prepare (double sampleRate)
    {
        atk = (float) std::exp (-1.0 / (0.008 * sampleRate));
        rel = (float) std::exp (-1.0 / (0.450 * sampleRate));
        env = 0.0f;
    }

    void reset() { env = 0.0f; }

    // level = crête de l'entrée (linéaire), depthDb = réduction max en dB
    float process (float level, float depthDb)
    {
        const float c = level > env ? atk : rel;
        env = level + c * (env - level);
        const float envDb = 20.0f * std::log10 (env + 1.0e-9f);
        const float over = std::clamp ((envDb - thresholdDb) / 18.0f, 0.0f, 1.0f);
        return std::exp (-over * depthDb * 0.115129f);
    }

private:
    static constexpr float thresholdDb = -42.0f;
    float atk = 0.0f, rel = 0.0f, env = 0.0f;
};
} // namespace kuzko
