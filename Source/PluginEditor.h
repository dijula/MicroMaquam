#pragma once

#include "PluginProcessor.h"
#include "core/Export.h"

namespace Colours_
{
    const juce::Colour bg      { 0xff1b1d24 };
    const juce::Colour panel   { 0xff252833 };
    const juce::Colour line    { 0xff3a3e4c };
    const juce::Colour text    { 0xffe6e2d8 };
    const juce::Colour dim     { 0xff9a9aa6 };
    const juce::Colour gold    { 0xffe0b354 };
    const juce::Colour teal    { 0xff4fb3a9 };
}

// Scale degrees drawn around a circle
class ScaleCircle : public juce::Component
{
public:
    void setData (const mm::Scale& s, int rootPc) { scale = s; root = rootPc; repaint(); }
    void paint (juce::Graphics&) override;
private:
    mm::Scale scale;
    int root = 0;
};

// Two-octave keyboard showing each key's deviation (or the degree it plays)
class KeyStrip : public juce::Component
{
public:
    static constexpr int firstKey = 60, numOctaves = 2;   // C4 .. B5
    void setData (const mm::TuningTable& t) { table = t; repaint(); }
    void paint (juce::Graphics&) override;
private:
    mm::TuningTable table {};
};

// Row of buttons bound to a choice parameter (replaces drop-down menus for 2-4 options)
class SegmentedChoice : public juce::Component
{
public:
    SegmentedChoice (juce::RangedAudioParameter& param, const juce::StringArray& labels);
    void resized() override;
    int getIndex() const { return current; }
    std::function<void (int)> onChange;
private:
    void setIndex (int idx);
    juce::OwnedArray<juce::TextButton> buttons;
    juce::ParameterAttachment attachment;
    int current = 0;
};

// All controls, laid out at a fixed base size; the editor scales it as a whole.
class MainPanel : public juce::Component,
                  private juce::Timer
{
public:
    static constexpr int baseWidth = 1000, baseHeight = 720;

    explicit MainPanel (MicroMaqamProcessor&);
    ~MainPanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refresh (bool force);
    void importScala();
    void exportTuning (bool tun);
    juce::Label& makeLabel (const char* text);

    MicroMaqamProcessor& proc;

    using ComboAtt  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

    juce::ComboBox scaleBox, rootBox;
    std::unique_ptr<SegmentedChoice> mappingSeg, unmappedSeg, outputSeg;
    juce::Slider fineSlider, refASlider, bendSlider, pbInSlider, chFirstSlider, chLastSlider;
    juce::ToggleButton rpnToggle;
    juce::TextButton importButton, resendButton, exportTunButton, exportSclButton;
    juce::OwnedArray<juce::Label> labels;
    juce::Label scaleTitle, scaleInfo, statusLabel, keysCaption;
    juce::TextEditor degreeList;
    ScaleCircle circle;
    KeyStrip keys;

    std::unique_ptr<ComboAtt> scaleAtt, rootAtt;
    std::unique_ptr<SliderAtt> fineAtt, refAAtt, bendAtt, pbInAtt, chFirstAtt, chLastAtt;
    std::unique_ptr<ButtonAtt> rpnAtt;

    std::unique_ptr<juce::FileChooser> chooser;
    mm::TuningTable lastTable {};
    std::string lastScaleKey;
    juce::String lastStatus;
};

class MicroMaqamEditor : public juce::AudioProcessorEditor
{
public:
    explicit MicroMaqamEditor (MicroMaqamProcessor&);
    ~MicroMaqamEditor() override;
    void resized() override;

private:
    MicroMaqamProcessor& proc;
    juce::LookAndFeel_V4 lnf;
    MainPanel panel;
    bool ready = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MicroMaqamEditor)
};
