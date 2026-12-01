#include "PluginEditor.h"

namespace
{
    juce::String u (const char* s) { return juce::String::fromUTF8 (s); }
    juce::String u (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }

    // Nearest 12-TET note name + deviation in cents, for an absolute pitch in cents above C
    juce::String nearestName (double absCents)
    {
        const auto names = MicroMaqamProcessor::noteNames();
        const int n = (int) std::lround (absCents / 100.0);
        const double dev = absCents - n * 100.0;
        juce::String s = names[mm::posMod (n, 12)];
        if (std::abs (dev) >= 0.05)
            s << " " << (dev > 0 ? "+" : "") << juce::String (dev, 1) << "c";
        return s;
    }

    juce::String keyName (int key)
    {
        return MicroMaqamProcessor::noteNames()[key % 12] + juce::String (key / 12 - 1);
    }
}

// ============================================================ ScaleCircle

void ScaleCircle::paint (juce::Graphics& g)
{
    using namespace Colours_;
    auto area = getLocalBounds().toFloat().reduced (24.0f);
    const float r = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const auto c = area.getCentre();

    g.setColour (panel);
    g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
    g.setColour (line);
    g.drawEllipse (c.x - r, c.y - r, 2 * r, 2 * r, 1.5f);

    auto pointAt = [&] (double frac, float radius)
    {
        const double a = frac * juce::MathConstants<double>::twoPi - juce::MathConstants<double>::halfPi;
        return juce::Point<float> (c.x + radius * (float) std::cos (a), c.y + radius * (float) std::sin (a));
    };

    if (std::abs (scale.period - 1200.0) < 0.01)
    {
        // 12-TET reference ticks with note names (root at the top)
        const auto names = MicroMaqamProcessor::noteNames();
        g.setFont (juce::FontOptions (12.0f));
        for (int i = 0; i < 12; ++i)
        {
            g.setColour (line.brighter (0.3f));
            g.drawLine ({ pointAt (i / 12.0, r - 6), pointAt (i / 12.0, r + 2) }, 1.0f);
            g.setColour (dim);
            g.drawText (names[(root + i) % 12], juce::Rectangle<float> (40, 14).withCentre (pointAt (i / 12.0, r + 14)),
                        juce::Justification::centred);
        }
    }

    if (scale.cents.empty()) return;

    juce::Path poly;
    for (size_t i = 0; i < scale.cents.size(); ++i)
    {
        auto p = pointAt (scale.cents[i] / scale.period, r * 0.82f);
        if (i == 0) poly.startNewSubPath (p); else poly.lineTo (p);
    }
    poly.closeSubPath();
    g.setColour (gold.withAlpha (0.12f));
    g.fillPath (poly);
    g.setColour (gold.withAlpha (0.55f));
    g.strokePath (poly, juce::PathStrokeType (1.2f));

    const float dot = scale.cents.size() > 30 ? 3.0f : (scale.cents.size() > 14 ? 4.5f : 6.5f);
    for (size_t i = 0; i < scale.cents.size(); ++i)
    {
        const double cents = scale.cents[i];
        const bool microtonal = std::abs (cents / 100.0 - std::round (cents / 100.0)) > 0.02;
        auto p = pointAt (cents / scale.period, r * 0.82f);
        g.setColour (i == 0 ? gold : (microtonal ? teal : text));
        g.fillEllipse (p.x - dot, p.y - dot, 2 * dot, 2 * dot);
    }

    g.setColour (dim);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (juce::String ((int) scale.cents.size()) + " degrees", juce::Rectangle<float> (120, 16).withCentre (c),
                juce::Justification::centred);
}

// ============================================================ KeyStrip

void KeyStrip::paint (juce::Graphics& g)
{
    using namespace Colours_;
    const auto b = getLocalBounds().toFloat();
    const int whites = numOctaves * 7;
    const float ww = b.getWidth() / whites;
    const bool isBlack[12] = { 0,1,0,1,0,0,1,0,1,0,1,0 };

    auto label = [&] (int key) -> juce::String
    {
        if (table.muted[(size_t) key]) return "x";
        if (table.sequential) return table.degree[(size_t) key] >= 0 ? juce::String (table.degree[(size_t) key] + 1) : juce::String();
        const int dev = (int) std::lround ((table.semis[(size_t) key] - key) * 100.0);
        return dev == 0 ? juce::String ("0") : (dev > 0 ? "+" : "") + juce::String (dev);
    };

    enum class Kind { root, micro, inScale, outOfScale, muted };
    auto kind = [&] (int key)
    {
        if (table.muted[(size_t) key]) return Kind::muted;
        const int deg = table.degree[(size_t) key];
        if (deg == 0) return Kind::root;
        if (deg < 0) return Kind::outOfScale;
        const double devC = (table.semis[(size_t) key] - key) * 100.0;
        if (! table.sequential && std::abs (devC - 100.0 * std::round (devC / 100.0)) > 1.0) return Kind::micro;
        return Kind::inScale;
    };

    // --- white keys ---
    int w = 0;
    for (int k = firstKey; k < firstKey + numOctaves * 12; ++k)
    {
        if (isBlack[k % 12]) continue;
        auto r = juce::Rectangle<float> (b.getX() + w * ww, b.getY(), ww - 2.0f, b.getHeight());
        juce::Colour fill, ink { 0xff1b1d24 };
        switch (kind (k))
        {
            case Kind::root:       fill = gold; break;
            case Kind::micro:      fill = juce::Colour (0xff8fe0d6); break;
            case Kind::inScale:    fill = juce::Colour (0xfff4f1e8); break;
            case Kind::outOfScale: fill = juce::Colour (0xff8c8c96); ink = juce::Colour (0xff3a3a44); break;
            case Kind::muted:      fill = juce::Colour (0xff4a4a52); ink = dim; break;
        }
        g.setColour (fill);
        g.fillRoundedRectangle (r, 3.0f);

        auto bottom = r.removeFromBottom (44.0f);
        g.setColour (ink);
        g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        g.drawText (label (k), bottom.removeFromTop (24.0f), juce::Justification::centred);
        g.setFont (juce::FontOptions (11.0f));
        g.setColour (ink.withAlpha (0.6f));
        g.drawText (keyName (k), bottom, juce::Justification::centred);
        ++w;
    }

    // --- black keys (value written vertically) ---
    w = 0;
    const float bw = ww * 0.66f, bh = b.getHeight() * 0.62f;
    for (int k = firstKey; k < firstKey + numOctaves * 12; ++k)
    {
        if (! isBlack[k % 12]) { ++w; continue; }
        auto r = juce::Rectangle<float> (b.getX() + w * ww - bw * 0.5f - 1.0f, b.getY(), bw, bh);
        juce::Colour fill, ink = juce::Colours::white;
        switch (kind (k))
        {
            case Kind::root:       fill = gold; ink = bg; break;
            case Kind::micro:      fill = juce::Colour (0xff1f7d74); break;
            case Kind::inScale:    fill = juce::Colour (0xff4a4a66); break;
            case Kind::outOfScale: fill = juce::Colour (0xff111114); ink = juce::Colour (0xff8a8a96); break;
            case Kind::muted:      fill = juce::Colour (0xff111114); ink = juce::Colour (0xff6a6a72); break;
        }
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (r.translated (1.0f, 2.0f), 3.0f);
        g.setColour (fill);
        g.fillRoundedRectangle (r, 3.0f);

        auto textArea = r.withTrimmedTop (r.getHeight() * 0.28f).reduced (0.0f, 4.0f);
        const auto centre = textArea.getCentre();
        juce::Graphics::ScopedSaveState save (g);
        g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, centre.x, centre.y));
        g.setColour (ink);
        g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        g.drawText (label (k), juce::Rectangle<float> (textArea.getHeight(), textArea.getWidth()).withCentre (centre),
                    juce::Justification::centred);
    }
}

// ============================================================ SegmentedChoice

SegmentedChoice::SegmentedChoice (juce::RangedAudioParameter& param, const juce::StringArray& labels)
    : attachment (param, [this] (float v) { setIndex ((int) std::lround (v)); })
{
    for (int i = 0; i < labels.size(); ++i)
    {
        auto* b = buttons.add (new juce::TextButton (labels[i]));
        int edges = 0;
        if (i > 0) edges |= juce::Button::ConnectedOnLeft;
        if (i < labels.size() - 1) edges |= juce::Button::ConnectedOnRight;
        b->setConnectedEdges (edges);
        b->onClick = [this, i] { attachment.setValueAsCompleteGesture ((float) i); };
        addAndMakeVisible (b);
    }
    attachment.sendInitialUpdate();
}

void SegmentedChoice::setIndex (int idx)
{
    current = idx;
    for (int i = 0; i < buttons.size(); ++i)
        buttons[i]->setToggleState (i == idx, juce::dontSendNotification);
    if (onChange) onChange (idx);
}

void SegmentedChoice::resized()
{
    auto r = getLocalBounds();
    const int n = juce::jmax (1, buttons.size());
    const int w = r.getWidth() / n;
    for (int i = 0; i < buttons.size(); ++i)
        buttons[i]->setBounds (i == n - 1 ? r : r.removeFromLeft (w));
}

// ============================================================ MainPanel

juce::Label& MainPanel::makeLabel (const char* t)
{
    auto* l = labels.add (new juce::Label ({}, u (t)));
    l->setFont (juce::FontOptions (13.0f));
    l->setColour (juce::Label::textColourId, Colours_::dim);
    addAndMakeVisible (l);
    return *l;
}

MainPanel::MainPanel (MicroMaqamProcessor& p) : proc (p)
{
    using namespace Colours_;

    // --- scale menu, grouped by tradition ---
    std::string cat;
    const auto& all = mm::builtinScales();
    for (size_t i = 0; i < all.size(); ++i)
    {
        if (all[i].category != cat) { cat = all[i].category; scaleBox.addSectionHeading (u (cat)); }
        scaleBox.addItem (u (all[i].name), (int) i + 1);
    }
    scaleBox.addSectionHeading ("Custom");
    scaleBox.addItem ("Custom: " + proc.getCustomScaleName(), (int) all.size() + 1);
    rootBox.addItemList (MicroMaqamProcessor::noteNames(), 1);
    addAndMakeVisible (scaleBox);
    addAndMakeVisible (rootBox);

    auto& st = proc.apvts;
    mappingSeg  = std::make_unique<SegmentedChoice> (*st.getParameter (ParamIDs::mapping),  juce::StringArray { "Auto", "12-key", "Sequential" });
    unmappedSeg = std::make_unique<SegmentedChoice> (*st.getParameter (ParamIDs::unmapped), juce::StringArray { "Play 12-TET", "Mute", "Nearest" });
    outputSeg   = std::make_unique<SegmentedChoice> (*st.getParameter (ParamIDs::output),   juce::StringArray { "Pitch bend (MPE)", "MTS SysEx", "MTS-ESP" });
    for (auto* s : { mappingSeg.get(), unmappedSeg.get(), outputSeg.get() }) addAndMakeVisible (s);

    for (auto* s : { &fineSlider, &refASlider, &bendSlider, &pbInSlider, &chFirstSlider, &chLastSlider })
    {
        s->setSliderStyle (juce::Slider::LinearHorizontal);
        s->setTextBoxStyle (juce::Slider::TextBoxRight, false, 58, 24);
        addAndMakeVisible (s);
    }

    rpnToggle.setButtonText ("Send bend range to the instrument (RPN 0)");
    addAndMakeVisible (rpnToggle);

    importButton.setButtonText ("Load .scl file...");
    importButton.onClick = [this] { importScala(); };
    resendButton.setButtonText ("Resend tuning");
    resendButton.onClick = [this] { proc.resendTuning(); };
    exportTunButton.setButtonText ("Export .tun");
    exportTunButton.setTooltip ("Diva, Repro, Omnisphere, Serum...");
    exportTunButton.onClick = [this] { exportTuning (true); };
    exportSclButton.setButtonText ("Export .scl + .kbm");
    exportSclButton.setTooltip ("Ableton Live 12, Surge XT, Pianoteq...");
    exportSclButton.onClick = [this] { exportTuning (false); };
    for (auto* b : { &importButton, &resendButton, &exportTunButton, &exportSclButton }) addAndMakeVisible (b);

    scaleAtt   = std::make_unique<ComboAtt> (st, ParamIDs::scale, scaleBox);
    rootAtt    = std::make_unique<ComboAtt> (st, ParamIDs::root, rootBox);
    fineAtt    = std::make_unique<SliderAtt> (st, ParamIDs::rootFine, fineSlider);
    refAAtt    = std::make_unique<SliderAtt> (st, ParamIDs::refA, refASlider);
    bendAtt    = std::make_unique<SliderAtt> (st, ParamIDs::bendRange, bendSlider);
    pbInAtt    = std::make_unique<SliderAtt> (st, ParamIDs::pbIn, pbInSlider);
    chFirstAtt = std::make_unique<SliderAtt> (st, ParamIDs::chFirst, chFirstSlider);
    chLastAtt  = std::make_unique<SliderAtt> (st, ParamIDs::chLast, chLastSlider);
    rpnAtt     = std::make_unique<ButtonAtt> (st, ParamIDs::sendRpn, rpnToggle);

    // labels, in the order used by resized()
    for (auto* t : { "Scale", "Root note", "Root fine tune (cents)", "Reference A4 (Hz)", "Key mapping",
                     "Out-of-scale keys (12-key mode)", "Output to instrument",
                     "Instrument bend range (+/- st)", "Pitch wheel range (+/- st)", "First channel", "Last channel" })
        makeLabel (t);

    scaleTitle.setFont (juce::FontOptions (21.0f, juce::Font::bold));
    scaleTitle.setColour (juce::Label::textColourId, gold);
    scaleInfo.setFont (juce::FontOptions (14.0f));
    scaleInfo.setColour (juce::Label::textColourId, text);
    keysCaption.setFont (juce::FontOptions (13.0f));
    keysCaption.setColour (juce::Label::textColourId, dim);
    statusLabel.setFont (juce::FontOptions (13.5f));
    statusLabel.setColour (juce::Label::textColourId, dim);
    statusLabel.setJustificationType (juce::Justification::topLeft);
    statusLabel.setMinimumHorizontalScale (1.0f);
    for (auto* l : { &scaleTitle, &scaleInfo, &keysCaption, &statusLabel }) addAndMakeVisible (l);

    degreeList.setMultiLine (true);
    degreeList.setReadOnly (true);
    degreeList.setScrollbarsShown (true);
    degreeList.setCaretVisible (false);
    degreeList.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 13.5f, juce::Font::plain));
    degreeList.setColour (juce::TextEditor::backgroundColourId, panel);
    degreeList.setColour (juce::TextEditor::outlineColourId, line);
    degreeList.setColour (juce::TextEditor::textColourId, text);
    addAndMakeVisible (degreeList);
    addAndMakeVisible (circle);
    addAndMakeVisible (keys);

    setSize (baseWidth, baseHeight);
    refresh (true);
    startTimerHz (12);
}

MainPanel::~MainPanel() { stopTimer(); }

void MainPanel::importScala()
{
    chooser = std::make_unique<juce::FileChooser> ("Choose a Scala file", juce::File(), "*.scl");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (! f.existsAsFile()) return;
        juce::String err;
        if (! proc.importScala (f, err))
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Invalid Scala file", err);
            return;
        }
        refresh (true);
    });
}

void MainPanel::exportTuning (bool tun)
{
    const auto scale  = proc.getCurrentScale();
    const auto params = proc.getTuningParams();
    const auto table  = mm::computeTuning (scale, params);

    // e.g. "Rast on D", "Segah on B (-8c, A442)"
    std::string name = scale.name + " on " + MicroMaqamProcessor::noteNames()[params.rootPc].toStdString();
    std::string extra;
    if (std::abs (params.rootOffsetCents) >= 0.05) extra += mm::fmt ("%+.1fc", params.rootOffsetCents);
    if (std::abs (params.refA - 440.0) >= 0.05)     extra += (extra.empty() ? "" : ", ") + mm::fmt ("A%g", params.refA);
    if (! extra.empty()) name += " (" + extra + ")";

    const auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
    const auto def = dir.getChildFile (u (mm::safeFileName (name))).withFileExtension (tun ? "tun" : "scl");

    chooser = std::make_unique<juce::FileChooser> (tun ? "Export .tun tuning file" : "Export Scala .scl + .kbm", def, tun ? "*.tun" : "*.scl");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this, tun, scale, table, name] (const juce::FileChooser& fc)
    {
        auto f = fc.getResult();
        if (f == juce::File()) return;
        f = f.withFileExtension (tun ? "tun" : "scl");

        juce::String msg;
        bool ok;
        if (tun)
        {
            ok = f.replaceWithText (u (mm::makeTun (table, name)), false, false, "\n");
            msg = "Saved:\n" + f.getFullPathName() + "\n\nLoad it in the synth's microtuning / scale menu "
                  "(Diva, Repro, Omnisphere, Serum...).";
        }
        else
        {
            std::string scl, kbm;
            mm::makeSclKbm (scale, table, name, scl, kbm);
            const auto k = f.withFileExtension ("kbm");
            ok = f.replaceWithText (u (scl), false, false, "\n") && k.replaceWithText (u (kbm), false, false, "\n");
            msg = "Saved:\n" + f.getFullPathName() + "\n" + k.getFullPathName()
                + "\n\nLoad both files together (the .kbm sets the root and the key mapping).";
        }
        if (ok) juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Tuning exported", msg);
        else    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Export failed", "Could not write " + f.getFullPathName());
    });
}

void MainPanel::timerCallback() { refresh (false); }

void MainPanel::refresh (bool force)
{
    const auto scale = proc.getCurrentScale();
    const auto params = proc.getTuningParams();
    const auto table = mm::computeTuning (scale, params);

    std::string key = scale.name + "|" + std::to_string (params.rootPc) + "|" + std::to_string (scale.period);
    for (double c : scale.cents) key += "," + std::to_string (c);

    if (force || key != lastScaleKey)
    {
        lastScaleKey = key;
        scaleTitle.setText (u (scale.name) + " on " + MicroMaqamProcessor::noteNames()[params.rootPc], juce::dontSendNotification);
        scaleInfo.setText (u (scale.category) + "  -  " + u (scale.info), juce::dontSendNotification);
        circle.setData (scale, params.rootPc);

        juce::String list;
        list << "Deg.    Cents   Nearest\n";
        for (int i = 0; i < scale.size(); ++i)
        {
            const double c = scale.cents[(size_t) i];
            list << juce::String (i + 1).paddedLeft (' ', 3) << "  " << juce::String (c, 1).paddedLeft (' ', 7) << "   "
                 << nearestName (params.rootPc * 100.0 + c) << "\n";
        }
        list << " ---  " << juce::String (scale.period, 1).paddedLeft (' ', 7) << "   (period)\n";
        degreeList.setText (list, false);
        scaleBox.changeItemText (MicroMaqamProcessor::customScaleIndex() + 1, "Custom: " + proc.getCustomScaleName());
    }

    if (force || table != lastTable)
    {
        lastTable = table;
        keys.setData (table);
        keysCaption.setText (table.sequential ? "C4 - B5   numbers = scale degree played by each key"
                                              : "C4 - B5   numbers = deviation from 12-TET in cents (gold = root, teal = microtonal)",
                             juce::dontSendNotification);
    }

    const bool pb = outputSeg->getIndex() == (int) mm::OutputMode::PitchBend;
    for (juce::Component* c : { (juce::Component*) &bendSlider, (juce::Component*) &chFirstSlider, (juce::Component*) &chLastSlider,
                                (juce::Component*) &rpnToggle, (juce::Component*) &pbInSlider })
        if (c->isEnabled() != pb) c->setEnabled (pb);
    if (unmappedSeg->isEnabled() == table.sequential) unmappedSeg->setEnabled (! table.sequential);

    auto status = proc.getStatusText();
    status << "\n" << (table.sequential ? "Sequential mode: each key plays the next scale degree; the root is on "
                                        : "12-key mode: each key is retuned. Root: ")
           << MicroMaqamProcessor::noteNames()[params.rootPc] << "4 (MIDI " << table.rootKey << ").";
    if (status != lastStatus) { lastStatus = status; statusLabel.setText (status, juce::dontSendNotification); }
}

void MainPanel::paint (juce::Graphics& g)
{
    using namespace Colours_;
    g.fillAll (bg);
    auto top = getLocalBounds().removeFromTop (48);
    g.setColour (panel);
    g.fillRect (top);

    auto t = top.reduced (18, 0);
    g.setFont (juce::FontOptions (24.0f, juce::Font::bold));
    g.setColour (teal);
    g.drawText ("BL", t, juce::Justification::centredLeft);
    g.setColour (gold);
    g.drawText ("MicroMaqam", t.withTrimmedLeft (36), juce::Justification::centredLeft);
    g.setColour (dim);
    g.setFont (juce::FontOptions (13.5f));
    g.drawText ("Microtonal scales: maqam, makam, dastgah, raga, EDO, Scala", t, juce::Justification::centredRight);
    g.setColour (line);
    g.drawVerticalLine (392, 60.0f, (float) getHeight() - 14.0f);
}

void MainPanel::resized()
{
    auto area = getLocalBounds().reduced (18).withTrimmedTop (48);
    auto left = area.removeFromLeft (356);
    area.removeFromLeft (36);

    int li = 0;
    auto row = [&] (int h) { auto r = left.removeFromTop (h); left.removeFromTop (9); return r; };
    auto labelled = [&] (juce::Rectangle<int> r, juce::Component& c)
    {
        labels[li++]->setBounds (r.removeFromTop (18));
        c.setBounds (r.removeFromTop (26));
    };
    auto half = [] (juce::Rectangle<int> r, bool second) { return second ? r.withTrimmedLeft (r.getWidth() / 2 + 6) : r.withWidth (r.getWidth() / 2 - 6); };

    labelled (row (44), scaleBox);
    { auto r = row (28); importButton.setBounds (half (r, false)); resendButton.setBounds (half (r, true)); }
    { auto r = row (28); exportTunButton.setBounds (half (r, false)); exportSclButton.setBounds (half (r, true)); }
    { auto r = row (44); labelled (half (r, false), rootBox); labelled (half (r, true), fineSlider); }
    labelled (row (44), refASlider);
    labelled (row (44), *mappingSeg);
    labelled (row (44), *unmappedSeg);
    labelled (row (44), *outputSeg);
    { auto r = row (44); labelled (half (r, false), bendSlider); labelled (half (r, true), pbInSlider); }
    { auto r = row (44); labelled (half (r, false), chFirstSlider); labelled (half (r, true), chLastSlider); }
    rpnToggle.setBounds (row (26));

    scaleTitle.setBounds (area.removeFromTop (30));
    scaleInfo.setBounds (area.removeFromTop (22));
    area.removeFromTop (6);
    auto mid = area.removeFromTop (262);
    circle.setBounds (mid.removeFromLeft (280));
    mid.removeFromLeft (12);
    degreeList.setBounds (mid);
    area.removeFromTop (10);
    keysCaption.setBounds (area.removeFromTop (20));
    keys.setBounds (area.removeFromTop (160));
    area.removeFromTop (10);
    statusLabel.setBounds (area);
}

// ============================================================ Editor (scalable)

MicroMaqamEditor::MicroMaqamEditor (MicroMaqamProcessor& p)
    : AudioProcessorEditor (&p), proc (p), panel (p)
{
    using namespace Colours_;
    lnf.setColourScheme ({ bg, Colours_::panel, Colours_::panel, line, text, gold.withAlpha (0.8f), bg, Colours_::panel, text });
    lnf.setColour (juce::Slider::thumbColourId, gold);
    lnf.setColour (juce::Slider::trackColourId, gold.withAlpha (0.5f));
    lnf.setColour (juce::ComboBox::arrowColourId, gold);
    lnf.setColour (juce::PopupMenu::headerTextColourId, gold);
    lnf.setColour (juce::ToggleButton::tickColourId, gold);
    lnf.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2e3240));
    lnf.setColour (juce::TextButton::buttonOnColourId, gold);
    lnf.setColour (juce::TextButton::textColourOffId, text);
    lnf.setColour (juce::TextButton::textColourOnId, bg);
    setLookAndFeel (&lnf);
    addAndMakeVisible (panel);

    const double ratio = (double) MainPanel::baseWidth / MainPanel::baseHeight;
    const int savedWidth = proc.editorWidth.load();   // read before JUCE applies the limits (which triggers resized())
    setResizable (true, true);
    setResizeLimits (MainPanel::baseWidth * 3 / 4, MainPanel::baseHeight * 3 / 4, MainPanel::baseWidth * 2, MainPanel::baseHeight * 2);
    getConstrainer()->setFixedAspectRatio (ratio);

    const int w = juce::jlimit (MainPanel::baseWidth * 3 / 4, MainPanel::baseWidth * 2,
                                savedWidth > 0 ? savedWidth : MainPanel::baseWidth);
    setSize (w, juce::roundToInt (w / ratio));
    ready = true;
}

MicroMaqamEditor::~MicroMaqamEditor() { setLookAndFeel (nullptr); }

void MicroMaqamEditor::resized()
{
    const float scale = (float) getWidth() / (float) MainPanel::baseWidth;
    panel.setTransform (juce::AffineTransform::scale (scale));
    panel.setBounds (0, 0, MainPanel::baseWidth, MainPanel::baseHeight);
    if (ready) proc.editorWidth = getWidth();
}
