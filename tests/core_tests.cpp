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
        // vol : bend, note-on de la nouvelle note, PUIS note-off de l'ancienne (legato sans redéclenchement)
        CHECK (c.msgs.size() == 3);
        CHECK (c.msgs[1] == (std::vector<uint8_t> { 0x91, 71, 90 })); // 70.5 -> 71 avec bend -0.5
        CHECK (c.msgs[2] == (std::vector<uint8_t> { 0x81, 64, 0 }));  // note-off de la note volée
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


    // --- ornements ---
    {
        struct Sim
        {
            mm::Retuner r; Capture c; int range = 12;
            double t = 0; // secondes
            std::vector<std::pair<double, std::vector<uint8_t>>> log;
            void setup (const mm::Scale& sc, int root, mm::OrnamentSettings o, int first = 1, int last = 1)
            {
                mm::TuningParams p; p.rootPc = root;
                auto tt = mm::computeTuning (sc, p);
                r.setTuning (tt); r.setBendRange (range); r.setChannels (first, last); r.setSampleRate (48000);
                r.setOrnaments (o, mm::ornamentKeyFlags (sc, tt, o.style));
                r.prepareBlock (c); c.msgs.clear();
            }
            void send (std::vector<uint8_t> m) { r.process (m.data(), (int) m.size(), c); flush(); }
            void run (double seconds) { int n = (int) (seconds * 48000 / 64); for (int i = 0; i < n; ++i) { r.tick (64, c); t += 64.0 / 48000; flush(); } }
            void flush() { for (auto& m : c.msgs) log.push_back ({ t, m }); c.msgs.clear(); }
            // hauteur jouée sur un canal à l'instant donné (dernier bend + note active)
            double pitchAt (int ch, double when, int note) const
            {
                int v = 8192;
                for (auto& e : log) if (e.first <= when + 1e-9 && e.second[0] == (0xE0 | ch)) v = e.second[1] | (e.second[2] << 7);
                return note + (v - 8192) / 8192.0 * range;
            }
            int bendsAfter (double when) const { int n = 0; for (auto& e : log) if (e.first > when && (e.second[0] & 0xF0) == 0xE0) ++n; return n; }
        };

        mm::OrnamentSettings o; o.enabled = true; o.autoAmount = 1.0; o.expressive = 0; o.style = mm::OrnStyle::Indian;

        // 1) désactivé : aucun message pendant le maintien
        { Sim s; auto off = o; off.enabled = false; s.setup (find ("Bilaval"), 0, off);
          s.send ({ 0x90, 60, 100 }); s.run (1.0); CHECK (s.bendsAfter (0.0) == 0); }

        // 2) kan : seulement sur les degrés traditionnels (Bilaval : Dha et Ga), déclenché par la molette
        { Sim s; auto m = o; m.gamak = false; m.andolan = false; m.autoAmount = 0.0; m.expressive = 1;
          s.setup (find ("Bilaval"), 0, m);
          const double ga = 60 + mm::ratioToCents (5.0 / 4) / 100, ma = 60 + mm::ratioToCents (4.0 / 3) / 100;
          s.send ({ 0x90, 64, 100 });                                   // molette au repos : pas de kan
          CHECK (near (s.pitchAt (0, s.t, 64), ga, 0.002));
          s.run (0.2); s.send ({ 0x80, 64, 0 }); s.run (0.2);
          s.send ({ 0xB0, 1, 100 });
          s.send ({ 0x90, 64, 100 });                                   // molette poussée : Ga commence sur ma
          CHECK (near (s.pitchAt (0, s.t, 64), ma, 0.002));
          s.run (0.3); CHECK (near (s.pitchAt (0, s.t, 64), ga, 0.002));
          s.send ({ 0x80, 64, 0 }); s.run (0.2);
          s.send ({ 0x90, 60, 100 });                                   // Sa n'est pas un degré de kan
          CHECK (near (s.pitchAt (0, s.t, 60), 60.0, 0.002));
          s.send ({ 0x80, 60, 0 }); s.run (0.2);
          auto m2 = m; m2.autoAmount = 1.0; Sim s2; s2.setup (find ("Bilaval"), 0, m2);   // Auto seul ne déclenche pas le kan
          s2.send ({ 0x90, 64, 100 }); CHECK (near (s2.pitchAt (0, s2.t, 64), ga, 0.002)); }
        // kan des maqamat : degrés micro-tonaux + ghammaz (Rast : Mi demi-bémol, Sol)
        { mm::TuningParams p; auto tt = mm::computeTuning (find ("Rast"), p);
          auto f = mm::ornamentKeyFlags (find ("Rast"), tt, mm::OrnStyle::Arabic);
          CHECK ((f[64] & mm::kOrnKan) && (f[67] & mm::kOrnKan) && (f[71] & mm::kOrnKan) && ! (f[60] & mm::kOrnKan) && ! (f[62] & mm::kOrnKan)); }

        // 3) meend (legato, mono canal 1) : Ga part de la hauteur de Sa et glisse ; note-on avant note-off
        { Sim s; auto m = o; m.kan = false; m.gamak = false; m.glideMs = 200; s.setup (find ("Bilaval"), 0, m);
          s.send ({ 0x90, 60, 100 }); s.run (0.2);
          const size_t before = s.log.size();
          s.send ({ 0x90, 64, 100 });
          const double ga = 60 + mm::ratioToCents (5.0 / 4) / 100;   // 63.86, joué sur la note MIDI 64
          CHECK (s.log[before + 1].second == (std::vector<uint8_t> { 0x90, 64, 100 }));
          CHECK (s.log[before + 2].second == (std::vector<uint8_t> { 0x80, 60, 0 }));
          CHECK (near (s.pitchAt (0, 0.2, 64), 60.0, 0.01));
          s.run (0.1);  const double mid = s.pitchAt (0, 0.3, 64);
          CHECK (mid > 60.5 && mid < ga - 0.5);
          s.run (0.2);  CHECK (near (s.pitchAt (0, 0.5, 64), ga, 0.002));
          // note détachée, même avec un très court silence : pas de meend
          s.send ({ 0x80, 64, 0 }); s.run (0.02);
          const size_t b2 = s.log.size();
          s.send ({ 0x90, 67, 100 });
          int bends = 0; s.run (0.3);
          for (size_t i = b2; i < s.log.size(); ++i) if ((s.log[i].second[0] & 0xF0) == 0xE0) ++bends;
          CHECK (bends == 1); }                                   // seulement le bend initial de la note

        // 3b) meend contrôlé : legato sans glissé au repos, glissé quand la molette est poussée
        { Sim s; auto m = o; m.kan = false; m.gamak = false; m.andolan = false; m.autoAmount = 0.2; m.expressive = 1;
          s.setup (find ("Bilaval"), 0, m);
          s.send ({ 0x90, 60, 100 }); s.run (0.2); s.send ({ 0x90, 64, 100 }); s.send ({ 0x80, 60, 0 });
          const double ga = 60 + mm::ratioToCents (5.0 / 4) / 100;
          CHECK (near (s.pitchAt (0, s.t, 64), ga, 0.002));          // pas de meend à 20 %
          s.run (0.2); s.send ({ 0xB0, 1, 127 });
          s.send ({ 0x90, 67, 100 }); s.send ({ 0x80, 64, 0 });
          CHECK (near (s.pitchAt (0, s.t, 67), ga, 0.01)); }        // molette poussée : part de Ga

        // 4) accord (MPE, canaux 2-16) : ni meend ni kan sur les notes frappées ensemble
        { Sim s; auto m = o; m.kan = false; s.setup (find ("Bilaval"), 0, m, 2, 16);
          s.send ({ 0x90, 60, 100 }); s.send ({ 0x90, 64, 100 }); s.send ({ 0x90, 67, 100 });
          CHECK (near (s.pitchAt (2, 0.0, 64), 60 + mm::ratioToCents (5.0 / 4) / 100, 0.002));
          CHECK (near (s.pitchAt (3, 0.0, 67), 60 + mm::ratioToCents (3.0 / 2) / 100, 0.002)); }

        // 5) andolan sur le komal re de Bhairav : oscillation lente, surtout en dessous
        { Sim s; auto m = o; m.kan = false; m.gamak = false; s.setup (find ("Bhairav"), 0, m);
          s.send ({ 0x90, 61, 100 });
          const double re = 60 + mm::ratioToCents (16.0 / 15) / 100;
          double lo = 1e9, hi = -1e9;
          for (int i = 1; i <= 300; ++i) { s.run (0.01); const double p = s.pitchAt (0, s.t, 61); lo = std::min (lo, p); hi = std::max (hi, p); }
          CHECK (lo < re - 0.2 && hi < re + 0.04 && hi > re - 0.05);
          // pas d'andolan sur Pa (degré non concerné)
          Sim s2; s2.setup (find ("Bhairav"), 0, m); s2.send ({ 0x90, 67, 100 }); s2.run (2.0); CHECK (s2.bendsAfter (0.0) == 0); }

        // 6) contrôle expressif : rien au repos, andolan + gamak quand la molette est poussée
        { Sim s; auto m = o; m.autoAmount = 0.0; m.expressive = 1; s.setup (find ("Bhairav"), 0, m);
          s.send ({ 0x90, 61, 100 }); s.run (1.0);
          CHECK (s.bendsAfter (0.0) == 0);                       // pas de kan, pas d'andolan
          s.send ({ 0xB0, 1, 127 });
          const double t0 = s.t;
          double hi = -1e9;
          for (int i = 0; i < 100; ++i) { s.run (0.01); hi = std::max (hi, s.pitchAt (0, s.t, 61)); }
          const double re = 60 + mm::ratioToCents (16.0 / 15) / 100;
          CHECK (s.bendsAfter (t0) > 20);
          CHECK (hi > re + 0.5); }                               // le gamak monte vers le degré supérieur

        // 7) style arabe : vibrato sur Mi demi-bémol (Rast), rien sur Do
        { Sim s; auto m = o; m.kan = false; m.gamak = false; m.style = mm::OrnStyle::Arabic; s.setup (find ("Rast"), 0, m);
          s.send ({ 0x90, 64, 100 });
          double lo = 1e9, hi = -1e9;
          for (int i = 0; i < 150; ++i) { s.run (0.01); const double p = s.pitchAt (0, s.t, 64); lo = std::min (lo, p); hi = std::max (hi, p); }
          CHECK (hi > 63.5 + 0.09 && lo < 63.5 - 0.09 && hi < 63.5 + 0.13);
          Sim s2; s2.setup (find ("Rast"), 0, m); s2.send ({ 0x90, 60, 100 }); s2.run (1.5); CHECK (s2.bendsAfter (0.0) == 0); }

        // 8) détection du style
        CHECK (mm::styleForScale (find ("Bhairav")) == mm::OrnStyle::Indian);
        CHECK (mm::styleForScale (find ("Hüzzam")) == mm::OrnStyle::Turkish);
        CHECK (mm::styleForScale (find ("Shur")) == mm::OrnStyle::Persian);
        CHECK (mm::styleForScale (find ("Rast")) == mm::OrnStyle::Arabic);
    }


    // --- makeScl : aller-retour avec le lecteur Scala ---
    {
        mm::Scale u { "Custom", "Ma gamme", { 0.0, 140.5, 350.0, 498.0, 702.0, 860.25, 1050.0 }, 1200.0, "" };
        mm::Scale back; std::string err;
        CHECK (mm::parseScala (mm::makeScl (u), back, err));
        CHECK (back.name == "Ma gamme" && back.size() == 7 && near (back.cents[5], 860.25) && near (back.period, 1200.0));
        mm::Scale bp = find ("Bohlen-Pierce (13 steps of the 3:1 tritave)");
        CHECK (mm::parseScala (mm::makeScl (bp), back, err) && back.size() == 13 && near (back.period, bp.period, 1e-5));
    }


    // --- aucune note ne reste bloquée (jeu aléatoire, toutes les gammes, mono et MPE) ---
    {
        unsigned seed = 1234;
        auto rnd = [&seed] { seed = seed * 1103515245u + 12345u; return (seed >> 16) & 0x7fff; };
        int problems = 0;
        for (auto& sc : mm::builtinScales()) for (int first : { 1, 2 }) for (int un = 0; un < 3; ++un) for (int ornOn = 0; ornOn < 2; ++ornOn)
        {
            mm::Retuner r; Capture c; mm::TuningParams p; p.rootPc = (int) (rnd() % 12); p.unmapped = (mm::Unmapped) un;
            auto t = mm::computeTuning (sc, p);
            r.setTuning (t); r.setBendRange (12); r.setChannels (first, first == 1 ? 1 : 4); r.setSampleRate (48000);
            mm::OrnamentSettings o; o.enabled = ornOn; o.autoAmount = 0.5;
            r.setOrnaments (o, mm::ornamentKeyFlags (sc, t, mm::styleForScale (sc)));
            r.prepareBlock (c); c.msgs.clear();
            int sounding[16][128] = {};
            bool held[128] = {};
            auto apply = [&]
            {
                for (auto& m : c.msgs)
                {
                    const int type = m[0] & 0xF0, ch = m[0] & 15;
                    if (type == 0x90 && m[2] > 0) { if (sounding[ch][m[1]] > 0) ++problems; sounding[ch][m[1]]++; }
                    else if (type == 0x80 || (type == 0x90 && m[2] == 0)) { if (sounding[ch][m[1]] > 0) sounding[ch][m[1]]--; }
                }
                c.msgs.clear();
            };
            for (int step = 0; step < 300; ++step)
            {
                const int k = 60 + (int) (rnd() % 13);
                if (held[k] && (rnd() & 1)) { uint8_t m[3] = { 0x80, (uint8_t) k, 0 }; r.process (m, 3, c); held[k] = false; }
                else if (! held[k])         { uint8_t m[3] = { 0x90, (uint8_t) k, 100 }; r.process (m, 3, c); held[k] = true; }
                r.tick (256, c); apply();
            }
            for (int k = 0; k < 128; ++k) if (held[k]) { uint8_t m[3] = { 0x80, (uint8_t) k, 0 }; r.process (m, 3, c); }
            apply();
            for (auto& ch : sounding) for (int n : ch) if (n != 0) ++problems;
        }
        if (problems) std::printf ("notes bloquées / doubles : %d\n", problems);
        CHECK (problems == 0);
    }

    std::printf (failures ? "%d échec(s)\n" : "Tous les tests passent\n", failures);
    return failures ? 1 : 0;
}
