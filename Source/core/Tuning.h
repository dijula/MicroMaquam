// MicroMaqam - calcul de la table d'accordage (128 touches MIDI)
#pragma once

#include "Scales.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace mm
{

enum class Mapping  { Auto = 0, Keyboard12, Sequential };
enum class Unmapped { Equal12 = 0, Mute, Nearest };

struct TuningParams
{
    int rootPc = 0;            // 0 = Do ... 11 = Si
    double refA = 440.0;       // fréquence du La4 (MIDI 69)
    Mapping mapping = Mapping::Auto;
    Unmapped unmapped = Unmapped::Equal12;
    double rootOffsetCents = 0.0; // désaccord fin de la fondamentale
};

struct TuningTable
{
    std::array<double, 128> semis {};   // hauteur en notes MIDI fractionnaires (69.0 = 440 Hz)
    std::array<double, 128> freq {};    // fréquence en Hz
    std::array<bool, 128>   muted {};   // touche non jouée
    std::array<int, 128>    degree {};  // degré de gamme joué (-1 si hors gamme)
    bool sequential = false;            // mode « 1 touche = 1 degré »
    int rootKey = 60;

    bool operator== (const TuningTable& o) const
    {
        return semis == o.semis && muted == o.muted && sequential == o.sequential;
    }
    bool operator!= (const TuningTable& o) const { return ! (*this == o); }
};

inline int floorDiv (int a, int b) { int q = a / b; if ((a % b != 0) && ((a < 0) != (b < 0))) --q; return q; }
inline int posMod   (int a, int b) { int m = a % b; return m < 0 ? m + b : m; }

// Pour le mode clavier 12 notes : associe chaque degré à une touche chromatique (0..11 relatif à la fondamentale).
// Un demi-bémol (ex. 350 c) va sur la touche « naturelle » au-dessus (Mi), comme le notent les musiciens.
// Retourne pour chaque classe de hauteur la valeur en cents (ou NaN) et le degré.
inline void assignKeyboard12 (const Scale& sc, std::array<double, 12>& pcCents, std::array<int, 12>& pcDegree)
{
    pcCents.fill (std::nan (""));
    pcDegree.fill (-1);

    for (int d = 0; d < sc.size(); ++d)
    {
        const double c = sc.cents[(size_t) d];
        const double x = c / 100.0;
        const int primary = (int) std::floor (x + 0.5);        // arrondi « demi vers le haut »
        const int other   = (x >= primary) ? primary + 1 : primary - 1;

        for (int k : { primary, other })
        {
            if (k < 0 || k > 11) continue;  // 12 = octave suivante, déjà occupée par la fondamentale
            if (pcDegree[(size_t) k] >= 0) continue;
            pcCents[(size_t) k] = c;
            pcDegree[(size_t) k] = d;
            break;
        }
    }
}

inline bool usesSequential (const Scale& sc, Mapping m)
{
    if (m == Mapping::Sequential) return true;
    const bool octaveScale = std::abs (sc.period - 1200.0) < 0.01;
    if (m == Mapping::Keyboard12) return ! octaveScale; // impossible hors octave
    return sc.size() > 12 || ! octaveScale;              // Auto
}

inline TuningTable computeTuning (const Scale& sc, const TuningParams& p)
{
    TuningTable t;
    t.rootKey = 60 + std::clamp (p.rootPc, 0, 11);
    t.sequential = usesSequential (sc, p.mapping);

    // hauteurs exprimées en notes MIDI absolues (référence La4 = 440 Hz côté instrument)
    const double rootSemis = t.rootKey + p.rootOffsetCents / 100.0 + 12.0 * std::log2 (p.refA / 440.0);
    const int n = std::max (1, sc.size());

    std::array<double, 12> pcCents {};
    std::array<int, 12> pcDegree {};
    if (! t.sequential) assignKeyboard12 (sc, pcCents, pcDegree);

    for (int key = 0; key < 128; ++key)
    {
        double cents = 0.0;
        bool muted = false;
        int deg = -1;
        const int rel = key - t.rootKey;

        if (t.sequential)
        {
            const int oct = floorDiv (rel, n);
            deg = posMod (rel, n);
            cents = sc.cents[(size_t) deg] + oct * sc.period;
        }
        else
        {
            const int oct = floorDiv (rel, 12);
            const int pc = posMod (rel, 12);

            if (pcDegree[(size_t) pc] >= 0)
            {
                deg = pcDegree[(size_t) pc];
                cents = pcCents[(size_t) pc] + 1200.0 * oct;
            }
            else
            {
                switch (p.unmapped)
                {
                    case Unmapped::Equal12: cents = pc * 100.0 + 1200.0 * oct; break;
                    case Unmapped::Mute:    cents = pc * 100.0 + 1200.0 * oct; muted = true; break;
                    case Unmapped::Nearest:
                    {
                        // degré le plus proche (on inclut la fondamentale de l'octave suivante)
                        double best = 0.0, bestDist = 1e9; int bestDeg = 0;
                        for (int d = 0; d <= sc.size(); ++d)
                        {
                            const double c = d < sc.size() ? sc.cents[(size_t) d] : 1200.0;
                            const double dist = std::abs (c - pc * 100.0);
                            if (dist < bestDist) { bestDist = dist; best = c; bestDeg = d % std::max (1, sc.size()); }
                        }
                        cents = best + 1200.0 * oct;
                        deg = bestDeg;
                        break;
                    }
                }
            }
        }

        t.semis[(size_t) key] = rootSemis + cents / 100.0;
        t.freq[(size_t) key]  = 440.0 * std::pow (2.0, (t.semis[(size_t) key] - 69.0) / 12.0);
        t.muted[(size_t) key] = muted;
        t.degree[(size_t) key] = deg;
    }
    return t;
}

} // namespace mm
