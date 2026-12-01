// MicroMaqam - lecture des fichiers Scala (.scl)
// Format : http://www.huygens-fokker.org/scala/scl_format.html
#pragma once

#include "Scales.h"
#include <sstream>
#include <string>

namespace mm
{

inline std::string trim (const std::string& s)
{
    const auto b = s.find_first_not_of (" \t\r\n");
    if (b == std::string::npos) return {};
    const auto e = s.find_last_not_of (" \t\r\n");
    return s.substr (b, e - b + 1);
}

// Analyse une valeur de hauteur Scala : « 350.0 » (cents), « 5/4 » ou « 2 » (ratio).
inline bool parseScalaPitch (const std::string& raw, double& centsOut)
{
    std::string tok;
    { std::istringstream iss (trim (raw)); iss >> tok; } // le texte après la valeur est un commentaire
    if (tok.empty()) return false;

    try
    {
        if (tok.find ('.') != std::string::npos)
        {
            centsOut = std::stod (tok);
            return true;
        }
        const auto slash = tok.find ('/');
        const double num = std::stod (tok.substr (0, slash));
        const double den = slash == std::string::npos ? 1.0 : std::stod (tok.substr (slash + 1));
        if (num <= 0 || den <= 0) return false;
        centsOut = ratioToCents (num / den);
        return true;
    }
    catch (...) { return false; }
}

// Retourne true si le fichier est valide. Le dernier degré du fichier devient la période.
inline bool parseScala (const std::string& text, Scale& out, std::string& error)
{
    std::istringstream in (text);
    std::string line;
    int stage = 0; // 0 = description, 1 = nombre de notes, 2 = hauteurs
    int count = 0;
    std::vector<double> pitches;
    std::string description;

    while (std::getline (in, line))
    {
        if (! line.empty() && line[0] == '!') continue;
        if (stage == 0) { description = trim (line); stage = 1; continue; }
        const std::string t = trim (line);
        if (stage == 1)
        {
            if (t.empty()) continue;
            try { count = std::stoi (t); } catch (...) { error = "Nombre de notes invalide"; return false; }
            if (count < 1 || count > 512) { error = "Nombre de notes hors limites (1..512)"; return false; }
            stage = 2; continue;
        }
        if (t.empty()) continue;
        double c = 0;
        if (! parseScalaPitch (t, c)) { error = "Hauteur illisible : " + t; return false; }
        pitches.push_back (c);
        if ((int) pitches.size() == count) break;
    }

    if (stage < 2 || (int) pitches.size() != count) { error = "Fichier incomplet"; return false; }

    const double period = pitches.back();
    if (period <= 0) { error = "Période invalide"; return false; }

    out = Scale {};
    out.category = "Personnalisée";
    out.name = description.empty() ? "Gamme Scala" : description;
    out.period = period;
    out.cents.push_back (0.0);
    for (int i = 0; i + 1 < count; ++i) out.cents.push_back (pitches[(size_t) i]);
    out.info = "Importée d'un fichier .scl (" + std::to_string (count) + " notes)";
    return true;
}

} // namespace mm
