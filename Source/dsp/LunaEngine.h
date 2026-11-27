#pragma once
#include <algorithm>
#include <cmath>
#include "Smoother.h"
#include "Biquad.h"
#include "PitchShifter.h"
#include "PingPongDelay.h"
#include "CloudReverb.h"
#include "Ducker.h"

namespace kuzko
{
struct LunaParams
{
    float distance01 = 0.5f;   // 0..1  -> HPF 150..400 Hz, LPF 8..3 kHz, damping reverb
    float semitones  = -0.5f;  // -12..0
    float delaySec   = 0.3f;   // temps de delay déjà calculé (sync BPM ou manuel)
    float feedback01 = 0.45f;  // 0..0.9
    float decaySec   = 8.0f;   // decay reverb déjà calculé (sync BPM ou manuel)
    float shimmer01  = 0.4f;   // 0..1
    float duckDb     = 8.0f;   // réduction max de la queue, en dB
    float mix01      = 0.5f;   // 0..1
};

// Moteur complet : filtre -> pitch -> delay ping-pong -> reverb cloud/shimmer -> ducking -> mix.
// Aucune allocation hors prepare().
class LunaEngine
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (int c = 0; c < 2; ++c)
        {
            hp[c].reset(); lp1[c].reset(); lp2[c].reset();
            shift[c].prepare (sr, 60.0);
            shimmerShift[c].prepare (sr, 80.0);
            shimFeed[c] = 0.0f;
        }
        delay.prepare (sr, 6.0);
        reverb.prepare (sr);
        ducker.prepare (sr);

        distSm.prepare (sr, 0.05);
        pitchSm.prepare (sr, 0.05);
        delaySm.prepare (sr, 0.15);   // changement de BPM : glissement doux, sans saut
        fbSm.prepare (sr, 0.03);
        decaySm.prepare (sr, 0.5);    // idem pour le decay de la reverb
        shimSm.prepare (sr, 0.03);
        duckSm.prepare (sr, 0.03);
        mixSm.prepare (sr, 0.03);

        driftInc = (float) (2.0 * kPi * 0.23 / sr);
        driftPhase = 0.0f;
        counter = 0;
        snapPending = true;
    }

    void setParams (const LunaParams& p)
    {
        set (distSm,  p.distance01);
        set (pitchSm, p.semitones);
        set (delaySm, p.delaySec);
        set (fbSm,    p.feedback01);
        set (decaySm, p.decaySec);
        set (shimSm,  p.shimmer01);
        set (duckSm,  p.duckDb);
        set (mixSm,   p.mix01);
        snapPending = false;
    }

    void process (float* L, float* R, int numSamples)
    {
        const float fs = (float) sr;

        for (int i = 0; i < numSamples; ++i)
        {
            const float dryL = L[i], dryR = R[i];

            const float dist     = distSm.next();
            const float semis    = pitchSm.next();
            const float delaySmp = delaySm.next() * fs;
            const float feedback = fbSm.next();
            const float decay    = decaySm.next();
            const float shimAmt  = shimSm.next();
            const float duckDb   = duckSm.next();
            const float mix      = mixSm.next();

            if ((counter++ & 15u) == 0u)
                updateSlow (dist, decay);

            // 1. Bandpass vocal (HPF 12 dB/oct + LPF 24 dB/oct)
            float xl = lp2[0].process (lp1[0].process (hp[0].process (dryL)));
            float xr = lp2[1].process (lp1[1].process (hp[1].process (dryR)));

            // 2. Pitch / formant drift (dérive LFO +-8 cents, décorrélée G/D)
            driftPhase += driftInc;
            if (driftPhase > 2.0f * (float) kPi)
                driftPhase -= 2.0f * (float) kPi;
            const float ratioL = std::pow (2.0f, (semis + 0.08f * std::sin (driftPhase)) / 12.0f);
            const float ratioR = std::pow (2.0f, (semis + 0.08f * std::sin (driftPhase + 1.9f)) / 12.0f);
            const float blend = std::min (1.0f, std::abs (semis) * 2.0f); // 0 st = étage transparent
            xl += blend * (shift[0].process (xl, ratioL) - xl);
            xr += blend * (shift[1].process (xr, ratioR) - xr);

            // 3. Delay ping-pong
            float tapL, tapR;
            delay.process (xl, xr, delaySmp, feedback, tapL, tapR);

            // 4. Reverb cloud + shimmer (octave supérieure réinjectée)
            float rL, rR;
            reverb.process (0.7f * xl + 0.7f * tapL + shimFeed[0],
                            0.7f * xr + 0.7f * tapR + shimFeed[1], rL, rR);
            shimFeed[0] = std::tanh (shimmerShift[0].process (rL, 2.0f)) * shimAmt * kShimmerMax;
            shimFeed[1] = std::tanh (shimmerShift[1].process (rR, 2.0f)) * shimAmt * kShimmerMax;

            // 5. Ducking piloté par l'entrée sèche
            const float duck = ducker.process (std::max (std::abs (dryL), std::abs (dryR)), duckDb);
            const float wetL = (0.8f * tapL + rL) * duck;
            const float wetR = (0.8f * tapR + rR) * duck;

            // 6. Dry/Wet (loi à puissance constante)
            const float dryG = std::cos (mix * 1.5707963f);
            const float wetG = std::sin (mix * 1.5707963f);
            L[i] = dryL * dryG + wetL * wetG;
            R[i] = dryR * dryG + wetR * wetG;
        }
    }

private:
    static constexpr double kPi = 3.14159265358979323846;
    static constexpr float kShimmerMax = 0.12f; // gain de boucle shimmer max (garde la boucle < 1)

    void set (Smoother& s, float v)
    {
        s.setTarget (v);
        if (snapPending)
            s.snap (v);
    }

    void updateSlow (float dist, float decay)
    {
        const double hpHz = 150.0 + 250.0 * dist;
        const double lpHz = 8000.0 - 5000.0 * dist;
        for (int c = 0; c < 2; ++c)
        {
            hp[c].setHighPass (sr, hpHz, 0.7071);
            lp1[c].setLowPass (sr, lpHz, 0.5412);
            lp2[c].setLowPass (sr, lpHz, 1.3066);
        }
        reverb.setDecaySeconds (decay);
        reverb.setDampingHz (9000.0f - 5500.0f * dist);
    }

    double sr = 48000.0;
    Biquad hp[2], lp1[2], lp2[2];
    PitchShifter shift[2], shimmerShift[2];
    PingPongDelay delay;
    CloudReverb reverb;
    Ducker ducker;
    Smoother distSm, pitchSm, delaySm, fbSm, decaySm, shimSm, duckSm, mixSm;
    float shimFeed[2] = { 0.0f, 0.0f };
    float driftPhase = 0.0f, driftInc = 0.0f;
    unsigned counter = 0;
    bool snapPending = true;
};
} // namespace kuzko
