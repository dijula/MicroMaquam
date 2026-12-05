// MicroMaqam - moteur de ré-accordage MIDI (indépendant de JUCE, sans allocation en temps réel)
//
// Trois méthodes de sortie :
//  - PitchBend : chaque note jouée reçoit son propre canal MIDI (rotation de canaux, style MPE)
//                précédée d'un pitch bend qui la décale de la bonne fraction de demi-ton.
//                Fonctionne avec quasiment tout instrument multi-canal (omni) dont on règle
//                la plage de pitch bend à la même valeur que le plugin.
//  - MtsSysex  : envoie une table MIDI Tuning Standard (SysEx temps réel « single note tuning »)
//                puis laisse passer les notes. Pour les instruments compatibles MTS.
//  - MtsEsp    : laisse passer les notes ; l'accordage est diffusé par MTS-ESP (géré par le processeur).
#pragma once

#include "Tuning.h"
#include "Ornaments.h"
#include <cstdint>
#include <cstring>

namespace mm
{

enum class OutputMode { PitchBend = 0, MtsSysex, MtsEsp };

struct MidiSink
{
    virtual ~MidiSink() = default;
    virtual void send (const uint8_t* data, int size) = 0;
};

class Retuner
{
public:
    Retuner() { reset(); }

    void reset()
    {
        for (auto& v : voices) v = Voice {};
        for (auto& ch : noteMap) for (auto& n : ch) n = kNone;
        for (auto& o : chanOffset) o = 0.0;
        for (auto& o : ornState) o = OrnVoice {};
        for (auto& o : ornOffset) o = 0.0;
        clock = 1;
        sampleClock = 0;
        lastNoteOnTime = lastNoteOffTime = -1.0e9;
        lastTargetSemis = -1.0;
        userBendSemis = 0.0;
        setupPending = true;
    }

    // --- configuration (appelée depuis le thread audio, avant process) ---
    void setTuning (const TuningTable& t) { if (t != table) { table = t; tuningVersion++; } }
    const TuningTable& getTuning() const { return table; }

    void setMode (OutputMode m)               { if (m != mode) { modeChanged = true; mode = m; setupPending = true; } }
    void setBendRange (int semis)             { semis = semis < 1 ? 1 : (semis > 96 ? 96 : semis); if (semis != bendRange) { bendRange = semis; setupPending = true; } }
    void setInputBendRange (int semis)        { inBendRange = semis < 0 ? 0 : semis; }
    void setChannels (int first, int last)    // 1..16
    {
        first = first < 1 ? 1 : (first > 16 ? 16 : first);
        last  = last  < 1 ? 1 : (last  > 16 ? 16 : last);
        if (last < first) last = first;
        if (first != chFirst || last != chLast) { chFirst = first; chLast = last; setupPending = true; }
    }
    void setSendRpn (bool b) { if (b != sendRpn) { sendRpn = b; setupPending = true; } }
    void requestSysexResend() { sysexSentVersion = -1; }
    void setSampleRate (double sr) { sampleRate = sr > 1000.0 ? sr : 48000.0; }
    void setOrnaments (const OrnamentSettings& s, const std::array<uint8_t, 128>& keyFlags)
    {
        orn = s;
        ornFlags = keyFlags;
    }
    bool ornamentsActive() const { return orn.enabled && mode == OutputMode::PitchBend; }

    // Advances time by numSamples and updates the ornaments of the notes that are held.
    // Call it regularly within a block (e.g. every 64 samples), after the MIDI events of that slice.
    void tick (int numSamples, MidiSink& out)
    {
        sampleClock += (uint64_t) numSamples;
        if (! ornamentsActive()) return;

        const double dt = numSamples / sampleRate;
        const int minGap = (int) (sampleRate * 0.003);           // at most one bend every 3 ms per channel
        for (int ch = chFirst - 1; ch <= chLast - 1; ++ch)
        {
            if (! voices[ch].active) continue;
            OrnVoice& o = ornState[ch];
            o.t += dt;
            o.sinceSend += numSamples;
            const double off = ornamentOffset (o);
            const bool settled = off == 0.0 && o.sent != 0.0;   // make sure we land exactly on pitch
            if ((std::abs (off - o.sent) > 0.003 && o.sinceSend >= minGap) || settled)
            {
                ornOffset[ch] = off;
                o.sent = off;
                o.sinceSend = 0;
                sendBend (ch, out);
            }
        }
    }

    OutputMode getMode() const { return mode; }
    int getBendRange() const { return bendRange; }

    // Doit être appelé au début de chaque bloc : envoie les messages de configuration en attente.
    void prepareBlock (MidiSink& out)
    {
        if (modeChanged)
        {
            allNotesOff (out);
            modeChanged = false;
        }
        if (setupPending)
        {
            if (mode == OutputMode::PitchBend && sendRpn) sendBendRangeRpn (out);
            setupPending = false;
        }
        if (mode == OutputMode::MtsSysex && sysexSentVersion != tuningVersion)
        {
            sendMtsSysex (out);
            sysexSentVersion = tuningVersion;
        }
    }

    // Traite un message MIDI entrant (status + données)
    void process (const uint8_t* d, int size, MidiSink& out)
    {
        if (size <= 0) return;
        const uint8_t status = d[0];
        if (status >= 0xF0 || size < 2) { out.send (d, size); return; } // SysEx, horloge... : transmis tels quels

        const int type = status & 0xF0;
        const int inCh = status & 0x0F;

        if (type == 0x90 && size >= 3 && d[2] > 0) { noteOn (inCh, d[1], d[2], out); return; }
        if (type == 0x80 || (type == 0x90 && size >= 3))   { noteOff (inCh, d[1], size >= 3 ? d[2] : 64, out); return; }

        if (mode != OutputMode::PitchBend)
        {
            out.send (d, size);
            return;
        }

        switch (type)
        {
            case 0xE0: // pitch bend de l'utilisateur : combiné au décalage de chaque canal
            {
                const int v = (size >= 3 ? (d[2] << 7) | d[1] : 8192) - 8192;
                userBendSemis = (double) v / 8192.0 * inBendRange;
                for (int ch = chFirst; ch <= chLast; ++ch) sendBend (ch - 1, out);
                return;
            }
            case 0xA0: // aftertouch polyphonique : routé vers le canal de la note
            {
                const uint8_t m = noteMap[inCh][d[1] & 0x7F];
                if (m == kNone || m == kMuted || size < 3) return;
                const Voice& v = voices[m];
                uint8_t msg[3] = { (uint8_t) (0xA0 | m), v.outNote, d[2] };
                out.send (msg, 3);
                return;
            }
            case 0xB0:
            {
                if (size >= 3 && (d[1] == 120 || d[1] == 123)) { allNotesOff (out); return; }
                if (size >= 3 && d[1] == 1) modWheel = d[2] / 127.0;   // expressive control of the ornaments
                if (size >= 3 && d[1] == 2) breath   = d[2] / 127.0;
                broadcast (d, size, out);
                return;
            }
            default: // pression de canal, program change : diffusés sur tous les canaux
                broadcast (d, size, out);
                return;
        }
    }

    void allNotesOff (MidiSink& out)
    {
        for (int ch = 0; ch < 16; ++ch)
        {
            Voice& v = voices[ch];
            if (v.active)
            {
                uint8_t m[3] = { (uint8_t) (0x80 | ch), v.outNote, 0 };
                out.send (m, 3);
            }
            v.active = false;
        }
        for (int ch = 0; ch < 16; ++ch)
        {
            uint8_t sus[3] = { (uint8_t) (0xB0 | ch), 64, 0 };
            uint8_t ano[3] = { (uint8_t) (0xB0 | ch), 123, 0 };
            out.send (sus, 3);
            out.send (ano, 3);
        }
        for (auto& c : noteMap) for (auto& n : c) n = kNone;
    }

    // ---- utilitaires publics (testés) ----
    static int bendValue (double semis, int range)
    {
        long v = 8192 + std::lround (semis / range * 8192.0);
        return (int) (v < 0 ? 0 : (v > 16383 ? 16383 : v));
    }

    // Encode une hauteur MIDI fractionnaire au format MTS (xx yy zz)
    static void mtsFrequencyBytes (double semis, uint8_t out3[3])
    {
        if (semis < 0) semis = 0;
        int xx = (int) std::floor (semis);
        long frac = std::lround ((semis - xx) * 16384.0);
        if (frac >= 16384) { xx += 1; frac = 0; }
        if (xx > 127) { xx = 127; frac = 16382; }
        if (xx == 127 && frac > 16382) frac = 16382; // 7F 7F 7F est réservé (« pas de changement »)
        out3[0] = (uint8_t) xx;
        out3[1] = (uint8_t) ((frac >> 7) & 0x7F);
        out3[2] = (uint8_t) (frac & 0x7F);
    }

    // Construit les 2 messages SysEx (64 touches chacun). Retourne la taille de chaque message.
    static int buildMtsSysex (const TuningTable& t, int firstKey, uint8_t* buf /* >= 6+1+64*4+1 */)
    {
        int i = 0;
        buf[i++] = 0xF0; buf[i++] = 0x7F; buf[i++] = 0x7F; // temps réel universel, tous les appareils
        buf[i++] = 0x08; buf[i++] = 0x02;                   // MIDI Tuning, single note tuning change
        buf[i++] = 0x00;                                    // programme d'accordage 0
        buf[i++] = 64;                                      // nombre de touches
        for (int k = firstKey; k < firstKey + 64; ++k)
        {
            buf[i++] = (uint8_t) k;
            mtsFrequencyBytes (t.semis[(size_t) k], buf + i);
            i += 3;
        }
        buf[i++] = 0xF7;
        return i;
    }

    // Informations pour l'interface
    int activeVoices() const { int n = 0; for (auto& v : voices) n += v.active ? 1 : 0; return n; }

private:
    static constexpr uint8_t kNone = 0xFF, kMuted = 0xFE;

    struct Voice
    {
        bool active = false;
        uint8_t inCh = 0, inNote = 0, outNote = 0;
        uint64_t stamp = 0;      // moment du note-on (actif) ou du note-off (libre)
    };

    void sendBend (int ch, MidiSink& out)
    {
        const int v = bendValue (chanOffset[ch] + userBendSemis + ornOffset[ch], bendRange);
        uint8_t m[3] = { (uint8_t) (0xE0 | ch), (uint8_t) (v & 0x7F), (uint8_t) ((v >> 7) & 0x7F) };
        out.send (m, 3);
    }

    void broadcast (const uint8_t* d, int size, MidiSink& out)
    {
        uint8_t m[3] = { 0, 0, 0 };
        const int n = size > 3 ? 3 : size;
        std::memcpy (m, d, (size_t) n);
        for (int ch = chFirst; ch <= chLast; ++ch)
        {
            m[0] = (uint8_t) ((d[0] & 0xF0) | (ch - 1));
            out.send (m, n);
        }
    }

    void sendBendRangeRpn (MidiSink& out)
    {
        for (int ch = chFirst - 1; ch <= chLast - 1; ++ch)
        {
            const uint8_t s = (uint8_t) (0xB0 | ch);
            const uint8_t msgs[6][3] = { { s, 101, 0 }, { s, 100, 0 }, { s, 6, (uint8_t) bendRange }, { s, 38, 0 },
                                         { s, 101, 127 }, { s, 100, 127 } };
            for (auto& m : msgs) out.send (m, 3);
            chanOffset[ch] = 0.0;
            ornOffset[ch] = 0.0;
            sendBend (ch, out);
        }
    }

    void sendMtsSysex (MidiSink& out)
    {
        uint8_t buf[300];
        int n = buildMtsSysex (table, 0, buf);  out.send (buf, n);
        n = buildMtsSysex (table, 64, buf);     out.send (buf, n);
    }

    // Returns the channel for a new note. If every channel is busy, the oldest note is stolen:
    // its note-off is sent by the caller AFTER the new note-on, so a mono/legato synth does not retrigger.
    int pickChannel (bool& stolen, uint8_t& stolenNote)
    {
        stolen = false;
        int best = -1; uint64_t bestStamp = UINT64_MAX;
        // 1) free channel released the longest ago (keeps release tails in tune)
        for (int ch = chFirst - 1; ch <= chLast - 1; ++ch)
            if (! voices[ch].active && voices[ch].stamp < bestStamp) { best = ch; bestStamp = voices[ch].stamp; }
        if (best >= 0) return best;
        // 2) otherwise steal the oldest note
        for (int ch = chFirst - 1; ch <= chLast - 1; ++ch)
            if (voices[ch].stamp < bestStamp) { best = ch; bestStamp = voices[ch].stamp; }
        Voice& v = voices[best];
        noteMap[v.inCh][v.inNote] = kNone;
        v.active = false;
        stolen = true;
        stolenNote = v.outNote;
        return best;
    }

    void noteOn (int inCh, uint8_t note, uint8_t vel, MidiSink& out)
    {
        note &= 0x7F;
        if (noteMap[inCh][note] != kNone) noteOff (inCh, note, 0, out); // re-déclenchement

        if (table.muted[note]) { noteMap[inCh][note] = kMuted; return; }

        if (mode != OutputMode::PitchBend)
        {
            uint8_t m[3] = { (uint8_t) (0x90 | inCh), note, vel };
            noteMap[inCh][note] = (uint8_t) inCh;
            out.send (m, 3);
            return;
        }

        const double target = table.semis[note];
        long outNote = std::lround (target);
        if (outNote < 0) outNote = 0;
        if (outNote > 127) outNote = 127;
        double offset = target - (double) outNote;
        if (offset >  bendRange) offset =  bendRange;
        if (offset < -bendRange) offset = -bendRange;

        const int heldBefore = activeVoices();
        bool stolen = false; uint8_t stolenNote = 0;
        const int ch = pickChannel (stolen, stolenNote);
        Voice& v = voices[ch];
        v.active = true; v.inCh = (uint8_t) inCh; v.inNote = note; v.outNote = (uint8_t) outNote; v.stamp = clock++;
        noteMap[inCh][note] = (uint8_t) ch;

        // Same MIDI note as the stolen one (two keys of a microtonal scale can share a MIDI note with
        // different bends): its note-off must come first, or the synth would keep a hanging note.
        const bool sameNote = stolen && stolenNote == (uint8_t) outNote;
        if (sameNote)
        {
            uint8_t off[3] = { (uint8_t) (0x80 | ch), stolenNote, 0 };
            out.send (off, 3);
        }
        chanOffset[ch] = offset;
        startOrnament (ch, note, target, heldBefore);
        sendBend (ch, out);
        uint8_t m[3] = { (uint8_t) (0x90 | ch), (uint8_t) outNote, vel };
        out.send (m, 3);
        if (stolen && ! sameNote)   // different note: note-on first, so a mono/legato synth does not retrigger
        {
            uint8_t off[3] = { (uint8_t) (0x80 | ch), stolenNote, 0 };
            out.send (off, 3);
        }
    }

    // ---------------- ornaments ----------------
    struct OrnVoice
    {
        double t = 0.0;           // seconds since note-on
        double glideFrom = 0.0;   // meend: starting offset (semitones), decays to 0
        double glideDur = 0.0;
        double kanOffset = 0.0;   // kan: grace-note offset (semitones)
        double kanDur = 0.0;
        double upper = 1.0;       // distance to the next scale degree above (semitones)
        uint8_t flags = 0;        // kOrnAndolan / kOrnVibrato
        double sent = 0.0;        // last ornament offset sent
        int sinceSend = 0;
    };

    double expression() const
    {
        switch (orn.expressive)
        {
            case 1: return modWheel;
            case 2: return breath;
            case 3: return modWheel > breath ? modWheel : breath;
            default: return 0.0;
        }
    }

    double amount() const
    {
        const double e = expression();
        const double a = orn.autoAmount + e * (1.0 - orn.autoAmount);
        return a < 0.0 ? 0.0 : (a > 1.0 ? 1.0 : a);
    }

    double upperNeighbour (int key) const
    {
        const double here = table.semis[(size_t) key];
        for (int k = key + 1; k < 128 && k <= key + 14; ++k)
            if (! table.muted[(size_t) k] && table.degree[(size_t) k] >= 0 && table.semis[(size_t) k] > here + 0.05)
                return table.semis[(size_t) k] - here;
        return 1.0;
    }

    void startOrnament (int ch, int key, double target, int heldBefore)
    {
        OrnVoice o;
        ornOffset[ch] = 0.0;
        const double now = (double) sampleClock / sampleRate;
        const double sinceOn  = now - lastNoteOnTime;
        const double prev = lastTargetSemis;
        lastNoteOnTime = now;
        lastTargetSemis = target;
        if (! ornamentsActive()) { ornState[ch] = o; return; }

        const StyleParams sp = styleParams (orn.style);
        const double a = amount();
        o.flags = ornFlags[(size_t) key];
        o.upper = upperNeighbour (key);

        const bool chord = sinceOn < 0.04;                                    // notes struck together
        // meend only when the notes really overlap (new key pressed before the previous one is released)
        const bool legato = prev >= 0.0 && ! chord && heldBefore == 1;
        // meend is a deliberate gesture: legato notes glide only from 30 % amount (auto + wheel / breath)
        if (orn.meend && legato && a >= 0.3 && std::abs (prev - target) > 0.01)
        {
            o.glideFrom = prev - target;                                      // start on the previous pitch
            o.glideDur = orn.glideMs / 1000.0;
        }
        else if (orn.kan && ! chord && (o.flags & kOrnKan))
        {
            // kan: only on the traditional degrees of the mode, played with the wheel / breath
            // (the auto amount does not trigger it; without expressive control the auto amount is used)
            const double k = orn.expressive == 0 ? orn.autoAmount : expression();
            if (k >= 0.15)
            {
                o.kanOffset = o.upper;                                        // touch the degree above first
                o.kanDur = sp.kanMs / 1000.0 * (0.6 + 0.4 * k);
            }
        }
        ornState[ch] = o;
        ornOffset[ch] = ornamentOffset (ornState[ch]);
        ornState[ch].sent = ornOffset[ch];
    }

    double ornamentOffset (const OrnVoice& o) const
    {
        const StyleParams sp = styleParams (orn.style);
        double off = 0.0;
        const double t = o.t;
        constexpr double twoPi = 6.283185307179586;

        if (o.glideDur > 0.0 && t < o.glideDur)                              // meend: smooth S-curve
        {
            const double x = t / o.glideDur;
            off += o.glideFrom * (1.0 - x * x * (3.0 - 2.0 * x));
        }
        if (o.kanDur > 0.0 && t < o.kanDur + 0.015)                          // kan: grace note, 15 ms slide down
        {
            const double r = t <= o.kanDur ? 1.0 : 1.0 - (t - o.kanDur) / 0.015;
            off += o.kanOffset * r;
        }

        const double a = amount();
        const double start = sp.oscDelayMs / 1000.0;
        if (t > start && a > 0.0)
        {
            const double tt = t - start;
            const double fade = tt < 0.3 ? tt / 0.3 : 1.0;
            if (orn.andolan && (o.flags & kOrnAndolan))                       // andolan: slow swing, mostly below the note
                off += sp.oscDepth * a * fade * (0.5 * std::sin (twoPi * sp.oscRateHz * tt) - 0.4);
            if (o.flags & kOrnVibrato)                                        // vibrato on microtonal degrees
                off += sp.oscDepth * a * fade * std::sin (twoPi * sp.oscRateHz * tt);
            if (orn.gamak && a > 0.7)                                         // gamak: strong swing up to the next degree
            {
                const double g = (a - 0.7) / 0.3;
                off += g * fade * o.upper * 0.5 * (1.0 - std::cos (twoPi * sp.gamakRateHz * tt));
            }
        }
        return off;
    }

    void noteOff (int inCh, uint8_t note, uint8_t vel, MidiSink& out)
    {
        note &= 0x7F;
        const uint8_t m = noteMap[inCh][note];
        noteMap[inCh][note] = kNone;
        if (m == kMuted) return;

        if (m == kNone)
        {
            // note inconnue (ex. jouée avant l'insertion du plugin) : on la transmet telle quelle
            if (mode != OutputMode::PitchBend) { uint8_t msg[3] = { (uint8_t) (0x80 | inCh), note, vel }; out.send (msg, 3); }
            return;
        }

        if (mode != OutputMode::PitchBend)
        {
            uint8_t msg[3] = { (uint8_t) (0x80 | m), note, vel };
            out.send (msg, 3);
            return;
        }

        Voice& v = voices[m];
        uint8_t msg[3] = { (uint8_t) (0x80 | m), v.outNote, vel };
        out.send (msg, 3);
        v.active = false;
        v.stamp = clock++;
        lastNoteOffTime = (double) sampleClock / sampleRate;
    }

    TuningTable table {};
    long tuningVersion = 0, sysexSentVersion = -1;
    OutputMode mode = OutputMode::PitchBend;
    bool modeChanged = false, setupPending = true, sendRpn = true;
    int bendRange = 2, inBendRange = 2, chFirst = 2, chLast = 16;

    Voice voices[16];
    uint8_t noteMap[16][128];
    double chanOffset[16];
    double ornOffset[16] {};
    OrnVoice ornState[16];
    double userBendSemis = 0.0;
    uint64_t clock = 1;

    OrnamentSettings orn;
    std::array<uint8_t, 128> ornFlags {};
    double sampleRate = 48000.0;
    uint64_t sampleClock = 0;
    double lastNoteOnTime = -1.0e9, lastNoteOffTime = -1.0e9;   // seconds
    double lastTargetSemis = -1.0;
    double modWheel = 0.0, breath = 0.0;
};

} // namespace mm
