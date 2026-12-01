#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "core/Retuner.h"
#include "core/Scala.h"

#ifndef MICROMAQAM_INSTRUMENT
 #define MICROMAQAM_INSTRUMENT 0
#endif

namespace ParamIDs
{
    inline constexpr auto scale     = "scale";
    inline constexpr auto root      = "root";
    inline constexpr auto rootFine  = "rootFine";
    inline constexpr auto refA      = "refA";
    inline constexpr auto mapping   = "mapping";
    inline constexpr auto unmapped  = "unmapped";
    inline constexpr auto output    = "output";
    inline constexpr auto bendRange = "bendRange";
    inline constexpr auto pbIn      = "pbIn";
    inline constexpr auto chFirst   = "chFirst";
    inline constexpr auto chLast    = "chLast";
    inline constexpr auto sendRpn   = "sendRpn";
}

class MicroMaqamProcessor : public juce::AudioProcessor,
                            private juce::Timer
{
public:
    MicroMaqamProcessor();
    ~MicroMaqamProcessor() override;

    // --- AudioProcessor ---
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
       #if MICROMAQAM_INSTRUMENT
        // version « instrument » : sortie audio silencieuse, requise par Ableton Live / Pro Tools
        return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
            || l.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
       #else
        juce::ignoreUnused (l);
        return true;
       #endif
    }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlock (juce::AudioBuffer<double>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return MICROMAQAM_INSTRUMENT == 0; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // --- spécifique ---
    juce::AudioProcessorValueTreeState apvts;

    static juce::StringArray noteNames();
    static int customScaleIndex();                       // index du choix « Personnalisée »

    mm::Scale getCurrentScale() const;                   // thread message
    mm::TuningParams getTuningParams() const;
    mm::TuningTable computeCurrentTuning() const;        // thread message
    bool importScala (const juce::File& file, juce::String& error);
    juce::String getCustomScaleName() const;
    void resendTuning() { resendRequested = true; }
    juce::String getStatusText() const;
    int getActiveVoices() const { return activeVoices.load(); }
    std::atomic<int> editorWidth { 0 };   // last editor size, saved with the project

private:
    template <typename Sample> void processAny (juce::AudioBuffer<Sample>&, juce::MidiBuffer&);
    void timerCallback() override;
    void updateMtsEsp();
    static bool mtsLibraryInstalled();

    juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    mm::Retuner retuner;
    juce::MidiBuffer outBuffer;

    // gamme personnalisée (Scala) : écrite par le thread message, copiée par le thread audio
    mutable juce::SpinLock customLock;
    mm::Scale customScale;
    std::atomic<int> customVersion { 0 };
    mm::Scale audioCustomScale;
    int audioCustomVersion = -1;

    std::atomic<bool> resendRequested { false };
    std::atomic<int> activeVoices { 0 };
    bool wasPlaying = false;

    // MTS-ESP
    bool mtsRegistered = false;
    bool mtsOtherMaster = false;
    mm::TuningTable lastMtsTable {};
    bool mtsTableValid = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MicroMaqamProcessor)
};
