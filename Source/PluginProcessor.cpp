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
    for (auto* n : { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" })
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
    scaleNames.add (String::fromUTF8 ("Custom / user scale"));

    const int rastIndex = [] {
        auto& all = mm::builtinScales();
        for (size_t i = 0; i < all.size(); ++i) if (all[i].name == "Rast") return (int) i;
        return 0;
    }();

    auto choice = [&] (const char* id, const char* name, StringArray items, int def)
    {
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, String::fromUTF8 (name), items, def));
    };

    choice (ParamIDs::scale, "Scale", scaleNames, rastIndex);
    choice (ParamIDs::root, "Root note", noteNames(), 0);
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::rootFine, 1 }, String::fromUTF8 ("Root fine tune (cents)"),
                                                       NormalisableRange<float> (-100.0f, 100.0f, 0.1f), 0.0f));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::refA, 1 }, String::fromUTF8 ("Reference A4 (Hz)"),
                                                       NormalisableRange<float> (400.0f, 480.0f, 0.1f), 440.0f));
    choice (ParamIDs::mapping, "Key mapping",
            StringArray { "Auto", "12-key (retune each key)", "Sequential (1 key = 1 degree)" }, 0);
    choice (ParamIDs::unmapped, "Out-of-scale keys",
            StringArray { "Play 12-TET", "Mute", "Nearest degree" }, 0);
    choice (ParamIDs::output, "Output method",
            StringArray { "Multichannel pitch bend (MPE)", "MIDI Tuning Standard (SysEx)", "MTS-ESP" }, 0);
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { ParamIDs::bendRange, 1 }, String::fromUTF8 ("Instrument bend range (semitones)"), 1, 96, 2));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { ParamIDs::pbIn, 1 }, String::fromUTF8 ("Pitch wheel range (semitones)"), 0, 24, 2));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { ParamIDs::chFirst, 1 }, String::fromUTF8 ("First channel"), 1, 16, 2));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { ParamIDs::chLast, 1 }, String::fromUTF8 ("Last channel"), 1, 16, 16));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::sendRpn, 1 }, String::fromUTF8 ("Send bend range (RPN)"), true));

    // ornaments (Pitch bend output only)
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::ornOn, 1 }, "Ornaments on", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::ornMeend, 1 }, "Meend (glide)", true));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::ornKan, 1 }, "Kan (grace note)", true));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::ornAndolan, 1 }, "Andolan / vibrato", true));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::ornGamak, 1 }, "Gamak", true));
    choice (ParamIDs::ornStyle, "Ornament style", StringArray { "Auto", "Indian", "Arabic", "Turkish", "Persian" }, 0);
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::ornAuto, 1 }, "Ornament auto amount (%)",
                                                       NormalisableRange<float> (0.0f, 100.0f, 1.0f), 40.0f));
    choice (ParamIDs::ornCtrl, "Ornament expressive control", StringArray { "Off", "Mod wheel", "Breath", "Both" }, 3);
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::ornGlide, 1 }, "Meend time (ms)",
                                                       NormalisableRange<float> (20.0f, 800.0f, 1.0f, 0.5f), 180.0f));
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
    customScale = mm::Scale { "Custom", "No .scl file loaded (12-EDO)", {}, 1200.0, "Load a Scala file" };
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

void MicroMaqamProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    preparedBlockSize = juce::jmax (1, samplesPerBlock);
    outBuffer.ensureSize (16384);
    retuner.setSampleRate (sampleRate);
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
    if (s.name.empty() || s.name == "Scala scale") s.name = file.getFileNameWithoutExtension().toStdString();
    {
        const juce::SpinLock::ScopedLockType sl (customLock);
        customScale = std::move (s);
    }
    ++customVersion;
    if (auto* p = apvts.getParameter (ParamIDs::scale))
        p->setValueNotifyingHost (p->convertTo0to1 ((float) customScaleIndex()));
    return true;
}

void MicroMaqamProcessor::setCustomScale (const mm::Scale& s, bool select)
{
    {
        const juce::SpinLock::ScopedLockType sl (customLock);
        customScale = s;
        customScale.category = "Custom";
    }
    ++customVersion;
    if (select)
        if (auto* p = apvts.getParameter (ParamIDs::scale))
            if ((int) apvts.getRawParameterValue (ParamIDs::scale)->load() != customScaleIndex())
                p->setValueNotifyingHost (p->convertTo0to1 ((float) customScaleIndex()));
}

juce::File MicroMaqamProcessor::userLibraryDir()
{
   #if JUCE_MAC
    auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Application Support");
   #else
    auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #endif
    return base.getChildFile ("BL MicroMaqam").getChildFile ("User Scales");
}

mm::OrnamentSettings MicroMaqamProcessor::getOrnamentSettings (const mm::Scale& sc) const
{
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    mm::OrnamentSettings o;
    o.enabled    = get (ParamIDs::ornOn) > 0.5f;
    o.meend      = get (ParamIDs::ornMeend) > 0.5f;
    o.kan        = get (ParamIDs::ornKan) > 0.5f;
    o.andolan    = get (ParamIDs::ornAndolan) > 0.5f;
    o.gamak      = get (ParamIDs::ornGamak) > 0.5f;
    o.autoAmount = get (ParamIDs::ornAuto) / 100.0;
    o.expressive = (int) get (ParamIDs::ornCtrl);
    o.glideMs    = get (ParamIDs::ornGlide);
    const int st = (int) get (ParamIDs::ornStyle);
    o.style = st == 0 ? mm::styleForScale (sc) : (mm::OrnStyle) (st - 1);
    return o;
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

    const auto table = mm::computeTuning (*scale, getTuningParams());
    retuner.setTuning (table);

    const auto orn = getOrnamentSettings (*scale);
    if ((int) orn.style != lastFlagsStyle || idx != lastFlagsScale || customVersion.load() != lastFlagsVersion || table != lastFlagsTable)
    {
        ornFlags = mm::ornamentKeyFlags (*scale, table, orn.style);   // rare: only when the scale or style changes
        lastFlagsStyle = (int) orn.style; lastFlagsScale = idx; lastFlagsVersion = customVersion.load(); lastFlagsTable = table;
    }
    retuner.setOrnaments (orn, ornFlags);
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

    // MIDI events and ornament updates, in 64-sample slices
    const int numSamples = audio.getNumSamples() > 0 ? audio.getNumSamples() : preparedBlockSize;
    auto it = midi.cbegin();
    for (int start = 0; start < numSamples; start += 64)
    {
        const int end = juce::jmin (numSamples, start + 64);
        for (; it != midi.cend() && (*it).samplePosition < end; ++it)
        {
            const auto meta = *it;
            sink.pos = juce::jmax (start, meta.samplePosition);
            retuner.process (meta.data, meta.numBytes, sink);
        }
        sink.pos = end - 1;
        retuner.tick (end - start, sink);
    }
    for (; it != midi.cend(); ++it)   // events past the end of the buffer (should not happen)
    {
        const auto meta = *it;
        sink.pos = numSamples - 1;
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
            return "Multichannel pitch bend: channels " + juce::String (a) + "-" + juce::String (b)
                 + ". Set the instrument's pitch bend range to +/-" + juce::String (range)
                 + " semitones (or enable its MPE mode). Max polyphony: " + juce::String (b - a + 1)
                 + " notes. Active notes: " + juce::String (getActiveVoices());
        case mm::OutputMode::MtsSysex:
            return "The MIDI Tuning Standard table is sent on every change and when playback starts. "
                   "The instrument must accept MTS SysEx.";
        case mm::OutputMode::MtsEsp:
           #if MICROMAQAM_MTS_ESP
            if (mtsRegistered)
                return "MTS-ESP: master active, " + juce::String (MTS_GetNumClients())
                     + " client instrument(s) connected. Every MTS-ESP instrument in the session follows this scale.";
            if (! mtsLibraryInstalled())
                return "MTS-ESP library not found: install MTS-ESP Mini (free, oddsound.com) and reload the plugin.";
            if (mtsOtherMaster)
                return "Another MTS-ESP master is already active in this session (only one instance can drive the tuning).";
            return "Connecting to MTS-ESP...";
           #else
            return "This build was compiled without MTS-ESP.";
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
    state.setProperty ("uiWidth", editorWidth.load(), nullptr);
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

    editorWidth = (int) state.getProperty ("uiWidth", 0);
    auto custom = state.getChildWithName ("CustomScale");
    if (custom.isValid())
    {
        mm::Scale s;
        s.category = "Custom";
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
