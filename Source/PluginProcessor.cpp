#include "PluginProcessor.h"
#include "PluginEditor.h"

#if MICROMAQAM_MTS_ESP
 #include "libMTSMaster.h"
#endif

namespace
{
    // Adaptateur MidiSink -> juce::MidiBuffer
    struct BufferSink : mm::MidiSink
    {
        juce::MidiBuffer& buf;
        int pos = 0;
        explicit BufferSink (juce::MidiBuffer& b) : buf (b) {}
        void send (const uint8_t* d, int n) override { buf.addEvent (d, n, pos); }
    };

    juce::String utf8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }
}

juce::StringArray MicroMaqamProcessor::noteNames()
{
    juce::StringArray a;
    for (auto* n : { "Do", "Do#", "Ré", "Mib", "Mi", "Fa", "Fa#", "Sol", "Lab", "La", "Sib", "Si" })
        a.add (juce::String::fromUTF8 (n));
    return a;
}

int MicroMaqamProcessor::customScaleIndex() { return (int) mm::builtinScales().size(); }

juce::AudioProcessorValueTreeState::ParameterLayout MicroMaqamProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    StringArray scaleNames;
    for (auto& s : mm::builtinScales()) scaleNames.add (utf8 (s.name));
    scaleNames.add (String::fromUTF8 ("Personnalisée (fichier .scl)"));

    const int rastIndex = [] {
        auto& all = mm::builtinScales();
        for (size_t i = 0; i < all.size(); ++i) if (all[i].name == "Rast") return (int) i;
        return 0;
    }();

    auto choice = [&] (const char* id, const char* name, StringArray items, int def)
    {
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, String::fromUTF8 (name), items, def));
    };

    choice (ParamIDs::scale, "Gamme", scaleNames, rastIndex);
    choice (ParamIDs::root, "Note fondamentale", noteNames(), 0);
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::rootFine, 1 }, String::fromUTF8 ("Fondamentale fine (cents)"),
                                                       NormalisableRange<float> (-100.0f, 100.0f, 0.1f), 0.0f));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::refA, 1 }, String::fromUTF8 ("Diapason La (Hz)"),
                                                       NormalisableRange<float> (400.0f, 480.0f, 0.1f), 440.0f));
    choice (ParamIDs::mapping, "Disposition clavier",
            StringArray { "Auto", String::fromUTF8 ("Clavier 12 notes (ré-accorde chaque touche)"), String::fromUTF8 ("Séquentiel (1 touche = 1 degré)") }, 0);
    choice (ParamIDs::unmapped, "Touches hors gamme",
            StringArray { String::fromUTF8 ("Jouer en 12-TET"), "Muettes", String::fromUTF8 ("Degré le plus proche") }, 0);
    choice (ParamIDs::output, "Méthode de sortie",
            StringArray { String::fromUTF8 ("Pitch bend multicanal (MPE)"), "MIDI Tuning Standard (SysEx)", "MTS-ESP" }, 0);
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { ParamIDs::bendRange, 1 }, String::fromUTF8 ("Plage pitch bend instrument (demi-tons)"), 1, 96, 2));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { ParamIDs::pbIn, 1 }, String::fromUTF8 ("Plage molette pitch bend (demi-tons)"), 0, 24, 2));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { ParamIDs::chFirst, 1 }, String::fromUTF8 ("Premier canal"), 1, 16, 2));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { ParamIDs::chLast, 1 }, String::fromUTF8 ("Dernier canal"), 1, 16, 16));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::sendRpn, 1 }, String::fromUTF8 ("Envoyer la plage de bend (RPN)"), true));
    return layout;
}

MicroMaqamProcessor::MicroMaqamProcessor()
   #if MICROMAQAM_INSTRUMENT
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
   #else
    : AudioProcessor (BusesProperties()),
   #endif
      apvts (*this, nullptr, "MicroMaqam", createLayout())
{
    customScale = mm::Scale { "Personnalisée", "Aucun fichier .scl importé (12-EDO)", {}, 1200.0, "Importez un fichier Scala" };
    for (int i = 0; i < 12; ++i) customScale.cents.push_back (i * 100.0);
    startTimerHz (4);
}

MicroMaqamProcessor::~MicroMaqamProcessor()
{
    stopTimer();
   #if MICROMAQAM_MTS_ESP
    if (mtsRegistered) MTS_DeregisterMaster();
   #endif
}

void MicroMaqamProcessor::prepareToPlay (double, int)
{
    outBuffer.ensureSize (16384);
    retuner.reset();
    retuner.requestSysexResend();
}

mm::TuningParams MicroMaqamProcessor::getTuningParams() const
{
    mm::TuningParams p;
    p.rootPc = (int) apvts.getRawParameterValue (ParamIDs::root)->load();
    p.rootOffsetCents = apvts.getRawParameterValue (ParamIDs::rootFine)->load();
    p.refA = apvts.getRawParameterValue (ParamIDs::refA)->load();
    p.mapping = (mm::Mapping) (int) apvts.getRawParameterValue (ParamIDs::mapping)->load();
    p.unmapped = (mm::Unmapped) (int) apvts.getRawParameterValue (ParamIDs::unmapped)->load();
    return p;
}

mm::Scale MicroMaqamProcessor::getCurrentScale() const
{
    const int idx = (int) apvts.getRawParameterValue (ParamIDs::scale)->load();
    if (idx >= 0 && idx < customScaleIndex()) return mm::builtinScales()[(size_t) idx];
    const juce::SpinLock::ScopedLockType sl (customLock);
    return customScale;
}

mm::TuningTable MicroMaqamProcessor::computeCurrentTuning() const
{
    return mm::computeTuning (getCurrentScale(), getTuningParams());
}

juce::String MicroMaqamProcessor::getCustomScaleName() const
{
    const juce::SpinLock::ScopedLockType sl (customLock);
    return utf8 (customScale.name);
}

bool MicroMaqamProcessor::importScala (const juce::File& file, juce::String& error)
{
    mm::Scale s;
    std::string err;
    if (! mm::parseScala (file.loadFileAsString().toStdString(), s, err))
    {
        error = utf8 (err);
        return false;
    }
    if (s.name.empty() || s.name == "Gamme Scala") s.name = file.getFileNameWithoutExtension().toStdString();
    {
        const juce::SpinLock::ScopedLockType sl (customLock);
        customScale = std::move (s);
    }
    ++customVersion;
    if (auto* p = apvts.getParameter (ParamIDs::scale))
        p->setValueNotifyingHost (p->convertTo0to1 ((float) customScaleIndex()));
    return true;
}

void MicroMaqamProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer& m)  { processAny (b, m); }
void MicroMaqamProcessor::processBlock (juce::AudioBuffer<double>& b, juce::MidiBuffer& m) { processAny (b, m); }

template <typename Sample>
void MicroMaqamProcessor::processAny (juce::AudioBuffer<Sample>& audio, juce::MidiBuffer& midi)
{
    audio.clear();

    // --- gamme courante (sans allocation sauf juste après un import) ---
    const int idx = (int) apvts.getRawParameterValue (ParamIDs::scale)->load();
    const mm::Scale* scale = nullptr;
    if (idx >= 0 && idx < customScaleIndex())
        scale = &mm::builtinScales()[(size_t) idx];
    else
    {
        const int v = customVersion.load();
        if (v != audioCustomVersion)
        {
            const juce::SpinLock::ScopedTryLockType tl (customLock);
            if (tl.isLocked()) { audioCustomScale = customScale; audioCustomVersion = v; }
        }
        scale = audioCustomScale.cents.empty() ? &mm::builtinScales()[0] : &audioCustomScale;
    }

    retuner.setTuning (mm::computeTuning (*scale, getTuningParams()));
    retuner.setMode ((mm::OutputMode) (int) apvts.getRawParameterValue (ParamIDs::output)->load());
    retuner.setBendRange ((int) apvts.getRawParameterValue (ParamIDs::bendRange)->load());
    retuner.setInputBendRange ((int) apvts.getRawParameterValue (ParamIDs::pbIn)->load());
    retuner.setChannels ((int) apvts.getRawParameterValue (ParamIDs::chFirst)->load(),
                         (int) apvts.getRawParameterValue (ParamIDs::chLast)->load());
    retuner.setSendRpn (apvts.getRawParameterValue (ParamIDs::sendRpn)->load() > 0.5f);

    // renvoi de la table MTS au démarrage du transport ou sur demande
    bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            playing = pos->getIsPlaying();
    if ((playing && ! wasPlaying) || resendRequested.exchange (false))
        retuner.requestSysexResend();
    wasPlaying = playing;

    outBuffer.clear();
    BufferSink sink (outBuffer);
    retuner.prepareBlock (sink);

    for (const auto meta : midi)
    {
        sink.pos = meta.samplePosition;
        retuner.process (meta.data, meta.numBytes, sink);
    }

    midi.swapWith (outBuffer);
    activeVoices = retuner.activeVoices();
}

// ---------------- MTS-ESP (thread message) ----------------

bool MicroMaqamProcessor::mtsLibraryInstalled()
{
   #if JUCE_WINDOWS
    return juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory)
               .getChildFile ("Common Files/MTS-ESP/LIBMTS.dll").existsAsFile();
   #elif JUCE_MAC
    return juce::File ("/Library/Application Support/MTS-ESP/libMTS.dylib").existsAsFile();
   #else
    return juce::File ("/usr/local/lib/libMTS.so").existsAsFile();
   #endif
}

void MicroMaqamProcessor::timerCallback() { updateMtsEsp(); }

void MicroMaqamProcessor::updateMtsEsp()
{
   #if MICROMAQAM_MTS_ESP
    const bool wanted = (int) apvts.getRawParameterValue (ParamIDs::output)->load() == (int) mm::OutputMode::MtsEsp;

    if (! wanted)
    {
        if (mtsRegistered) { MTS_DeregisterMaster(); mtsRegistered = false; }
        mtsOtherMaster = false;
        mtsTableValid = false;
        return;
    }

    if (! mtsRegistered)
    {
        if (! mtsLibraryInstalled()) return;
        if (! MTS_CanRegisterMaster()) { mtsOtherMaster = true; return; }
        MTS_RegisterMaster();
        mtsRegistered = true;
        mtsOtherMaster = false;
        mtsTableValid = false;
    }

    const auto t = computeCurrentTuning();
    if (! mtsTableValid || t != lastMtsTable)
    {
        MTS_SetNoteTunings (t.freq.data());
        for (int k = 0; k < 128; ++k)
            MTS_FilterNote (t.muted[(size_t) k], (char) k, -1);
        const auto sc = getCurrentScale();
        MTS_SetScaleName (sc.name.c_str());
        MTS_SetPeriodRatio (std::pow (2.0, sc.period / 1200.0));
        lastMtsTable = t;
        mtsTableValid = true;
    }
   #endif
}

juce::String MicroMaqamProcessor::getStatusText() const
{
    const auto mode = (mm::OutputMode) (int) apvts.getRawParameterValue (ParamIDs::output)->load();
    const int range = (int) apvts.getRawParameterValue (ParamIDs::bendRange)->load();
    const int a = (int) apvts.getRawParameterValue (ParamIDs::chFirst)->load();
    const int b = juce::jmax (a, (int) apvts.getRawParameterValue (ParamIDs::chLast)->load());

    switch (mode)
    {
        case mm::OutputMode::PitchBend:
            return juce::String::fromUTF8 ("Pitch bend multicanal : canaux ") + juce::String (a) + juce::String::fromUTF8 ("–") + juce::String (b)
                 + juce::String::fromUTF8 (". Réglez la plage de pitch bend de l'instrument sur ±") + juce::String (range)
                 + juce::String::fromUTF8 (" demi-tons (ou activez son mode MPE). Polyphonie max : ") + juce::String (b - a + 1)
                 + juce::String::fromUTF8 (" notes. Notes actives : ") + juce::String (getActiveVoices());
        case mm::OutputMode::MtsSysex:
            return juce::String::fromUTF8 ("La table MIDI Tuning Standard est envoyée à chaque changement et au lancement de la lecture. "
                                           "L'instrument doit accepter le SysEx MTS (Surge XT, Pianoteq, Kontakt scripté, synthés matériels...).");
        case mm::OutputMode::MtsEsp:
           #if MICROMAQAM_MTS_ESP
            if (mtsRegistered)
                return juce::String::fromUTF8 ("MTS-ESP : maître actif, ") + juce::String (MTS_GetNumClients())
                     + juce::String::fromUTF8 (" instrument(s) client(s) connecté(s). Tous les plugins compatibles MTS-ESP du projet suivent cette gamme.");
            if (! mtsLibraryInstalled())
                return juce::String::fromUTF8 ("Bibliothèque MTS-ESP introuvable : installez « MTS-ESP Mini » (gratuit, oddsound.com) puis rechargez le plugin.");
            if (mtsOtherMaster)
                return juce::String::fromUTF8 ("Un autre maître MTS-ESP est déjà actif dans cette session (une seule instance peut piloter l'accordage).");
            return juce::String::fromUTF8 ("Connexion à MTS-ESP...");
           #else
            return juce::String::fromUTF8 ("Cette version a été compilée sans MTS-ESP.");
           #endif
    }
    return {};
}

// ---------------- état ----------------

void MicroMaqamProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    juce::ValueTree custom ("CustomScale");
    {
        const juce::SpinLock::ScopedLockType sl (customLock);
        custom.setProperty ("name", utf8 (customScale.name), nullptr);
        custom.setProperty ("period", customScale.period, nullptr);
        juce::StringArray cents;
        for (double c : customScale.cents) cents.add (juce::String (c, 6));
        custom.setProperty ("cents", cents.joinIntoString (" "), nullptr);
    }
    state.removeChild (state.getChildWithName ("CustomScale"), nullptr);
    state.appendChild (custom, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void MicroMaqamProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr) return;
    auto state = juce::ValueTree::fromXml (*xml);
    if (! state.hasType (apvts.state.getType())) return;

    auto custom = state.getChildWithName ("CustomScale");
    if (custom.isValid())
    {
        mm::Scale s;
        s.category = "Personnalisée";
        s.name = custom.getProperty ("name").toString().toStdString();
        s.period = (double) custom.getProperty ("period", 1200.0);
        juce::StringArray cents;
        cents.addTokens (custom.getProperty ("cents").toString(), " ", "");
        cents.removeEmptyStrings();
        for (auto& c : cents) s.cents.push_back (c.getDoubleValue());
        if (! s.cents.empty() && s.period > 0)
        {
            const juce::SpinLock::ScopedLockType sl (customLock);
            customScale = std::move (s);
        }
        ++customVersion;
    }
    apvts.replaceState (state);
}

juce::AudioProcessorEditor* MicroMaqamProcessor::createEditor() { return new MicroMaqamEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MicroMaqamProcessor(); }
