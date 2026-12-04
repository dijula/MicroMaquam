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
    void setData (const mm::TuningTable& t, const std::array<uint8_t, 128>& orn) { table = t; ornFlags = orn; repaint(); }
    void paint (juce::Graphics&) override;
private:
    mm::TuningTable table {};
    std::array<uint8_t, 128> ornFlags {};
};

// Row of buttons bound to a choice parameter (replaces drop-down menus for 2-5 options)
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

// Editable list of scale degrees in cents (user scale page)
class DegreeEditor : public juce::Component
{
public:
    static constexpr int rowHeight = 28;
    void setScale (const mm::Scale& s, int rootPc);
    const std::vector<double>& getCents() const { return cents; }
    double getPeriod() const { return period; }
    void setRoot (int rootPc) { root = rootPc; updateNotes(); }
    void addDegree();
    void removeLastDegree();
    void resized() override;
    std::function<void()> onChange;
private:
    struct Row
    {
        std::unique_ptr<juce::Label> index, note;
        std::unique_ptr<juce::Slider> slider;
    };
    void rebuild();
    void updateNotes();
    void configureSlider (juce::Slider&, double max);
    std::vector<double> cents { 0.0 };
    double period = 1200.0;
    int root = 0;
    std::vector<Row> rows;      // rows[0] = root (fixed), then one per degree, then the period
};

// All controls, laid out at a fixed base size; the editor scales it as a whole.
class MainPanel : public juce::Component,
                  private juce::Timer,
                  private juce::ListBoxModel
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
    void setPage (int page);
    juce::Label& labelFor (juce::Component& c, const char* text);

    // user scale page
    void loadUserEditorFromProcessor();
    void pushUserScale();
    void refreshLibrary();
    void saveToLibrary();
    void loadFromLibrary (int row);
    void deleteFromLibrary (int row);
    int getNumRows() override { return libraryFiles.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override { loadFromLibrary (row); }

    MicroMaqamProcessor& proc;

    using ComboAtt  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

    // page selector
    juce::TextButton pageButtons[3];
    int page = 0;
    std::vector<juce::Component*> pageComps[3];
    std::vector<std::pair<juce::Component*, juce::Label*>> labelMap;
    juce::OwnedArray<juce::Label> labels;

    // --- Tuning page ---
    juce::ComboBox scaleBox, rootBox;
    std::unique_ptr<SegmentedChoice> mappingSeg, unmappedSeg, outputSeg;
    juce::Slider fineSlider, refASlider, bendSlider, pbInSlider, chFirstSlider, chLastSlider;
    juce::ToggleButton rpnToggle;
    juce::TextButton importButton, resendButton, exportTunButton, exportSclButton;

    // --- Ornaments page ---
    juce::TextButton ornOnButton, meendButton, kanButton, andolanButton, gamakButton;
    std::unique_ptr<SegmentedChoice> styleSeg, ctrlSeg;
    juce::Slider ornAutoSlider, glideSlider;
    juce::Label ornInfo;

    // --- User scale page ---
    juce::TextEditor nameEditor;
    juce::TextButton fromCurrentButton, from12Button, addDegreeButton, removeDegreeButton;
    juce::TextButton saveLibButton, loadLibButton, deleteLibButton;
    juce::Viewport degreeViewport;
    DegreeEditor degreeEditor;
    juce::ListBox libraryList { "library", this };
    juce::Array<juce::File> libraryFiles;
    juce::Label userHint;
    mm::Scale userScale;

    // --- right side (always visible) ---
    juce::Label scaleTitle, scaleInfo, statusLabel, keysCaption;
    juce::TextEditor degreeList;
    ScaleCircle circle;
    KeyStrip keys;

    std::unique_ptr<ComboAtt> scaleAtt, rootAtt;
    std::unique_ptr<SliderAtt> fineAtt, refAAtt, bendAtt, pbInAtt, chFirstAtt, chLastAtt, ornAutoAtt, glideAtt;
    std::unique_ptr<ButtonAtt> rpnAtt, ornOnAtt, meendAtt, kanAtt, andolanAtt, gamakAtt;

    std::unique_ptr<juce::FileChooser> chooser;
    mm::TuningTable lastTable {};
    std::array<uint8_t, 128> lastOrn {};
    std::string lastScaleKey;
    juce::String lastStatus, lastOrnInfo;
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
