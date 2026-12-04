// MicroMaqam - ornament profiles (meend, kan, andolan, gamak, vibrato)
// Ornaments are rendered by the Retuner as time-varying pitch bend on each note's channel
// (Pitch bend output only).
#pragma once

#include "Tuning.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <string>

namespace mm
{

enum class OrnStyle { Indian = 0, Arabic, Turkish, Persian };

// Per-key flags: which ornament a key gets when held
enum : uint8_t { kOrnAndolan = 1, kOrnVibrato = 2 };

struct OrnamentSettings
{
    bool enabled = false;
    bool meend = true, kan = true, andolan = true, gamak = true;
    double autoAmount = 0.4;   // 0..1, base level
    int expressive = 3;        // 0 off, 1 mod wheel (CC1), 2 breath (CC2), 3 both
    double glideMs = 180.0;    // meend duration
    OrnStyle style = OrnStyle::Indian;
};

// Timing and depth of each ornament, by tradition
struct StyleParams
{
    double kanMs;          // length of the grace note
    double oscRateHz;      // andolan (Indian) or vibrato rate
    double oscDepth;       // semitones at full amount
    double oscDelayMs;     // the oscillation starts after the attack
    double gamakRateHz;    // fast oscillation towards the upper degree
};

inline StyleParams styleParams (OrnStyle s)
{
    switch (s)
    {
        case OrnStyle::Indian:  return { 70.0, 1.1, 0.30, 180.0, 6.0 };   // slow, wide andolan
        case OrnStyle::Arabic:  return { 45.0, 5.5, 0.12, 220.0, 7.0 };   // gentle vibrato on quarter tones
        case OrnStyle::Turkish: return { 50.0, 5.0, 0.10, 220.0, 7.0 };
        case OrnStyle::Persian: return { 40.0, 6.0, 0.12, 200.0, 9.0 };   // fast tahrir-like gamak
    }
    return { 60.0, 5.0, 0.1, 200.0, 7.0 };
}

// Style implied by the scale's tradition (used when the style parameter is "Auto")
inline OrnStyle styleForScale (const Scale& sc)
{
    const auto& c = sc.category;
    if (c.find ("Indian") != std::string::npos)  return OrnStyle::Indian;
    if (c.find ("Turkish") != std::string::npos) return OrnStyle::Turkish;
    if (c.find ("Persian") != std::string::npos) return OrnStyle::Persian;
    return OrnStyle::Arabic;  // Arabic maqamat, EDO, just intonation, custom: vibrato on microtonal degrees
}

// Degrees (index in the scale) that receive andolan in a few ragas / thaats.
// An empty list means "none"; scales not listed use the generic rule (komal re and komal dha).
inline bool andolanDegreesFor (const std::string& name, std::vector<int>& out)
{
    struct Entry { const char* name; std::vector<int> degrees; };
    static const Entry table[] = {
        { "Bhairav",        { 1, 5 } },   // komal re, komal dha
        { "Darbari Kanada", { 2, 5 } },   // ati-komal ga, ati-komal dha
        { "Todi",           { 1, 2 } },   // komal re, komal ga
        { "Malkauns",       { 1, 3 } },   // komal ga, komal dha (pentatonic indexes)
        { "Asavari",        { 5 } },      // komal dha
        { "Marva",          { } },        // re is stressed, not oscillated
        { "Bilaval",        { } }, { "Khamaj", { } }, { "Kafi", { } }, { "Kalyan (Yaman)", { } }, { "Bhupali", { } },
    };
    for (auto& e : table)
        if (name == e.name) { out = e.degrees; return true; }
    return false;
}

inline std::array<uint8_t, 128> ornamentKeyFlags (const Scale& sc, const TuningTable& t, OrnStyle style)
{
    std::array<uint8_t, 128> flags {};
    std::vector<uint8_t> degFlag ((size_t) std::max (1, sc.size()), 0);

    if (style == OrnStyle::Indian)
    {
        std::vector<int> list;
        if (andolanDegreesFor (sc.name, list))
        {
            for (int d : list) if (d >= 0 && d < sc.size()) degFlag[(size_t) d] |= kOrnAndolan;
        }
        else
        {
            // generic rule: komal re (~112 c) and komal dha (~814 c), as in Bhairav, Bhairavi, Purvi...
            for (int d = 1; d < sc.size(); ++d)
            {
                const double c = sc.cents[(size_t) d];
                if (std::abs (c - 112.0) <= 25.0 || std::abs (c - 814.0) <= 25.0) degFlag[(size_t) d] |= kOrnAndolan;
            }
        }
    }
    else
    {
        // vibrato on the degrees that fall between the 12-TET notes (half-flats, koron, Holdrian commas...)
        for (int d = 1; d < sc.size(); ++d)
        {
            const double c = sc.cents[(size_t) d];
            const double dev = std::abs (c - 100.0 * std::round (c / 100.0));
            if (dev >= 15.0) degFlag[(size_t) d] |= kOrnVibrato;
        }
    }

    for (int k = 0; k < 128; ++k)
    {
        const int d = t.degree[(size_t) k];
        if (d >= 0 && d < (int) degFlag.size()) flags[(size_t) k] = degFlag[(size_t) d];
    }
    return flags;
}

} // namespace mm
