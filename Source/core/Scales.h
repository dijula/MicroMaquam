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

        const char* EQ = "Divisions égales de l'octave";
        s.push_back (edo (EQ, 12, "12-EDO (tempérament égal standard)", "12 demi-tons égaux de 100 cents"));
        s.push_back (edo (EQ, 24, "24-EDO - quarts de ton", "1 touche = 1/4 de ton (50 cents)"));
        s.push_back (edo (EQ, 43, "43-EDO (mérides de Sauveur)", "Octave divisée en 43 parties égales (27,9 cents)"));
        s.push_back (edo (EQ, 53, "53-EDO (commas de Holder, théorie turque)", "53 commas égaux de 22,64 cents"));
        s.push_back (edo (EQ, 72, "72-EDO - douzièmes de ton", "Sixièmes de demi-ton (16,67 cents)"));
        s.push_back (edo (EQ, 19, "19-EDO", "63,2 cents par pas"));
        s.push_back (edo (EQ, 22, "22-EDO", "54,5 cents par pas"));
        s.push_back (edo (EQ, 31, "31-EDO (Huygens / Fokker)", "38,7 cents par pas"));
        s.push_back (edo (EQ, 36, "36-EDO - tiers de ton", "33,3 cents par pas"));
        s.push_back (edo (EQ, 41, "41-EDO", "29,3 cents par pas"));
        s.push_back (edo (EQ, 48, "48-EDO - huitièmes de ton", "25 cents par pas"));
        s.push_back (edo (EQ, 17, "17-EDO", "70,6 cents par pas"));
        s.push_back (edo (EQ, 5,  "5-EDO (slendro approché)", "240 cents par pas"));
        s.push_back (edo (EQ, 7,  "7-EDO (gamme thaï approchée)", "171,4 cents par pas"));
        s.push_back (edo (EQ, 13, "Bohlen-Pierce (13 divisions de la tritave 3:1)", "Période = 3:1 (1902 cents), pas de 146,3 cents", ratioToCents (3.0)));

        const char* AR = "Maqamat arabes (quarts de ton)";
        s.push_back (fromCents (AR, "Rast",       { 0, 200, 350, 500, 700, 900, 1050 }, "Do Ré Mi(demi-bémol) Fa Sol La Si(demi-bémol)"));
        s.push_back (fromCents (AR, "Bayati",     { 0, 150, 300, 500, 700, 800, 1000 }, "Ré Mi(demi-bémol) Fa Sol La Sib Do"));
        s.push_back (fromCents (AR, "Husayni",    { 0, 150, 300, 500, 700, 850, 1000 }, "Bayati avec 6e demi-bémol"));
        s.push_back (fromCents (AR, "Saba",       { 0, 150, 300, 400, 700, 800, 1000 }, "Ré Mi(demi-bémol) Fa Solb La Sib Do"));
        s.push_back (fromCents (AR, "Saba Zamzam",{ 0, 100, 300, 400, 700, 800, 1000 }, "Saba sans quart de ton"));
        s.push_back (fromCents (AR, "Hijaz",      { 0, 100, 400, 500, 700, 800, 1000 }, "Ré Mib Fa# Sol La Sib Do"));
        s.push_back (fromCents (AR, "Hijazkar",   { 0, 100, 400, 500, 700, 800, 1100 }, "Double hijaz"));
        s.push_back (fromCents (AR, "Sikah",      { 0, 150, 350, 550, 700, 850, 1050 }, "Sur Mi(demi-bémol)"));
        s.push_back (fromCents (AR, "Huzam",      { 0, 150, 350, 450, 750, 850, 1050 }, "Sikah + jins hijaz"));
        s.push_back (fromCents (AR, "Iraq",       { 0, 150, 350, 500, 650, 850, 1050 }, "Sur Si(demi-bémol)"));
        s.push_back (fromCents (AR, "Suznak",     { 0, 200, 350, 500, 700, 800, 1100 }, "Rast + hijaz sur la quinte"));
        s.push_back (fromCents (AR, "Nahawand",   { 0, 200, 300, 500, 700, 800, 1100 }, "Mineur (harmonique en montée)"));
        s.push_back (fromCents (AR, "Kurd",       { 0, 100, 300, 500, 700, 800, 1000 }, "Ré Mib Fa Sol La Sib Do"));
        s.push_back (fromCents (AR, "Ajam",       { 0, 200, 400, 500, 700, 900, 1100 }, "Majeur"));
        s.push_back (fromCents (AR, "Nawa Athar", { 0, 200, 300, 600, 700, 800, 1100 }, "Do Ré Mib Fa# Sol Lab Si"));
        s.push_back (fromCents (AR, "Nakriz",     { 0, 200, 300, 600, 700, 900, 1000 }, "Do Ré Mib Fa# Sol La Sib"));

        const char* TR = "Makamlar turcs (commas de Holder, 53/oct.)";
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

        const char* FA = "Dastgah persans (koron ~ 3/4 de ton)";
        s.push_back (fromCents (FA, "Shur",      { 0, 150, 300, 500, 700, 800, 1000 }, "Ré Mi(koron) Fa Sol La(koron/bémol) Sib Do"));
        s.push_back (fromCents (FA, "Chahargah", { 0, 150, 400, 500, 700, 850, 1100 }, "Do Ré(koron) Mi Fa Sol La(koron) Si"));
        s.push_back (fromCents (FA, "Homayun",   { 0, 150, 400, 500, 700, 800, 1000 }, "Sol La(koron) Si Do Ré Mib Fa"));
        s.push_back (fromCents (FA, "Esfahan",   { 0, 200, 300, 500, 700, 850, 1100 }, "Ré Mi Fa Sol La Si(koron) Do#"));

        const char* IN = "Inde - thaats (intonation juste)";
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

        const char* IR = "Inde - shrutis & ragas";
        s.push_back (fromRatios (IR, "22 shrutis", R { {1,1},{256,243},{16,15},{10,9},{9,8},{32,27},{6,5},{5,4},{81,64},{4,3},{27,20},
                                                     {45,32},{729,512},{3,2},{128,81},{8,5},{5,3},{27,16},{16,9},{9,5},{15,8},{243,128} },
                                 "Les 22 shrutis classiques (1 touche = 1 shruti)"));
        s.push_back (fromRatios (IR, "Darbari Kanada", R { {1,1},{9,8},{32,27},{4,3},{3,2},{128,81},{16,9} }, "ga et dha ati-komal (très bas)"));
        s.push_back (fromRatios (IR, "Bhupali",  R { {1,1},{9,8},{5,4},{3,2},{5,3} }, "Pentatonique majeure"));
        s.push_back (fromRatios (IR, "Malkauns", R { {1,1},{6,5},{4,3},{8,5},{16,9} }, "Pentatonique : Sa ga ma dha ni"));

        const char* JI = "Intonations justes & historiques";
        s.push_back (fromRatios (JI, "Pythagoricien (12)", R { {1,1},{256,243},{9,8},{32,27},{81,64},{4,3},{729,512},{3,2},{128,81},{27,16},{16,9},{243,128} }, "Quintes pures 3:2"));
        s.push_back (fromRatios (JI, "Intonation juste 5-limite (12)", R { {1,1},{16,15},{9,8},{6,5},{5,4},{4,3},{45,32},{3,2},{8,5},{5,3},{9,5},{15,8} }, "Tierces pures 5:4"));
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
            s.push_back (fromCents (JI, "Mésotonique 1/4 de comma", c, "Tierces majeures pures, Mib..Sol#"));
        }
        s.push_back (fromRatios (JI, "Partch 43 tons (intonation juste)",
                                 R { {1,1},{81,80},{33,32},{21,20},{16,15},{12,11},{11,10},{10,9},{9,8},{8,7},{7,6},{32,27},{6,5},{11,9},
                                     {5,4},{14,11},{9,7},{21,16},{4,3},{27,20},{11,8},{7,5},{10,7},{16,11},{40,27},{3,2},{32,21},{14,9},
                                     {11,7},{8,5},{18,11},{5,3},{27,16},{12,7},{7,4},{16,9},{9,5},{20,11},{11,6},{15,8},{40,21},{64,33},{160,81} },
                                 "Les 43 degrés inégaux de Harry Partch (11-limite)"));
        s.push_back (fromRatios (JI, "Série harmonique 8-16", R { {8,8},{9,8},{10,8},{11,8},{12,8},{13,8},{14,8},{15,8} }, "Harmoniques 8 à 15"));

        return s;
    }();
    return scales;
}

} // namespace mm
