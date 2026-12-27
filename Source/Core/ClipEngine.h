// Motor de detección y corte. C++17 puro, sin JUCE, para poder probarlo aislado.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace ord
{
using Audio = std::vector<std::vector<float>>;   // [canal][muestra]

enum class Mode     { Silence, Activity };       // qué se elimina: lo de debajo / lo de encima
enum class Detector { Rms, Peak };

struct Settings
{
    float    thresholdDb  = -50.0f;
    Mode     mode         = Mode::Silence;
    Detector detector     = Detector::Rms;
    double   preRollMs    = 60.0;
    double   postRollMs   = 120.0;
    double   minSilenceMs = 250.0;
    double   fadeInMs     = 5.0;
    double   fadeOutMs    = 10.0;
    bool     keepTiming   = false;   // true: lo eliminado queda como silencio digital
};

struct Region
{
    int64_t start = 0, end = 0;      // [start, end)
    int64_t length() const { return end - start; }
};

inline int64_t numSamples (const Audio& a) { return a.empty() ? 0 : (int64_t) a.front().size(); }

/** Niveles precalculados cada 1 ms: mover el umbral no obliga a releer el audio. */
struct Envelope
{
    int64_t hop = 1, total = 0;
    std::vector<float> rmsDb, peakDb;

    static float toDb (double x) { return x > 1.0e-6 ? (float) (20.0 * std::log10 (x)) : -120.0f; }

    void build (const Audio& a, double sampleRate)
    {
        total = numSamples (a);
        hop   = std::max<int64_t> (1, (int64_t) std::llround (sampleRate * 0.001));
        const auto frames = (size_t) ((total + hop - 1) / hop);
        std::vector<double> energy (frames, 0.0);
        std::vector<float>  peak (frames, 0.0f);

        for (const auto& ch : a)
            for (size_t f = 0; f < frames; ++f)
            {
                const int64_t s = (int64_t) f * hop, e = std::min (total, s + hop);
                double sum = 0.0;
                float  p = 0.0f;
                for (int64_t i = s; i < e; ++i)
                {
                    const float v = ch[(size_t) i];
                    sum += (double) v * v;
                    p = std::max (p, std::abs (v));
                }
                energy[f] = std::max (energy[f], sum / (double) (e - s));   // canal más fuerte
                peak[f]   = std::max (peak[f], p);
            }

        rmsDb.resize (frames);
        peakDb.resize (frames);
        for (size_t f = 0; f < frames; ++f)
        {
            // RMS en ventana centrada de ~10 ms
            const size_t lo = f >= 5 ? f - 5 : 0, hi = std::min (frames, f + 5);
            double sum = 0.0;
            for (size_t k = lo; k < hi; ++k) sum += energy[k];
            rmsDb[f]  = toDb (std::sqrt (sum / (double) (hi - lo)));
            peakDb[f] = toDb (peak[f]);
        }
    }
};

/** Devuelve las regiones que se eliminarán, ordenadas y sin solaparse. */
inline std::vector<Region> detect (const Envelope& env, double sampleRate, const Settings& s)
{
    std::vector<Region> runs, out;
    const auto& lv = s.detector == Detector::Rms ? env.rmsDb : env.peakDb;
    auto ms = [sampleRate] (double v) { return (int64_t) std::llround (std::max (0.0, v) * sampleRate / 1000.0); };

    for (size_t f = 0; f < lv.size();)
    {
        const bool hit = s.mode == Mode::Silence ? lv[f] < s.thresholdDb : lv[f] >= s.thresholdDb;
        if (! hit) { ++f; continue; }
        size_t g = f + 1;
        while (g < lv.size() && (s.mode == Mode::Silence ? lv[g] < s.thresholdDb : lv[g] >= s.thresholdDb)) ++g;
        runs.push_back ({ (int64_t) f * env.hop, std::min (env.total, (int64_t) g * env.hop) });
        f = g;
    }

    const int64_t minLen = std::max<int64_t> (1, ms (s.minSilenceMs));

    if (s.mode == Mode::Silence)
    {
        for (auto r : runs)
        {
            if (r.length() < minLen) continue;
            if (r.start > 0)       r.start += ms (s.postRollMs);   // cola del fragmento anterior
            if (r.end < env.total) r.end   -= ms (s.preRollMs);    // ataque del siguiente
            if (r.end > r.start) out.push_back (r);
        }
    }
    else
    {
        // Actividad: se unen ráfagas cercanas y el pre/post-roll amplía el corte.
        std::vector<Region> merged;
        for (auto r : runs)
        {
            if (! merged.empty() && r.start - merged.back().end < minLen) merged.back().end = r.end;
            else merged.push_back (r);
        }
        for (auto r : merged)
        {
            if (r.length() < minLen) continue;
            r.start = std::max<int64_t> (0, r.start - ms (s.preRollMs));
            r.end   = std::min (env.total, r.end + ms (s.postRollMs));
            if (! out.empty() && r.start <= out.back().end) out.back().end = std::max (out.back().end, r.end);
            else out.push_back (r);
        }
    }
    return out;
}

inline std::vector<Region> keptRegions (const std::vector<Region>& removed, int64_t total)
{
    std::vector<Region> kept;
    int64_t pos = 0;
    for (const auto& r : removed)
    {
        if (r.start > pos) kept.push_back ({ pos, r.start });
        pos = r.end;
    }
    if (pos < total) kept.push_back ({ pos, total });
    return kept;
}

/** Genera un audio NUEVO; la entrada no se modifica. Fades solo en bordes de corte. */
inline Audio render (const Audio& in, double sampleRate, const std::vector<Region>& removed, const Settings& s)
{
    const int64_t total = numSamples (in);
    const auto kept = keptRegions (removed, total);
    int64_t outLen = total;
    if (! s.keepTiming)
    {
        outLen = 0;
        for (const auto& k : kept) outLen += k.length();
    }

    Audio out (in.size(), std::vector<float> ((size_t) outLen, 0.0f));
    int64_t writePos = 0;
    for (const auto& k : kept)
    {
        const int64_t len = k.length();
        const int64_t dest = s.keepTiming ? k.start : writePos;
        const int64_t fi = k.start > 0 ? std::min<int64_t> (len / 2, (int64_t) (s.fadeInMs * sampleRate / 1000.0)) : 0;
        const int64_t fo = k.end < total ? std::min<int64_t> (len / 2, (int64_t) (s.fadeOutMs * sampleRate / 1000.0)) : 0;
        auto curve = [] (int64_t i, int64_t n) { return (float) (0.5 - 0.5 * std::cos (3.14159265358979323846 * (double) i / (double) n)); };

        for (size_t c = 0; c < in.size(); ++c)
        {
            float* d = out[c].data() + dest;
            std::copy (in[c].begin() + k.start, in[c].begin() + k.end, d);
            for (int64_t i = 0; i < fi; ++i) d[i]           *= curve (i, fi);
            for (int64_t i = 0; i < fo; ++i) d[len - 1 - i] *= curve (i, fo);
        }
        writePos += len;
    }
    return out;
}
} // namespace ord
