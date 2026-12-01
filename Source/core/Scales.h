// MicroMaqam - base de données des gammes microtonales
// Indépendant de JUCE (testable seul). Chaînes en UTF-8.
#pragma once

#include <cmath>
#include <string>
#include <vector>

namespace mm
{

struct Scale
{
    std::string category;     // groupe affiché dans le menu
    std::string name;         // nom affiché
    std::vector<double> cents;// degrés en cents depuis la fondamentale, cents[0] == 0
    double period = 1200.0;   // période (octave = 1200 cents, tritave BP = 1901.955...)
    std::string info;         // courte description

    int size() const { return (int) cents.size(); }
};

inline double ratioToCents (double r) { return 1200.0 * std::log2 (r); }

namespace detail
{
    inline Scale fromCents (const char* cat, const char* name, std::vector<double> c, const char* info, double period = 1200.0)
    {
        return Scale { cat, name, std::move (c), period, info };
    }

    // Ratios sous forme {num, den}; le premier doit être 1/1.
    inline Scale fromRatios (const char* cat, const char* name, std::vector<std::pair<double, double>> r, const char* info)
    {
        std::vector<double> c;
        for (auto& p : r) c.push_back (ratioToCents (p.first / p.second));
        return Scale { cat, name, c, 1200.0, info };
    }

    // Positions cumulées dans une division égale (ex : commas de Holder, 53 par octave)
    inline Scale fromSteps (const char* cat, const char* name, int division, std::vector<int> steps, const char* info)
    {
        std::vector<double> c;
        for (int s : steps) c.push_back (1200.0 * s / division);
        return Scale { cat, name, c, 1200.0, info };
    }

    inline Scale edo (const char* cat, int n, const char* name, const char* info, double period = 1200.0)
    {
        std::vector<double> c;
        for (int i = 0; i < n; ++i) c.push_back (period * i / n);
        return Scale { cat, name, c, period, info };
    }
}

// IMPORTANT : l'ordre de cette liste définit l'index du paramètre « Gamme ».
// Pour ne pas casser les projets existants, ajouter les nouvelles gammes À LA FIN.
inline const std::vector<Scale>& builtinScales()
{
    using namespace detail;
    static const std::vector<Scale> scales = []
    {
        std::vector<Scale> s;

        const char* EQ = "Equal divisions of the octave";
        s.push_back (edo (EQ, 12, "12-EDO (standard equal temperament)", "12 equal semitones of 100 cents"));
        s.push_back (edo (EQ, 24, "24-EDO - quarter tones", "1 key = 1 quarter tone (50 cents)"));
        s.push_back (edo (EQ, 43, "43-EDO (Sauveur's merides)", "Octave divided into 43 equal steps (27.9 cents)"));
        s.push_back (edo (EQ, 53, "53-EDO (Holdrian commas, Turkish theory)", "53 equal commas of 22.64 cents"));
        s.push_back (edo (EQ, 72, "72-EDO - twelfth tones", "Sixths of a semitone (16.67 cents)"));
        s.push_back (edo (EQ, 19, "19-EDO", "63.2 cents per step"));
        s.push_back (edo (EQ, 22, "22-EDO", "54.5 cents per step"));
        s.push_back (edo (EQ, 31, "31-EDO (Huygens / Fokker)", "38.7 cents per step"));
        s.push_back (edo (EQ, 36, "36-EDO - third tones", "33.3 cents per step"));
        s.push_back (edo (EQ, 41, "41-EDO", "29.3 cents per step"));
        s.push_back (edo (EQ, 48, "48-EDO - eighth tones", "25 cents per step"));
        s.push_back (edo (EQ, 17, "17-EDO", "70.6 cents per step"));
        s.push_back (edo (EQ, 5,  "5-EDO (approx. slendro)", "240 cents per step"));
        s.push_back (edo (EQ, 7,  "7-EDO (approx. Thai scale)", "171.4 cents per step"));
        s.push_back (edo (EQ, 13, "Bohlen-Pierce (13 steps of the 3:1 tritave)", "Period = 3:1 (1902 cents), 146.3-cent steps", ratioToCents (3.0)));

        const char* AR = "Arabic maqamat (quarter tones)";
        s.push_back (fromCents (AR, "Rast",       { 0, 200, 350, 500, 700, 900, 1050 }, "C D E(half-flat) F G A B(half-flat)"));
        s.push_back (fromCents (AR, "Bayati",     { 0, 150, 300, 500, 700, 800, 1000 }, "D E(half-flat) F G A Bb C"));
        s.push_back (fromCents (AR, "Husayni",    { 0, 150, 300, 500, 700, 850, 1000 }, "Bayati with half-flat 6th"));
        s.push_back (fromCents (AR, "Saba",       { 0, 150, 300, 400, 700, 800, 1000 }, "D E(half-flat) F Gb A Bb C"));
        s.push_back (fromCents (AR, "Saba Zamzam",{ 0, 100, 300, 400, 700, 800, 1000 }, "Saba without quarter tone"));
        s.push_back (fromCents (AR, "Hijaz",      { 0, 100, 400, 500, 700, 800, 1000 }, "D Eb F# G A Bb C"));
        s.push_back (fromCents (AR, "Hijazkar",   { 0, 100, 400, 500, 700, 800, 1100 }, "Double hijaz"));
        s.push_back (fromCents (AR, "Sikah",      { 0, 150, 350, 550, 700, 850, 1050 }, "On E(half-flat)"));
        s.push_back (fromCents (AR, "Huzam",      { 0, 150, 350, 450, 750, 850, 1050 }, "Sikah + jins hijaz"));
        s.push_back (fromCents (AR, "Iraq",       { 0, 150, 350, 500, 650, 850, 1050 }, "On B(half-flat)"));
        s.push_back (fromCents (AR, "Suznak",     { 0, 200, 350, 500, 700, 800, 1100 }, "Rast + hijaz on the 5th"));
        s.push_back (fromCents (AR, "Nahawand",   { 0, 200, 300, 500, 700, 800, 1100 }, "Minor (harmonic ascending)"));
        s.push_back (fromCents (AR, "Kurd",       { 0, 100, 300, 500, 700, 800, 1000 }, "D Eb F G A Bb C"));
        s.push_back (fromCents (AR, "Ajam",       { 0, 200, 400, 500, 700, 900, 1100 }, "Major"));
        s.push_back (fromCents (AR, "Nawa Athar", { 0, 200, 300, 600, 700, 800, 1100 }, "C D Eb F# G Ab B"));
        s.push_back (fromCents (AR, "Nakriz",     { 0, 200, 300, 600, 700, 900, 1000 }, "C D Eb F# G A Bb"));

        const char* TR = "Turkish makamlar (Holdrian commas, 53/oct.)";
        s.push_back (fromSteps (TR, "Rast (TR)",     53, { 0, 9, 17, 22, 31, 40, 48 }, "9-8-5-9-9-8-5 commas"));
        s.push_back (fromSteps (TR, "Uşşak",         53, { 0, 8, 13, 22, 31, 35, 44 }, "8-5-9-9-4-9-9 commas"));
        s.push_back (fromSteps (TR, "Hüseyni",       53, { 0, 8, 13, 22, 31, 39, 44 }, "8-5-9-9-8-5-9 commas"));
        s.push_back (fromSteps (TR, "Hicaz (TR)",    53, { 0, 5, 17, 22, 31, 35, 44 }, "5-12-5-9-4-9-9 commas"));
        s.push_back (fromSteps (TR, "Segâh",         53, { 0, 5, 14, 23, 31, 36, 45 }, "5-9-9-8-5-9-8 commas"));
        s.push_back (fromSteps (TR, "Hüzzam",        53, { 0, 5, 14, 19, 31, 36, 45 }, "5-9-5-12-5-9-8 commas"));
        s.push_back (fromSteps (TR, "Saba (TR)",     53, { 0, 8, 13, 18, 30, 35, 44 }, "8-5-5-12-5-9-9 commas"));
        s.push_back (fromSteps (TR, "Kürdi",         53, { 0, 4, 13, 22, 31, 35, 44 }, "4-9-9-9-4-9-9 commas"));
        s.push_back (fromSteps (TR, "Nihavend",      53, { 0, 9, 13, 22, 31, 36, 48 }, "9-4-9-9-5-12-5 commas"));
        s.push_back (fromSteps (TR, "Karcığar",      53, { 0, 8, 13, 22, 27, 39, 44 }, "8-5-9-5-12-5-9 commas"));
        s.push_back (fromSteps (TR, "Bûselik",       53, { 0, 9, 13, 22, 31, 35, 48 }, "9-4-9-9-4-13-5 commas"));
        s.push_back (fromSteps (TR, "Mâhur",         53, { 0, 9, 18, 22, 31, 40, 49 }, "9-9-4-9-9-9-4 commas"));

        const char* FA = "Persian dastgah (koron ~ 3/4 tone)";
        s.push_back (fromCents (FA, "Shur",      { 0, 150, 300, 500, 700, 800, 1000 }, "D E(koron) F G A(koron/flat) Bb C"));
        s.push_back (fromCents (FA, "Chahargah", { 0, 150, 400, 500, 700, 850, 1100 }, "C D(koron) E F G A(koron) B"));
        s.push_back (fromCents (FA, "Homayun",   { 0, 150, 400, 500, 700, 800, 1000 }, "G A(koron) B C D Eb F"));
        s.push_back (fromCents (FA, "Esfahan",   { 0, 200, 300, 500, 700, 850, 1100 }, "D E F G A B(koron) C#"));

        const char* IN = "Indian thaats (just intonation)";
        using R = std::vector<std::pair<double, double>>;
        s.push_back (fromRatios (IN, "Bilaval",  R { {1,1},{9,8},{5,4},{4,3},{3,2},{5,3},{15,8} },  "Sa Re Ga ma Pa Dha Ni"));
        s.push_back (fromRatios (IN, "Khamaj",   R { {1,1},{9,8},{5,4},{4,3},{3,2},{5,3},{16,9} },  "ni komal"));
        s.push_back (fromRatios (IN, "Kafi",     R { {1,1},{9,8},{6,5},{4,3},{3,2},{5,3},{16,9} },  "ga, ni komal"));
        s.push_back (fromRatios (IN, "Asavari",  R { {1,1},{9,8},{6,5},{4,3},{3,2},{8,5},{16,9} },  "ga, dha, ni komal"));
        s.push_back (fromRatios (IN, "Bhairavi", R { {1,1},{16,15},{6,5},{4,3},{3,2},{8,5},{16,9} }, "re, ga, dha, ni komal"));
        s.push_back (fromRatios (IN, "Bhairav",  R { {1,1},{16,15},{5,4},{4,3},{3,2},{8,5},{15,8} }, "re, dha komal"));
        s.push_back (fromRatios (IN, "Kalyan (Yaman)", R { {1,1},{9,8},{5,4},{45,32},{3,2},{5,3},{15,8} }, "Ma tivra"));
        s.push_back (fromRatios (IN, "Marva",    R { {1,1},{16,15},{5,4},{45,32},{3,2},{5,3},{15,8} }, "re komal, Ma tivra"));
        s.push_back (fromRatios (IN, "Purvi",    R { {1,1},{16,15},{5,4},{45,32},{3,2},{8,5},{15,8} }, "re, dha komal, Ma tivra"));
        s.push_back (fromRatios (IN, "Todi",     R { {1,1},{16,15},{6,5},{45,32},{3,2},{8,5},{15,8} }, "re, ga, dha komal, Ma tivra"));

        const char* IR = "Indian shrutis & ragas";
        s.push_back (fromRatios (IR, "22 shrutis", R { {1,1},{256,243},{16,15},{10,9},{9,8},{32,27},{6,5},{5,4},{81,64},{4,3},{27,20},
                                                     {45,32},{729,512},{3,2},{128,81},{8,5},{5,3},{27,16},{16,9},{9,5},{15,8},{243,128} },
                                 "The 22 classical shrutis (1 key = 1 shruti)"));
        s.push_back (fromRatios (IR, "Darbari Kanada", R { {1,1},{9,8},{32,27},{4,3},{3,2},{128,81},{16,9} }, "ati-komal ga and dha (very low)"));
        s.push_back (fromRatios (IR, "Bhupali",  R { {1,1},{9,8},{5,4},{3,2},{5,3} }, "Major pentatonic"));
        s.push_back (fromRatios (IR, "Malkauns", R { {1,1},{6,5},{4,3},{8,5},{16,9} }, "Pentatonic: Sa ga ma dha ni"));

        const char* JI = "Just & historical tunings";
        s.push_back (fromRatios (JI, "Pythagorean (12)", R { {1,1},{256,243},{9,8},{32,27},{81,64},{4,3},{729,512},{3,2},{128,81},{27,16},{16,9},{243,128} }, "Pure 3:2 fifths"));
        s.push_back (fromRatios (JI, "5-limit just intonation (12)", R { {1,1},{16,15},{9,8},{6,5},{5,4},{4,3},{45,32},{3,2},{8,5},{5,3},{9,5},{15,8} }, "Pure 5:4 thirds"));
        {
            // Mésotonique 1/4 de comma : chaîne de quintes de Mib à Sol#
            const double fifth = 1200.0 * std::log2 (1.5) - ratioToCents (81.0 / 80.0) / 4.0;
            std::vector<double> c (12, 0.0);
            for (int k = -3; k <= 8; ++k)
            {
                double v = std::fmod (k * fifth, 1200.0);
                if (v < 0) v += 1200.0;
                int pc = ((k * 7) % 12 + 12) % 12;
                c[(size_t) pc] = v;
            }
            s.push_back (fromCents (JI, "Quarter-comma meantone", c, "Pure major thirds, Eb..G#"));
        }
        s.push_back (fromRatios (JI, "Partch 43-tone (just intonation)",
                                 R { {1,1},{81,80},{33,32},{21,20},{16,15},{12,11},{11,10},{10,9},{9,8},{8,7},{7,6},{32,27},{6,5},{11,9},
                                     {5,4},{14,11},{9,7},{21,16},{4,3},{27,20},{11,8},{7,5},{10,7},{16,11},{40,27},{3,2},{32,21},{14,9},
                                     {11,7},{8,5},{18,11},{5,3},{27,16},{12,7},{7,4},{16,9},{9,5},{20,11},{11,6},{15,8},{40,21},{64,33},{160,81} },
                                 "Harry Partch's 43 unequal degrees (11-limit)"));
        s.push_back (fromRatios (JI, "Harmonic series 8-16", R { {8,8},{9,8},{10,8},{11,8},{12,8},{13,8},{14,8},{15,8} }, "Harmonics 8 to 15"));

        return s;
    }();
    return scales;
}

} // namespace mm
