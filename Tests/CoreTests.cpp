#include "../Source/Core/ClipEngine.h"
#include <cstdio>
#include <cstdlib>

using namespace ord;
static int failures = 0;
#define CHECK(c) do { if (! (c)) { std::printf ("FALLO linea %d: %s\n", __LINE__, #c); ++failures; } } while (0)

static constexpr double sr = 48000.0;

static void tone (Audio& a, double seconds, float amp)
{
    const auto n = (size_t) (seconds * sr);
    for (auto& ch : a)
        for (size_t i = 0; i < n; ++i)
            ch.push_back (amp * (float) std::sin (2.0 * 3.141592653589793 * 220.0 * (double) i / sr));
}

int main()
{
    Audio a (2);
    tone (a, 1.0, 0.5f);      // voz
    tone (a, 1.0, 0.0f);      // silencio
    tone (a, 1.0, 0.5f);      // voz
    tone (a, 0.1, 0.0f);      // pausa corta: no se corta
    tone (a, 1.0, 0.5f);
    tone (a, 0.5, 0.0005f);   // cola a ~-69 dB

    const Audio original = a;
    Envelope env;
    env.build (a, sr);
    Settings s;

    auto r = detect (env, sr, s);
    CHECK (r.size() == 2);
    if (r.size() == 2)
    {
        CHECK (std::llabs (r[0].start - (int64_t) (1.12 * sr)) < 0.01 * sr);   // 1 s + post-roll
        CHECK (std::llabs (r[0].end   - (int64_t) (1.94 * sr)) < 0.01 * sr);   // 2 s - pre-roll
        CHECK (r[1].end == numSamples (a));                                    // sin pre-roll al final
    }

    auto out = render (a, sr, r, s);
    int64_t removed = 0;
    for (auto& x : r) removed += x.length();
    CHECK (numSamples (out) == numSamples (a) - removed);
    CHECK (a == original);                                                     // no destructivo

    // Sin clics: ningún salto mayor que la pendiente del propio tono
    float maxStep = 0.0f;
    for (size_t i = 1; i < out[0].size(); ++i) maxStep = std::max (maxStep, std::abs (out[0][i] - out[0][i - 1]));
    CHECK (maxStep < 0.02f);

    s.keepTiming = true;
    auto same = render (a, sr, r, s);
    CHECK (numSamples (same) == numSamples (a));
    CHECK (same[0][(size_t) (1.5 * sr)] == 0.0f);
    CHECK (same[0][(size_t) (2.5 * sr)] == a[0][(size_t) (2.5 * sr)]);
    s.keepTiming = false;

    s.thresholdDb = -80.0f;                                                    // la cola ya no es silencio
    CHECK (detect (env, sr, s).size() == 1);

    s.thresholdDb = -30.0f;
    s.mode = Mode::Activity;
    auto act = detect (env, sr, s);
    CHECK (act.size() == 2);                                                   // pausa de 0.1 s queda unida
    if (act.size() == 2) { CHECK (act[0].start == 0); CHECK (std::llabs (act[1].start - (int64_t) (1.94 * sr)) < 0.01 * sr); }

    s.mode = Mode::Silence;
    s.detector = Detector::Peak;
    CHECK (detect (env, sr, s).size() == 2);

    // Casos límite
    Audio empty;
    Envelope e0;
    e0.build (empty, sr);
    CHECK (detect (e0, sr, s).empty());
    Audio silent (1, std::vector<float> (48000, 0.0f));
    e0.build (silent, sr);
    auto all = detect (e0, sr, s);
    CHECK (all.size() == 1 && numSamples (render (silent, sr, all, s)) == 0);

    std::printf (failures == 0 ? "Motor: todas las pruebas OK\n" : "Motor: %d fallos\n", failures);
    return failures == 0 ? 0 : 1;
}
