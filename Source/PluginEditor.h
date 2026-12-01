#pragma once

#include "PluginProcessor.h"

namespace Colours_
{
    const juce::Colour bg      { 0xff1b1d24 };
    const juce::Colour panel   { 0xff252833 };
    const juce::Colour line    { 0xff3a3e4c };
    const juce::Colour text    { 0xffe6e2d8 };
    const juce::Colour dim     { 0xff9a9aa6 };
    const juce::Colour gold    { 0xffe0b354 };
    const juce::Colour teal    { 0xff4fb3a9 };
    const juce::Colour red     { 0xffd0675b };
}

// Cercle des degrés de la gamme
class ScaleCircle : public juce::Component
{
public:
    void setData (const mm::Scale& s, int rootPc) { scale = s; root = rootPc; repaint(); }
    void paint (juce::Graphics&) override;
private:
    mm::Scale scale;
    int root = 0;
};

// Mini-clavier montrant l'écart de chaque touche (ou le degré joué)
class KeyStrip : public juce::Component
{
public:
    void setData (const mm::TuningTable& t) { table = t; repaint(); }
    void paint (juce::Graphics&) override;
private:
    mm::TuningTable table {};
};

class MicroMaqamEditor : public juce::AudioProcessorEditor,
                         private juce::Timer
{
public:
    explicit MicroMaqamEditor (MicroMaqamProcessor&);
    ~MicroMaqamEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refresh (bool force);
    void importScala();
    juce::Label& makeLabel (const char* utf8Text);

    MicroMaqamProcessor& proc;
    juce::LookAndFeel_V4 lnf;

    using ComboAtt  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

    juce::ComboBox scaleBox, rootBox, mappingBox, unmappedBox, outputBox;
    juce::Slider fineSlider, refASlider, bendSlider, pbInSlider, chFirstSlider, chLastSlider;
    juce::ToggleButton rpnToggle;
    juce::TextButton importButton, resendButton;
    juce::OwnedArray<juce::Label> labels;
    juce::Label scaleTitle, scaleInfo, statusLabel;
    juce::TextEditor degreeList;
    ScaleCircle circle;
    KeyStrip keys;

    std::unique_ptr<ComboAtt> scaleAtt, rootAtt, mappingAtt, unmappedAtt, outputAtt;
    std::unique_ptr<SliderAtt> fineAtt, refAAtt, bendAtt, pbInAtt, chFirstAtt, chLastAtt;
    std::unique_ptr<ButtonAtt> rpnAtt;

    std::unique_ptr<juce::FileChooser> chooser;
    mm::TuningTable lastTable {};
    std::string lastScaleKey;
    juce::String lastStatus;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MicroMaqamEditor)
};
