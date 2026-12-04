// MicroMaqam - export of the current tuning as .tun (AnaMark) or .scl + .kbm (Scala)
#pragma once

#include "Tuning.h"
#include <cstdio>
#include <string>

namespace mm
{

inline std::string fmt (const char* f, double v) { char b[64]; std::snprintf (b, sizeof (b), f, v); return b; }

// AnaMark .tun: absolute pitch of all 128 MIDI notes, in cents above 8.1757989156 Hz (MIDI note 0 in 12-TET at A=440).
// Read by u-he synths (Diva, Repro...), Omnisphere, Serum, and many others.
inline std::string makeTun (const TuningTable& t, const std::string& name)
{
    std::string s;
    s += "; Tuning exported by BL MicroMaqam\n";
    s += "; " + name + "\n";
    s += "[Scale Begin]\n";
    s += "Format= \"AnaMark-TUN\"\n";
    s += "FormatVersion= 200\n";
    s += "FormatSpecs= \"http://www.mark-henning.de/eternity/tuningspecs.html\"\n\n";
    s += "[Info]\n";
    s += "Name= \"" + name + "\"\n";
    s += "Generator= \"BL MicroMaqam\"\n\n";
    s += "[Tuning]\n";
    for (int k = 0; k < 128; ++k)
        s += "note " + std::to_string (k) + "=" + std::to_string ((long) std::lround (t.semis[(size_t) k] * 100.0)) + "\n";
    s += "\n[Exact Tuning]\n";
    s += "BaseFreq= 8.1757989156\n";
    for (int k = 0; k < 128; ++k)
        s += "note " + std::to_string (k) + "= " + fmt ("%.6f", t.semis[(size_t) k] * 100.0) + "\n";
    s += "\n[Scale End]\n";
    return s;
}

// Scala .scl + .kbm pair reproducing the exported table.
//  - 12-key mode: a 12-note scale (one entry per key of the octave, starting at the root), identity keyboard
//    mapping; muted keys are marked "x" (unmapped).
//  - sequential mode: the scale itself with a linear keyboard mapping (each key = next degree).
// In both cases the root key (MIDI 60 + root) is the mapping centre and its exact frequency is stored.
inline void makeSclKbm (const Scale& sc, const TuningTable& t, const std::string& name, std::string& scl, std::string& kbm)
{
    const int root = t.rootKey;
    std::vector<double> degrees;   // excluding 0
    double period = 1200.0;
    int mapSize = 0;
    std::string mapping;

    if (t.sequential)
    {
        for (int i = 1; i < sc.size(); ++i) degrees.push_back (sc.cents[(size_t) i]);
        period = sc.period;
    }
    else
    {
        for (int pc = 1; pc < 12; ++pc)
            degrees.push_back ((t.semis[(size_t) (root + pc)] - t.semis[(size_t) root]) * 100.0);
        mapSize = 12;
        for (int pc = 0; pc < 12; ++pc)
            mapping += (t.muted[(size_t) (root + pc)] ? std::string ("x") : std::to_string (pc)) + "\n";
    }
    degrees.push_back (period);

    scl.clear();
    scl += "! " + name + ".scl\n";
    scl += "! Exported by BL MicroMaqam - use together with the .kbm file of the same name\n";
    scl += "!\n";
    scl += name + "\n";
    scl += " " + std::to_string (degrees.size()) + "\n";
    scl += "!\n";
    for (double c : degrees) scl += " " + fmt ("%.6f", c) + "\n";

    const int n = (int) degrees.size();   // degree count including the period
    kbm.clear();
    kbm += "! " + name + ".kbm\n";
    kbm += "! Keyboard mapping exported by BL MicroMaqam\n";
    kbm += "! Size of map:\n" + std::to_string (mapSize) + "\n";
    kbm += "! First MIDI note number to retune:\n0\n";
    kbm += "! Last MIDI note number to retune:\n127\n";
    kbm += "! Middle note where the first entry of the mapping is mapped to:\n" + std::to_string (root) + "\n";
    kbm += "! Reference note for which frequency is given:\n" + std::to_string (root) + "\n";
    kbm += "! Frequency to tune the above note to:\n" + fmt ("%.6f", t.freq[(size_t) root]) + "\n";
    kbm += "! Scale degree to consider as formal octave:\n" + std::to_string (n) + "\n";
    kbm += "! Mapping:\n" + mapping;
}

// Plain Scala file for a scale (user library): degrees after the root, then the period.
inline std::string makeScl (const Scale& sc)
{
    std::string s;
    s += "! " + sc.name + ".scl\n";
    s += "! BL MicroMaqam user scale\n";
    s += "!\n";
    s += sc.name + "\n";
    s += " " + std::to_string (sc.size()) + "\n";
    s += "!\n";
    for (int i = 1; i < sc.size(); ++i) s += " " + fmt ("%.6f", sc.cents[(size_t) i]) + "\n";
    s += " " + fmt ("%.6f", sc.period) + "\n";
    return s;
}

inline std::string safeFileName (std::string s)
{
    for (auto& c : s)
        if (std::string ("/\\:*?\"<>|").find (c) != std::string::npos) c = '-';
    return s;
}

} // namespace mm
