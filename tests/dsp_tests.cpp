// Tests DSP sans JUCE : g++ -std=c++17 -O2 -ISource tests/dsp_tests.cpp -o dsp_tests && ./dsp_tests
#include <cmath>
#include <cstdio>
#include <random>
#include <vector>
#include "dsp/LunaEngine.h"

static int fails = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++fails; std::printf("  FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static const double SR = 48000.0;
static const double PI = 3.14159265358979323846;

static double rms (const std::vector<float>& v, size_t a, size_t b)
{
    double s = 0; for (size_t i = a; i < b; ++i) s += (double) v[i] * v[i];
    return std::sqrt (s / (double) (b - a));
}

static double estimateFreq (const std::vector<float>& v, size_t a, size_t b)
{
    int crossings = 0;
    for (size_t i = a + 1; i < b; ++i) if (v[i - 1] < 0 && v[i] >= 0) ++crossings;
    return crossings / ((double) (b - a) / SR);
}

static void testPitchShifter()
{
    std::printf ("pitch shifter\n");
    for (float ratio : { 0.5f, 2.0f })
    {
        kuzko::PitchShifter ps; ps.prepare (SR, 60.0);
        std::vector<float> out;
        for (int i = 0; i < 48000; ++i)
            out.push_back (ps.process (0.5f * (float) std::sin (2 * PI * 440.0 * i / SR), ratio));
        const double f = estimateFreq (out, 12000, 48000);
        std::printf ("  ratio %.1f -> %.1f Hz (attendu %.1f)\n", ratio, f, 440.0 * ratio);
        CHECK (std::abs (f - 440.0 * ratio) < 0.04 * 440.0 * ratio, "fréquence hors tolérance");
    }
}

static void testDelay()
{
    std::printf ("ping-pong delay\n");
    kuzko::PingPongDelay d; d.prepare (SR, 6.0);
    const int delaySmp = 12000;
    std::vector<float> L, R;
    for (int i = 0; i < 60000; ++i)
    {
        float oL, oR;
        const float in = (i == 0) ? 1.0f : 0.0f;
        d.process (in, in, (float) delaySmp, 0.6f, oL, oR);
        L.push_back (oL); R.push_back (oR);
    }
    auto peak = [] (const std::vector<float>& v, int c)
    {
        int best = c - 40; float m = 0;
        for (int i = c - 40; i < c + 40; ++i) if (std::abs (v[i]) > m) { m = std::abs (v[i]); best = i; }
        return std::pair<int, float> (best, m);
    };
    auto e1 = peak (L, delaySmp), e2 = peak (R, 2 * delaySmp), e3 = peak (L, 3 * delaySmp);
    std::printf ("  écho1 L @%d (%.2f), écho2 R @%d (%.2f), écho3 L @%d (%.2f)\n",
                 e1.first, e1.second, e2.first, e2.second, e3.first, e3.second);
    CHECK (e1.second > 0.3f && e2.second > 0.05f && e3.second > 0.02f, "échos manquants");
    CHECK (std::abs (e2.first - 2 * delaySmp) < 40, "écho 2 mal placé");
    CHECK (peak (R, delaySmp).second < 0.05f, "écho 1 ne doit pas être à droite");
}

static void testReverbDecayAndLevel()
{
    std::printf ("reverb\n");
    for (float rt : { 2.0f, 8.0f, 20.0f })
    {
        kuzko::CloudReverb rv; rv.prepare (SR);
        rv.setDecaySeconds (rt); rv.setDampingHz (9000.0f);
        std::mt19937 rng (1); std::normal_distribution<float> nd (0.0f, 0.1f);
        std::vector<float> in, out;
        const int total = (int) (SR * (rt * 1.6 + 6));
        for (int i = 0; i < total; ++i)
        {
            float oL, oR;
            const float x = i < (int) (SR * 6) ? nd (rng) : 0.0f;
            rv.process (x, x, oL, oR);
            in.push_back (x); out.push_back (oL);
        }
        const double ratio = rms (out, (size_t) (SR * 3), (size_t) (SR * 6)) / rms (in, (size_t) (SR * 3), (size_t) (SR * 6));
        // mesure du decay : -20 dB de niveau entre deux fenêtres après l'arrêt de l'entrée
        const size_t t0 = (size_t) (SR * 6);
        const double r0 = rms (out, t0, t0 + 4800);
        double tMinus30 = -1;
        for (size_t t = t0; t + 4800 < out.size(); t += 4800)
            if (rms (out, t, t + 4800) < r0 * 0.0316) { tMinus30 = (double) (t - t0) / SR; break; }
        std::printf ("  RT60 cible %.0f s : gain RMS entrée->sortie %.2f, -30 dB atteint à %.2f s (soit RT60 ~ %.1f s)\n",
                     rt, ratio, tMinus30, tMinus30 * 2);
        for (float v : out) if (!std::isfinite (v)) { CHECK (false, "NaN/inf"); break; }
        CHECK (ratio > 0.15 && ratio < 1.5, "niveau reverb hors plage (%.2f)", ratio);
        CHECK (tMinus30 > 0 && tMinus30 * 2 > rt * 0.5 && tMinus30 * 2 < rt * 1.3, "decay mesuré incohérent");
    }
}

static void testEngine()
{
    std::printf ("moteur complet\n");
    // silence -> silence
    {
        kuzko::LunaEngine e; e.prepare (SR);
        kuzko::LunaParams p; e.setParams (p);
        std::vector<float> L (48000, 0.0f), R (48000, 0.0f);
        e.process (L.data(), R.data(), 48000);
        CHECK (rms (L, 0, 48000) < 1e-6, "du bruit sort du silence");
    }
    // stabilité worst case : tout au max, burst puis 40 s de silence
    {
        kuzko::LunaEngine e; e.prepare (SR);
        kuzko::LunaParams p; p.feedback01 = 0.9f; p.decaySec = 20.0f; p.shimmer01 = 1.0f;
        p.delaySec = 0.25f; p.mix01 = 1.0f; p.duckDb = 0.0f; p.semitones = -12.0f; p.distance01 = 0.0f;
        e.setParams (p);
        std::mt19937 rng (2); std::normal_distribution<float> nd (0.0f, 0.3f);
        std::vector<float> L, R;
        for (int i = 0; i < 48000; ++i) { L.push_back (nd (rng)); R.push_back (nd (rng)); }
        for (int i = 0; i < 48000 * 40; ++i) { L.push_back (0.0f); R.push_back (0.0f); }
        for (size_t s = 0; s < L.size(); s += 512)
            e.process (L.data() + s, R.data() + s, (int) std::min<size_t> (512, L.size() - s));
        float mx = 0; bool finite = true;
        for (float v : L) { mx = std::max (mx, std::abs (v)); finite &= std::isfinite (v); }
        const double tailEarly = rms (L, 48000 * 3, 48000 * 6), tailLate = rms (L, 48000 * 36, 48000 * 41);
        std::printf ("  pire cas : crête %.2f, RMS 3-6 s %.4f, RMS 36-41 s %.5f\n", mx, tailEarly, tailLate);
        CHECK (finite && mx < 6.0f, "instable");
        CHECK (tailLate < tailEarly, "la queue ne décroît pas");
    }
    // ducking : entrée forte constante, wet plus faible avec ducking
    {
        auto run = [] (float duckDb)
        {
            kuzko::LunaEngine e; e.prepare (SR);
            kuzko::LunaParams p; p.mix01 = 1.0f; p.duckDb = duckDb; p.decaySec = 4.0f; p.feedback01 = 0.4f;
            e.setParams (p);
            std::vector<float> L (48000 * 3), R;
            for (size_t i = 0; i < L.size(); ++i) L[i] = 0.4f * (float) std::sin (2 * PI * 300.0 * i / SR);
            R = L;
            for (size_t s = 0; s < L.size(); s += 512)
                e.process (L.data() + s, R.data() + s, (int) std::min<size_t> (512, L.size() - s));
            return rms (L, 48000 * 2, 48000 * 3);
        };
        const double off = run (0.0f), on = run (24.0f);
        std::printf ("  ducking : wet RMS %.4f sans, %.4f avec 24 dB\n", off, on);
        CHECK (on < off * 0.3, "le ducking n'atténue pas assez");
    }
    // changement de tempo brutal : pas de discontinuité
    {
        kuzko::LunaEngine e; e.prepare (SR);
        kuzko::LunaParams p; p.mix01 = 1.0f; p.delaySec = 0.25f; p.feedback01 = 0.5f; p.decaySec = 4.0f;
        p.duckDb = 0.0f; p.semitones = 0.0f;
        e.setParams (p);
        std::vector<float> L (48000 * 4), R;
        for (size_t i = 0; i < L.size(); ++i) L[i] = 0.3f * (float) std::sin (2 * PI * 220.0 * i / SR);
        R = L;
        for (size_t s = 0; s < L.size(); s += 512)
        {
            if (s == 48000 * 2 / 512 * 512) { p.delaySec = 0.5f; p.decaySec = 12.0f; e.setParams (p); }
            e.process (L.data() + s, R.data() + s, (int) std::min<size_t> (512, L.size() - s));
        }
        double maxBefore = 0, maxAfter = 0;
        for (size_t i = 48000; i < 48000 * 2 - 1000; ++i) maxBefore = std::max (maxBefore, (double) std::abs (L[i] - L[i - 1]));
        for (size_t i = 48000 * 2 + 1; i < 48000 * 4; ++i) maxAfter = std::max (maxAfter, (double) std::abs (L[i] - L[i - 1]));
        std::printf ("  tempo : saut max avant %.4f, après %.4f\n", maxBefore, maxAfter);
        CHECK (maxAfter < maxBefore * 2.0 + 0.02, "discontinuité lors du changement de tempo");
    }
}

int main()
{
    testPitchShifter();
    testDelay();
    testReverbDecayAndLevel();
    testEngine();
    std::printf (fails == 0 ? "\nTOUS LES TESTS OK\n" : "\n%d ECHEC(S)\n", fails);
    return fails == 0 ? 0 : 1;
}
