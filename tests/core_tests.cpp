// Tests du moteur MicroMaqam (sans JUCE) : g++ -std=c++17 -I../Source core_tests.cpp
#include "core/Retuner.h"
#include "core/Scala.h"
#include "core/Export.h"
#include <sstream>
#include <cstdio>
#include <vector>

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf ("ÉCHEC ligne %d : %s\n", __LINE__, #cond); ++failures; } } while (0)
static bool near (double a, double b, double eps = 1e-6) { return std::abs (a - b) < eps; }

struct Capture : mm::MidiSink
{
    std::vector<std::vector<uint8_t>> msgs;
    void send (const uint8_t* d, int n) override { msgs.emplace_back (d, d + n); }
};

static const mm::Scale& find (const std::string& name)
{
    for (auto& s : mm::builtinScales()) if (s.name == name) return s;
    std::printf ("gamme introuvable %s\n", name.c_str()); std::exit (1);
}


// Evaluates a .scl + .kbm pair the way Scala-compatible synths do: returns the frequency of each key (-1 = unmapped)
static std::vector<double> evalSclKbm (const std::string& scl, const std::string& kbm)
{
    mm::Scale sc; std::string err;
    if (! mm::parseScala (scl, sc, err)) { std::printf ("scl invalide : %s\n", err.c_str()); return {}; }
    std::vector<std::string> v; std::istringstream in (kbm); std::string line;
    while (std::getline (in, line)) { line = mm::trim (line); if (line.empty() || line[0] == '!') continue; v.push_back (line); }
    const int mapSize = std::stoi (v[0]), first = std::stoi (v[1]), last = std::stoi (v[2]), middle = std::stoi (v[3]), ref = std::stoi (v[4]);
    const double refFreq = std::stod (v[5]); const int octDeg = std::stoi (v[6]);
    std::vector<int> map; for (int i = 0; i < mapSize; ++i) map.push_back (v[7 + (size_t) i] == "x" ? -1 : std::stoi (v[7 + (size_t) i]));
    const int N = sc.size();
    auto centsOfKey = [&] (int k, bool& ok) -> double {
        int deg; const int rel = k - middle; ok = true;
        if (mapSize == 0) deg = rel;
        else { const int m = map[(size_t) mm::posMod (rel, mapSize)]; if (m < 0) { ok = false; return 0; } deg = m + mm::floorDiv (rel, mapSize) * octDeg; }
        return sc.cents[(size_t) mm::posMod (deg, N)] + mm::floorDiv (deg, N) * sc.period; };
    bool ok; const double refC = centsOfKey (ref, ok);
    std::vector<double> f (128, -1.0);
    for (int k = first; k <= last; ++k) { const double c = centsOfKey (k, ok); if (ok) f[(size_t) k] = refFreq * std::pow (2.0, (c - refC) / 1200.0); }
    return f;
}

int main()
{
    // --- intégrité de la base ---
    for (auto& s : mm::builtinScales())
    {
        CHECK (s.size() >= 1);
        CHECK (near (s.cents[0], 0.0));
        for (int i = 1; i < s.size(); ++i) CHECK (s.cents[(size_t) i] > 0 && s.cents[(size_t) i] < s.period);
    }
    CHECK (find ("Partch 43-tone (just intonation)").size() == 43);
    CHECK (find ("22 shrutis").size() == 22);
    std::printf ("%d gammes intégrées\n", (int) mm::builtinScales().size());

    // --- Rast sur Do, clavier 12 notes ---
    mm::TuningParams p;  p.rootPc = 0;
    auto t = mm::computeTuning (find ("Rast"), p);
    CHECK (! t.sequential);
    CHECK (near (t.semis[60], 60.0));
    CHECK (near (t.semis[62], 62.0));
    CHECK (near (t.semis[64], 63.5));   // Mi demi-bémol sur la touche Mi
    CHECK (near (t.semis[71], 70.5));   // Si demi-bémol sur la touche Si
    CHECK (near (t.semis[76], 75.5));   // octave au-dessus
    CHECK (near (t.semis[52], 51.5));   // octave en dessous
    CHECK (near (t.semis[61], 61.0));   // touche hors gamme : 12-TET
    CHECK (t.degree[61] == -1 && t.degree[64] == 2);

    // --- Bayati sur Ré ---
    p.rootPc = 2;
    t = mm::computeTuning (find ("Bayati"), p);
    CHECK (near (t.semis[62], 62.0));
    CHECK (near (t.semis[64], 63.5));   // Mi demi-bémol
    CHECK (near (t.semis[65], 65.0));   // Fa
    CHECK (near (t.semis[70], 70.0));   // Sib (800 c au-dessus de Ré)

    // --- Saba : 150 et 300/400 tombent sur des touches distinctes ---
    t = mm::computeTuning (find ("Saba"), p);
    CHECK (near (t.semis[64], 63.5) && near (t.semis[65], 65.0) && near (t.semis[66], 66.0));

    // --- touches muettes / plus proche ---
    p.rootPc = 0; p.unmapped = mm::Unmapped::Mute;
    t = mm::computeTuning (find ("Rast"), p);
    CHECK (t.muted[61] && ! t.muted[60]);
    p.unmapped = mm::Unmapped::Nearest;
    t = mm::computeTuning (find ("Bhupali"), p);
    CHECK (near (t.semis[65], 60 + mm::ratioToCents (5.0/4) / 100)); // Fa -> Ga (386 c)
    p.unmapped = mm::Unmapped::Equal12;

    // --- 43-EDO séquentiel ---
    t = mm::computeTuning (find ("43-EDO (Sauveur's merides)"), p);
    CHECK (t.sequential);
    CHECK (near (t.semis[60], 60.0));
    CHECK (near (t.semis[61], 60.0 + 12.0 / 43));
    CHECK (near (t.semis[103], 72.0));
    CHECK (near (t.semis[17], 48.0));

    // --- 24-EDO quarts de ton ---
    t = mm::computeTuning (find ("24-EDO - quarter tones"), p);
    CHECK (near (t.semis[61], 60.5) && near (t.semis[84], 72.0));

    // --- Bohlen-Pierce : période 3:1 ---
    t = mm::computeTuning (find ("Bohlen-Pierce (13 steps of the 3:1 tritave)"), p);
    CHECK (near (t.freq[73] / t.freq[60], 3.0, 1e-9));

    // --- La = 432 Hz ---
    p.refA = 432.0;
    t = mm::computeTuning (find ("12-EDO (standard equal temperament)"), p);
    CHECK (near (t.freq[69], 432.0, 1e-9));
    p.refA = 440.0;

    // --- Turc : Segâh sur Si (commas) ---
    p.rootPc = 11;
    t = mm::computeTuning (find ("Segâh"), p);
    CHECK (near (t.semis[71 + 1], 71 + 1200.0 * 5 / 53 / 100)); // 2e degré (113 c) -> touche Do
    p.rootPc = 0;

    // --- encodages ---
    CHECK (mm::Retuner::bendValue (0.0, 2) == 8192);
    CHECK (mm::Retuner::bendValue (0.5, 2) == 8192 + 2048);
    CHECK (mm::Retuner::bendValue (-2.0, 2) == 0);
    CHECK (mm::Retuner::bendValue (5.0, 2) == 16383);
    uint8_t b[3];
    mm::Retuner::mtsFrequencyBytes (63.5, b);  CHECK (b[0] == 63 && b[1] == 0x40 && b[2] == 0);
    mm::Retuner::mtsFrequencyBytes (60.99999999, b); CHECK (b[0] == 61 && b[1] == 0 && b[2] == 0);

    // --- Retuner : pitch bend multicanal ---
    {
        mm::Retuner r; Capture c;
        t = mm::computeTuning (find ("Rast"), p);
        r.setTuning (t); r.setBendRange (2); r.setChannels (2, 4);
        r.prepareBlock (c);
        CHECK (c.msgs.size() == 3 * 7);  // RPN (6) + bend (1) par canal
        c.msgs.clear();

        const uint8_t on1[3] = { 0x90, 64, 100 };   // Mi -> 63.5
        r.process (on1, 3, c);
        CHECK (c.msgs.size() == 2);
        CHECK (c.msgs[0][0] == 0xE1);                // canal 2
        const int v = c.msgs[0][1] | (c.msgs[0][2] << 7);
        CHECK (v == 8192 - 2048);                    // -0,5 demi-ton depuis 64
        CHECK (c.msgs[1] == (std::vector<uint8_t> { 0x91, 64, 100 }));
        c.msgs.clear();

        const uint8_t on2[3] = { 0x90, 60, 90 };
        const uint8_t on3[3] = { 0x90, 67, 90 };
        const uint8_t on4[3] = { 0x90, 71, 90 };     // 4e note sur 3 canaux : vol de la plus ancienne
        r.process (on2, 3, c); r.process (on3, 3, c);
        CHECK (c.msgs[1][0] == 0x92 && c.msgs[3][0] == 0x93);
        c.msgs.clear();
        r.process (on4, 3, c);
        CHECK (c.msgs[0] == (std::vector<uint8_t> { 0x81, 64, 0 })); // note-off de la note volée
        CHECK (c.msgs.back() == (std::vector<uint8_t> { 0x91, 71, 90 })); // 70.5 -> 71 avec bend -0.5
        c.msgs.clear();

        const uint8_t off1[3] = { 0x80, 64, 0 };     // déjà volée : rien
        r.process (off1, 3, c);
        CHECK (c.msgs.empty());
        const uint8_t off2[3] = { 0x90, 60, 0 };     // note-on vel 0 = note-off
        r.process (off2, 3, c);
        CHECK (c.msgs.size() == 1 && c.msgs[0] == (std::vector<uint8_t> { 0x82, 60, 0 }));
        c.msgs.clear();

        const uint8_t cc[3] = { 0xB0, 64, 127 };     // sustain diffusé sur les 3 canaux
        r.process (cc, 3, c);
        CHECK (c.msgs.size() == 3 && c.msgs[2][0] == 0xB3);
        c.msgs.clear();

        const uint8_t pb[3] = { 0xE0, 0x00, 0x60 };  // pitch bend utilisateur (+1 demi-ton)
        r.process (pb, 3, c);
        CHECK (c.msgs.size() == 3);
        CHECK ((c.msgs[0][1] | (c.msgs[0][2] << 7)) == 8192 + 4096 - 2048); // canal 2 : offset -0.5 + 1
    }

    // --- Retuner : MTS SysEx ---
    {
        mm::Retuner r; Capture c;
        t = mm::computeTuning (find ("Rast"), p);
        r.setMode (mm::OutputMode::MtsSysex); r.setTuning (t);
        r.prepareBlock (c);
        int sysex = 0;
        for (auto& m : c.msgs) if (m[0] == 0xF0) { ++sysex; CHECK (m.size() == 6 + 1 + 64 * 4 + 1 && m.back() == 0xF7); }
        CHECK (sysex == 2);
        // la touche 64 (Mi) se trouve dans le 2e message, entrée 0
        auto& m2 = c.msgs[c.msgs.size() - 1];
        CHECK (m2[7] == 64 && m2[8] == 63 && m2[9] == 0x40);
        c.msgs.clear();
        r.prepareBlock (c);
        CHECK (c.msgs.empty());                       // pas de renvoi si inchangé
        const uint8_t on[3] = { 0x93, 64, 100 };
        r.process (on, 3, c);
        CHECK (c.msgs.size() == 1 && c.msgs[0] == (std::vector<uint8_t> { 0x93, 64, 100 }));
    }

    // --- Scala ---
    {
        mm::Scale s; std::string err;
        const char* scl = "! test.scl\n!\nMa gamme test\n 4\n!\n 150.0\n 5/4\n 3/2 commentaire\n 2/1\n";
        CHECK (mm::parseScala (scl, s, err));
        CHECK (s.size() == 4 && near (s.cents[1], 150.0) && near (s.cents[2], mm::ratioToCents (1.25)) && near (s.period, 1200.0));
        CHECK (s.name == "Ma gamme test");
        CHECK (! mm::parseScala ("desc\n3\n100.0\n", s, err));
    }


    // --- export .tun / .scl+.kbm : les fichiers reproduisent exactement la table ---
    {
        struct Case { const char* scale; int root; mm::Unmapped un; double refA; double fine; };
        const Case cases[] = { { "Rast", 0, mm::Unmapped::Equal12, 440, 0 }, { "Bayati", 2, mm::Unmapped::Mute, 440, 0 },
                               { "Segâh", 11, mm::Unmapped::Nearest, 442, -8 }, { "43-EDO (Sauveur's merides)", 0, mm::Unmapped::Equal12, 440, 0 },
                               { "22 shrutis", 7, mm::Unmapped::Equal12, 432, 0 }, { "Bohlen-Pierce (13 steps of the 3:1 tritave)", 9, mm::Unmapped::Equal12, 440, 0 },
                               { "Malkauns", 4, mm::Unmapped::Mute, 440, 12.5 } };
        for (auto& cs : cases)
        {
            mm::TuningParams q; q.rootPc = cs.root; q.unmapped = cs.un; q.refA = cs.refA; q.rootOffsetCents = cs.fine;
            const mm::Scale sc = find (cs.scale);
            auto tt = mm::computeTuning (sc, q);

            // .tun : valeurs exactes
            const std::string tun = mm::makeTun (tt, cs.scale);
            const auto pos = tun.find ("[Exact Tuning]");
            CHECK (pos != std::string::npos && tun.find ("note 127= ", pos) != std::string::npos);
            const auto p69 = tun.find ("note 69= ", pos);
            CHECK (near (std::stod (tun.substr (p69 + 9)) , tt.semis[69] * 100.0, 1e-5));

            // .scl + .kbm
            std::string scl, kbm;
            mm::makeSclKbm (sc, tt, cs.scale, scl, kbm);
            const auto f = evalSclKbm (scl, kbm);
            CHECK (f.size() == 128);
            int bad = 0;
            for (int k = 0; k < 128 && f.size() == 128; ++k)
            {
                if (tt.muted[(size_t) k]) { if (f[(size_t) k] >= 0) ++bad; continue; }
                if (! near (f[(size_t) k], tt.freq[(size_t) k], tt.freq[(size_t) k] * 1e-7)) ++bad;
            }
            if (bad) std::printf ("export %s : %d touches fausses\n", cs.scale, bad);
            CHECK (bad == 0);
        }
        CHECK (mm::safeFileName ("Rast on C/D: \"x\"") == "Rast on C-D- -x-");
    }

    std::printf (failures ? "%d échec(s)\n" : "Tous les tests passent\n", failures);
    return failures ? 1 : 0;
}
