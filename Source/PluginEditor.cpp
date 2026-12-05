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

    juce::String ornMarker (uint8_t f)
    {
        juce::String m;
        if (f & mm::kOrnKan) m << "^";
        if (f & (mm::kOrnAndolan | mm::kOrnVibrato)) m << "~";
        return m;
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
        if (ornFlags[(size_t) k] != 0)   // ^ = kan, ~ = andolan / vibrato
        {
            g.setColour (ink.withAlpha (0.8f));
            g.setFont (juce::FontOptions (17.0f, juce::Font::bold));
            g.drawText (ornMarker (ornFlags[(size_t) k]), r.withTrimmedTop (r.getHeight() * 0.62f).removeFromTop (20.0f), juce::Justification::centred);
        }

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

        if (ornFlags[(size_t) k] != 0)
        {
            g.setColour (ink.withAlpha (0.85f));
            g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
            g.drawText (ornMarker (ornFlags[(size_t) k]), r.withHeight (22.0f), juce::Justification::centred);
        }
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

// ============================================================ DegreeEditor

void DegreeEditor::configureSlider (juce::Slider& s, double max)
{
    s.setSliderStyle (juce::Slider::LinearHorizontal);
    s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 72, 22);
    s.setRange (0.0, max, 0.1);
    s.setMouseDragSensitivity (600);
    s.setVelocityBasedMode (false);
    s.textFromValueFunction = [] (double v) { return juce::String (v, 1); };
    // accepts cents ("386.3") or a ratio ("5/4")
    s.valueFromTextFunction = [] (const juce::String& t)
    {
        const auto txt = t.trim();
        if (txt.containsChar ('/'))
        {
            const double a = txt.upToFirstOccurrenceOf ("/", false, false).getDoubleValue();
            const double b = txt.fromFirstOccurrenceOf ("/", false, false).getDoubleValue();
            if (a > 0 && b > 0) return mm::ratioToCents (a / b);
        }
        return txt.getDoubleValue();
    };
}

void DegreeEditor::setScale (const mm::Scale& s, int rootPc)
{
    cents = s.cents.empty() ? std::vector<double> { 0.0 } : s.cents;
    period = s.period > 0 ? s.period : 1200.0;
    root = rootPc;
    rebuild();
}

void DegreeEditor::addDegree()
{
    const double last = cents.back();
    cents.push_back (juce::jmin (period - 0.1, last + (period - last) * 0.5));
    rebuild();
    if (onChange) onChange();
}

void DegreeEditor::removeLastDegree()
{
    if (cents.size() <= 1) return;
    cents.pop_back();
    rebuild();
    if (onChange) onChange();
}

void DegreeEditor::rebuild()
{
    rows.clear();
    const int n = (int) cents.size();
    for (int i = 0; i <= n; ++i)           // n = period row
    {
        Row r;
        r.index = std::make_unique<juce::Label> (juce::String(), i == n ? juce::String ("P") : juce::String (i + 1));
        r.index->setColour (juce::Label::textColourId, Colours_::dim);
        r.index->setJustificationType (juce::Justification::centredRight);
        r.note = std::make_unique<juce::Label>();
        r.note->setColour (juce::Label::textColourId, Colours_::dim);
        r.note->setFont (juce::FontOptions (12.5f));
        addAndMakeVisible (*r.index);
        addAndMakeVisible (*r.note);

        if (i == 0)
        {
            r.note->setText ("0.0   root", juce::dontSendNotification);
        }
        else
        {
            r.slider = std::make_unique<juce::Slider>();
            const bool isPeriod = i == n;
            configureSlider (*r.slider, isPeriod ? 4800.0 : period);
            if (isPeriod) r.slider->setRange (100.0, 4800.0, 0.1);
            r.slider->setValue (isPeriod ? period : cents[(size_t) i], juce::dontSendNotification);
            r.slider->onValueChange = [this, i, isPeriod]
            {
                const double v = rows[(size_t) i].slider->getValue();
                if (isPeriod)
                {
                    period = v;
                    for (size_t k = 1; k < rows.size() - 1; ++k)
                        if (rows[k].slider) rows[k].slider->setRange (0.0, period, 0.1);
                }
                else
                    cents[(size_t) i] = v;
                updateNotes();
                if (onChange) onChange();
            };
            addAndMakeVisible (*r.slider);
        }
        rows.push_back (std::move (r));
    }
    setSize (getWidth() > 0 ? getWidth() : 320, (n + 1) * rowHeight + 4);
    updateNotes();
    resized();
}

void DegreeEditor::updateNotes()
{
    const auto names = MicroMaqamProcessor::noteNames();
    for (size_t i = 1; i < rows.size(); ++i)
    {
        const bool isPeriod = i == rows.size() - 1;
        const double c = isPeriod ? period : cents[i];
        const double absC = root * 100.0 + c;
        const int nn = (int) std::lround (absC / 100.0);
        const double dev = absC - nn * 100.0;
        juce::String s = isPeriod ? juce::String ("period") : names[mm::posMod (nn, 12)];
        if (! isPeriod && std::abs (dev) >= 0.05) s << " " << (dev > 0 ? "+" : "") << juce::String (dev, 1);
        rows[i].note->setText (s, juce::dontSendNotification);
    }
}

void DegreeEditor::resized()
{
    int y = 2;
    for (auto& r : rows)
    {
        auto line = juce::Rectangle<int> (0, y, getWidth(), rowHeight - 4);
        r.index->setBounds (line.removeFromLeft (24));
        line.removeFromLeft (4);
        r.note->setBounds (line.removeFromRight (78));
        if (r.slider) r.slider->setBounds (line);
        else r.note->setBounds (r.note->getBounds().withLeft (line.getX()));
        y += rowHeight;
    }
}

// ============================================================ MainPanel

juce::Label& MainPanel::labelFor (juce::Component& c, const char* t)
{
    auto* l = labels.add (new juce::Label ({}, u (t)));
    l->setFont (juce::FontOptions (13.0f));
    l->setColour (juce::Label::textColourId, Colours_::dim);
    addChildComponent (l);
    labelMap.push_back ({ &c, l });
    return *l;
}

MainPanel::MainPanel (MicroMaqamProcessor& p) : proc (p)
{
    using namespace Colours_;
    auto& st = proc.apvts;

    // ---------- page selector ----------
    const char* pageNames[] = { "Tuning", "Ornaments", "User scale" };
    for (int i = 0; i < 3; ++i)
    {
        auto& b = pageButtons[i];
        b.setButtonText (pageNames[i]);
        b.setConnectedEdges ((i > 0 ? juce::Button::ConnectedOnLeft : 0) | (i < 2 ? juce::Button::ConnectedOnRight : 0));
        b.onClick = [this, i] { setPage (i); };
        addAndMakeVisible (b);
    }

    // ---------- Tuning page ----------
    std::string cat;
    const auto& all = mm::builtinScales();
    for (size_t i = 0; i < all.size(); ++i)
    {
        if (all[i].category != cat) { cat = all[i].category; scaleBox.addSectionHeading (u (cat)); }
        scaleBox.addItem (u (all[i].name), (int) i + 1);
    }
    scaleBox.addSectionHeading ("Custom / user");
    scaleBox.addItem ("Custom: " + proc.getCustomScaleName(), (int) all.size() + 1);
    rootBox.addItemList (MicroMaqamProcessor::noteNames(), 1);

    mappingSeg  = std::make_unique<SegmentedChoice> (*st.getParameter (ParamIDs::mapping),  juce::StringArray { "Auto", "12-key", "Sequential" });
    unmappedSeg = std::make_unique<SegmentedChoice> (*st.getParameter (ParamIDs::unmapped), juce::StringArray { "Play 12-TET", "Mute", "Nearest" });
    outputSeg   = std::make_unique<SegmentedChoice> (*st.getParameter (ParamIDs::output),   juce::StringArray { "Pitch bend (MPE)", "MTS SysEx", "MTS-ESP" });

    for (auto* s : { &fineSlider, &refASlider, &bendSlider, &pbInSlider, &chFirstSlider, &chLastSlider, &ornAutoSlider, &glideSlider })
    {
        s->setSliderStyle (juce::Slider::LinearHorizontal);
        s->setTextBoxStyle (juce::Slider::TextBoxRight, false, 58, 24);
    }
    rpnToggle.setButtonText ("Send bend range to the instrument (RPN 0)");
    importButton.setButtonText ("Load .scl file...");
    importButton.onClick = [this] { importScala(); };
    resendButton.setButtonText ("Resend tuning");
    resendButton.onClick = [this] { proc.resendTuning(); };
    exportTunButton.setButtonText ("Export .tun");
    exportTunButton.onClick = [this] { exportTuning (true); };
    exportSclButton.setButtonText ("Export .scl + .kbm");
    exportSclButton.onClick = [this] { exportTuning (false); };

    labelFor (scaleBox, "Scale");
    labelFor (rootBox, "Root note");
    labelFor (fineSlider, "Root fine tune (cents)");
    labelFor (refASlider, "Reference A4 (Hz)");
    labelFor (*mappingSeg, "Key mapping");
    labelFor (*unmappedSeg, "Out-of-scale keys (12-key mode)");
    labelFor (*outputSeg, "Output to instrument");
    labelFor (bendSlider, "Instrument bend range (+/- st)");
    labelFor (pbInSlider, "Pitch wheel range (+/- st)");
    labelFor (chFirstSlider, "First channel");
    labelFor (chLastSlider, "Last channel");

    pageComps[0] = { &scaleBox, &importButton, &resendButton, &exportTunButton, &exportSclButton, &rootBox, &fineSlider, &refASlider,
                     mappingSeg.get(), unmappedSeg.get(), outputSeg.get(), &bendSlider, &pbInSlider, &chFirstSlider, &chLastSlider, &rpnToggle };

    // ---------- Ornaments page ----------
    ornOnButton.setButtonText ("Ornaments");
    ornOnButton.setClickingTogglesState (true);
    const char* ornNames[] = { "Meend", "Kan", "Andolan / vibrato", "Gamak" };
    juce::TextButton* ornButtons[] = { &meendButton, &kanButton, &andolanButton, &gamakButton };
    for (int i = 0; i < 4; ++i)
    {
        ornButtons[i]->setButtonText (ornNames[i]);
        ornButtons[i]->setClickingTogglesState (true);
        ornButtons[i]->setConnectedEdges ((i > 0 ? juce::Button::ConnectedOnLeft : 0) | (i < 3 ? juce::Button::ConnectedOnRight : 0));
    }
    styleSeg = std::make_unique<SegmentedChoice> (*st.getParameter (ParamIDs::ornStyle), juce::StringArray { "Auto", "Indian", "Arabic", "Turkish", "Persian" });
    ctrlSeg  = std::make_unique<SegmentedChoice> (*st.getParameter (ParamIDs::ornCtrl),  juce::StringArray { "Off", "Mod wheel", "Breath", "Both" });
    ornInfo.setJustificationType (juce::Justification::topLeft);
    ornInfo.setFont (juce::FontOptions (13.0f));
    ornInfo.setColour (juce::Label::textColourId, text);
    ornInfo.setMinimumHorizontalScale (1.0f);

    labelFor (meendButton, "Active ornaments");
    labelFor (*styleSeg, "Style");
    labelFor (ornAutoSlider, "Auto amount (%)  - base level on every note");
    labelFor (*ctrlSeg, "Expressive control (adds to the auto amount)");
    labelFor (glideSlider, "Meend time (ms)");

    pageComps[1] = { &ornOnButton, &meendButton, &kanButton, &andolanButton, &gamakButton, styleSeg.get(), &ornAutoSlider,
                     ctrlSeg.get(), &glideSlider, &ornInfo };

    // ---------- User scale page ----------
    nameEditor.setFont (juce::FontOptions (14.0f));
    nameEditor.onTextChange = [this] { userScale.name = nameEditor.getText().toStdString(); pushUserScale(); };
    fromCurrentButton.setButtonText ("Start from current scale");
    fromCurrentButton.onClick = [this]
    {
        auto cur = proc.getCurrentScale();
        const bool wasCustom = (int) proc.apvts.getRawParameterValue (ParamIDs::scale)->load() == MicroMaqamProcessor::customScaleIndex();
        if (! wasCustom) cur.name += " (user)";
        userScale = cur;
        nameEditor.setText (u (userScale.name), false);
        degreeEditor.setScale (userScale, (int) proc.apvts.getRawParameterValue (ParamIDs::root)->load());
        pushUserScale();
    };
    from12Button.setButtonText ("Start from 12-EDO");
    from12Button.onClick = [this]
    {
        userScale = mm::Scale { "Custom", "New scale", {}, 1200.0, "User scale" };
        for (int i = 0; i < 12; ++i) userScale.cents.push_back (i * 100.0);
        nameEditor.setText ("New scale", false);
        degreeEditor.setScale (userScale, (int) proc.apvts.getRawParameterValue (ParamIDs::root)->load());
        pushUserScale();
    };
    addDegreeButton.setButtonText ("+ Add degree");
    addDegreeButton.onClick = [this] { degreeEditor.addDegree(); };
    removeDegreeButton.setButtonText ("- Remove last");
    removeDegreeButton.onClick = [this] { degreeEditor.removeLastDegree(); };
    degreeEditor.onChange = [this] { pushUserScale(); };
    degreeViewport.setViewedComponent (&degreeEditor, false);
    degreeViewport.setScrollBarsShown (true, false);

    saveLibButton.setButtonText ("Save to library");
    saveLibButton.onClick = [this] { saveToLibrary(); };
    loadLibButton.setButtonText ("Load");
    loadLibButton.onClick = [this] { loadFromLibrary (libraryList.getSelectedRow()); };
    deleteLibButton.setButtonText ("Delete");
    deleteLibButton.onClick = [this] { deleteFromLibrary (libraryList.getSelectedRow()); };
    libraryList.setRowHeight (24);
    libraryList.setColour (juce::ListBox::backgroundColourId, panel);
    libraryList.setColour (juce::ListBox::outlineColourId, line);
    libraryList.setOutlineThickness (1);
    userHint.setFont (juce::FontOptions (12.0f));
    userHint.setColour (juce::Label::textColourId, dim);
    userHint.setJustificationType (juce::Justification::topLeft);

    labelFor (nameEditor, "Scale name");
    labelFor (degreeViewport, "Degrees in cents from the root (drag, or double-click and type cents or a ratio like 5/4)");
    labelFor (libraryList, "User library - shared by all projects (double-click to load)");

    pageComps[2] = { &nameEditor, &fromCurrentButton, &from12Button, &degreeViewport, &addDegreeButton, &removeDegreeButton,
                     &libraryList, &saveLibButton, &loadLibButton, &deleteLibButton, &userHint };

    for (auto& pc : pageComps) for (auto* c : pc) addChildComponent (c);

    // ---------- attachments ----------
    scaleAtt   = std::make_unique<ComboAtt> (st, ParamIDs::scale, scaleBox);
    rootAtt    = std::make_unique<ComboAtt> (st, ParamIDs::root, rootBox);
    fineAtt    = std::make_unique<SliderAtt> (st, ParamIDs::rootFine, fineSlider);
    refAAtt    = std::make_unique<SliderAtt> (st, ParamIDs::refA, refASlider);
    bendAtt    = std::make_unique<SliderAtt> (st, ParamIDs::bendRange, bendSlider);
    pbInAtt    = std::make_unique<SliderAtt> (st, ParamIDs::pbIn, pbInSlider);
    chFirstAtt = std::make_unique<SliderAtt> (st, ParamIDs::chFirst, chFirstSlider);
    chLastAtt  = std::make_unique<SliderAtt> (st, ParamIDs::chLast, chLastSlider);
    ornAutoAtt = std::make_unique<SliderAtt> (st, ParamIDs::ornAuto, ornAutoSlider);
    glideAtt   = std::make_unique<SliderAtt> (st, ParamIDs::ornGlide, glideSlider);
    rpnAtt     = std::make_unique<ButtonAtt> (st, ParamIDs::sendRpn, rpnToggle);
    ornOnAtt   = std::make_unique<ButtonAtt> (st, ParamIDs::ornOn, ornOnButton);
    meendAtt   = std::make_unique<ButtonAtt> (st, ParamIDs::ornMeend, meendButton);
    kanAtt     = std::make_unique<ButtonAtt> (st, ParamIDs::ornKan, kanButton);
    andolanAtt = std::make_unique<ButtonAtt> (st, ParamIDs::ornAndolan, andolanButton);
    gamakAtt   = std::make_unique<ButtonAtt> (st, ParamIDs::ornGamak, gamakButton);

    // ---------- right side ----------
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
    setPage (0);
    refreshLibrary();
    refresh (true);
    startTimerHz (12);
}

MainPanel::~MainPanel() { stopTimer(); }

void MainPanel::setPage (int newPage)
{
    page = newPage;
    for (int i = 0; i < 3; ++i)
    {
        pageButtons[i].setToggleState (i == page, juce::dontSendNotification);
        for (auto* c : pageComps[i]) c->setVisible (i == page);
    }
    for (auto& [c, l] : labelMap) l->setVisible (c->isVisible());
    if (page == 2) { loadUserEditorFromProcessor(); refreshLibrary(); }
    resized();
}

// ---------------- user scale page ----------------

void MainPanel::loadUserEditorFromProcessor()
{
    const bool isCustom = (int) proc.apvts.getRawParameterValue (ParamIDs::scale)->load() == MicroMaqamProcessor::customScaleIndex();
    userScale = proc.getCurrentScale();
    if (! isCustom) userScale.name += " (user)";
    nameEditor.setText (u (userScale.name), false);
    degreeEditor.setScale (userScale, (int) proc.apvts.getRawParameterValue (ParamIDs::root)->load());
    userHint.setText (isCustom ? "Editing the custom scale. Changes are heard immediately."
                               : "Showing a copy of the current scale. Your first edit switches to it as the custom scale.",
                      juce::dontSendNotification);
}

void MainPanel::pushUserScale()
{
    userScale.cents = degreeEditor.getCents();
    userScale.period = degreeEditor.getPeriod();
    userScale.category = "Custom";
    userScale.info = "User scale (" + std::to_string (userScale.size()) + " degrees)";
    proc.setCustomScale (userScale, true);
    userHint.setText ("Editing the custom scale. Changes are heard immediately.", juce::dontSendNotification);
}

void MainPanel::refreshLibrary()
{
    libraryFiles.clear();
    const auto dir = MicroMaqamProcessor::userLibraryDir();
    if (dir.isDirectory())
    {
        libraryFiles = dir.findChildFiles (juce::File::findFiles, false, "*.scl");
        std::sort (libraryFiles.begin(), libraryFiles.end(),
                   [] (const juce::File& a, const juce::File& b) { return a.getFileName().compareIgnoreCase (b.getFileName()) < 0; });
    }
    libraryList.updateContent();
    libraryList.repaint();
}

void MainPanel::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (row < 0 || row >= libraryFiles.size()) return;
    if (selected) { g.setColour (Colours_::gold.withAlpha (0.25f)); g.fillRect (0, 0, w, h); }
    g.setColour (Colours_::text);
    g.setFont (juce::FontOptions (13.5f));
    g.drawText (libraryFiles[row].getFileNameWithoutExtension(), 8, 0, w - 16, h, juce::Justification::centredLeft);
}

void MainPanel::saveToLibrary()
{
    pushUserScale();
    auto dir = MicroMaqamProcessor::userLibraryDir();
    dir.createDirectory();
    const auto name = userScale.name.empty() ? std::string ("User scale") : userScale.name;
    const auto f = dir.getChildFile (u (mm::safeFileName (name))).withFileExtension ("scl");
    const bool existed = f.existsAsFile();
    if (f.replaceWithText (u (mm::makeScl (userScale)), false, false, "\n"))
        userHint.setText ((existed ? "Updated in the library: " : "Saved to the library: ") + f.getFileName(), juce::dontSendNotification);
    else
        userHint.setText ("Could not write " + f.getFullPathName(), juce::dontSendNotification);
    refreshLibrary();
    for (int i = 0; i < libraryFiles.size(); ++i) if (libraryFiles[i] == f) libraryList.selectRow (i);
}

void MainPanel::loadFromLibrary (int row)
{
    if (row < 0 || row >= libraryFiles.size()) return;
    mm::Scale s; std::string err;
    if (! mm::parseScala (libraryFiles[row].loadFileAsString().toStdString(), s, err))
    {
        userHint.setText ("Cannot read " + libraryFiles[row].getFileName() + ": " + u (err), juce::dontSendNotification);
        return;
    }
    userScale = s;
    nameEditor.setText (u (userScale.name), false);
    degreeEditor.setScale (userScale, (int) proc.apvts.getRawParameterValue (ParamIDs::root)->load());
    pushUserScale();
    userHint.setText ("Loaded from the library: " + libraryFiles[row].getFileName(), juce::dontSendNotification);
}

void MainPanel::deleteFromLibrary (int row)
{
    if (row < 0 || row >= libraryFiles.size()) return;
    const auto f = libraryFiles[row];
    if (f.moveToTrash())
        userHint.setText ("Moved to the Trash: " + f.getFileName(), juce::dontSendNotification);
    refreshLibrary();
}

// ---------------- files ----------------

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
                          [tun, scale, table, name] (const juce::FileChooser& fc)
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

// ---------------- refresh ----------------

void MainPanel::timerCallback() { refresh (false); }

void MainPanel::refresh (bool force)
{
    const auto scale = proc.getCurrentScale();
    const auto params = proc.getTuningParams();
    const auto table = mm::computeTuning (scale, params);
    const auto orn = proc.getOrnamentSettings (scale);
    std::array<uint8_t, 128> ornKeys {};
    if (orn.enabled)
    {
        const uint8_t mask = (uint8_t) ((orn.andolan ? (mm::kOrnAndolan | mm::kOrnVibrato) : 0) | (orn.kan ? mm::kOrnKan : 0));
        ornKeys = mm::ornamentKeyFlags (scale, table, orn.style);
        for (auto& f : ornKeys) f &= mask;
    }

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
        degreeEditor.setRoot (params.rootPc);
    }

    if (force || table != lastTable || ornKeys != lastOrn)
    {
        lastTable = table;
        lastOrn = ornKeys;
        keys.setData (table, ornKeys);
        juce::String cap = table.sequential ? "C4 - B5   numbers = scale degree played by each key"
                                            : "C4 - B5   numbers = deviation from 12-TET in cents (gold = root, teal = microtonal)";
        if (orn.enabled && (orn.andolan || orn.kan)) cap << ",  ^ = kan, ~ = andolan / vibrato";
        keysCaption.setText (cap, juce::dontSendNotification);
    }

    const bool pb = outputSeg->getIndex() == (int) mm::OutputMode::PitchBend;
    for (juce::Component* c : { (juce::Component*) &bendSlider, (juce::Component*) &chFirstSlider, (juce::Component*) &chLastSlider,
                                (juce::Component*) &rpnToggle, (juce::Component*) &pbInSlider })
        if (c->isEnabled() != pb) c->setEnabled (pb);
    if (unmappedSeg->isEnabled() == table.sequential) unmappedSeg->setEnabled (! table.sequential);

    // ornaments page information
    {
        const char* styleNames[] = { "Indian", "Arabic", "Turkish", "Persian" };
        juce::String info;
        info << "Style: " << styleNames[(int) orn.style]
             << ((int) proc.apvts.getRawParameterValue (ParamIDs::ornStyle)->load() == 0 ? " (from the scale)" : "") << "\n";
        if (! pb)
            info << "Ornaments need the Pitch bend output (Tuning page).\n";
        else if (! orn.enabled)
            info << "Ornaments are off.\n";
        else
        {
            const auto flags = mm::ornamentKeyFlags (scale, table, orn.style);
            auto degreesWith = [&] (uint8_t bits)
            {
                juce::StringArray degs;
                std::vector<bool> seen ((size_t) std::max (1, scale.size()), false);
                for (int k = 0; k < 128; ++k)
                {
                    const int d = table.degree[(size_t) k];
                    if ((flags[(size_t) k] & bits) && d >= 0 && d < scale.size() && ! seen[(size_t) d])
                    {
                        seen[(size_t) d] = true;
                        degs.add (nearestName (params.rootPc * 100.0 + scale.cents[(size_t) d]));
                    }
                }
                return degs.isEmpty() ? juce::String ("none in this scale") : degs.joinIntoString (", ");
            };
            info << "Kan on: " << degreesWith (mm::kOrnKan)
                 << (orn.style == mm::OrnStyle::Indian ? "  (vadi / samvadi)" : "  (dominant + microtonal degrees)") << "\n";
            info << (orn.style == mm::OrnStyle::Indian ? "Andolan on: " : "Vibrato on: ")
                 << degreesWith (mm::kOrnAndolan | mm::kOrnVibrato) << "\n";
            info << "Gamak starts above 70 % amount (push the wheel or the breath).\n";
            const int range = (int) proc.apvts.getRawParameterValue (ParamIDs::bendRange)->load();
            if (orn.meend && range < 7)
                info << "Meend is limited to +/-" << range << " semitones by the bend range: use 12 for wide glides.\n";
        }
        info << "\nMeend: glide between notes played legato (from 30 % amount).\nKan: quick touch of the degree above, on the traditional degrees only, played with the wheel / breath (from 15 %).\n"
                "Andolan: slow swing on characteristic notes (vibrato for maqam / makam).\nGamak: strong swing to the next degree (from 70 %).";
        if (info != lastOrnInfo) { lastOrnInfo = info; ornInfo.setText (info, juce::dontSendNotification); }
    }

    auto status = proc.getStatusText();
    status << "\n" << (table.sequential ? "Sequential mode: each key plays the next scale degree; the root is on "
                                        : "12-key mode: each key is retuned. Root: ")
           << MicroMaqamProcessor::noteNames()[params.rootPc] << "4 (MIDI " << table.rootKey << ").";
    if (orn.enabled)
        status << (pb ? "  Ornaments on." : "  Ornaments need the Pitch bend output.");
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
    g.setFont (juce::FontOptions (14.0f));
    g.drawText ("v" + juce::String (JucePlugin_VersionString).upToLastOccurrenceOf (".0", false, false),
                t.withTrimmedLeft (196), juce::Justification::centredLeft);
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

    auto row = [&] (int h) { auto r = left.removeFromTop (h); left.removeFromTop (9); return r; };
    auto labelled = [&] (juce::Rectangle<int> r, juce::Component& c, int controlHeight = 26)
    {
        for (auto& [comp, l] : labelMap) if (comp == &c) l->setBounds (r.removeFromTop (18));
        c.setBounds (r.removeFromTop (controlHeight));
    };
    auto half = [] (juce::Rectangle<int> r, bool second) { return second ? r.withTrimmedLeft (r.getWidth() / 2 + 6) : r.withWidth (r.getWidth() / 2 - 6); };

    {   // page selector
        auto r = row (30);
        const int w = r.getWidth() / 3;
        for (int i = 0; i < 3; ++i) pageButtons[i].setBounds (i == 2 ? r : r.removeFromLeft (w));
        left.removeFromTop (4);
    }
    const auto content = left;

    // Tuning page
    left = content;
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

    // Ornaments page
    left = content;
    ornOnButton.setBounds (row (36));
    {
        auto r = row (44);
        for (auto& [comp, l] : labelMap) if (comp == &meendButton) l->setBounds (r.removeFromTop (18));
        auto b = r.removeFromTop (26);
        const int widths[] = { 72, 56, 140 };
        meendButton.setBounds (b.removeFromLeft (widths[0]));
        kanButton.setBounds (b.removeFromLeft (widths[1]));
        andolanButton.setBounds (b.removeFromLeft (widths[2]));
        gamakButton.setBounds (b);
    }
    labelled (row (44), *styleSeg);
    labelled (row (44), ornAutoSlider);
    labelled (row (44), *ctrlSeg);
    labelled (row (44), glideSlider);
    ornInfo.setBounds (left.withTrimmedTop (4));

    // User scale page
    left = content;
    labelled (row (44), nameEditor);
    { auto r = row (28); fromCurrentButton.setBounds (half (r, false)); from12Button.setBounds (half (r, true)); }
    labelled (row (18 + 228), degreeViewport, 228);
    degreeEditor.setSize (degreeViewport.getWidth() - degreeViewport.getScrollBarThickness() - 2, degreeEditor.getHeight());
    degreeEditor.resized();
    { auto r = row (28); addDegreeButton.setBounds (half (r, false)); removeDegreeButton.setBounds (half (r, true)); }
    labelled (row (18 + 96), libraryList, 96);
    {
        auto r = row (28);
        const int w = r.getWidth() / 3;
        saveLibButton.setBounds (r.removeFromLeft (w).reduced (2, 0));
        loadLibButton.setBounds (r.removeFromLeft (w).reduced (2, 0));
        deleteLibButton.setBounds (r.reduced (2, 0));
    }
    userHint.setBounds (left);

    // right side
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
    lnf.setColour (juce::TextEditor::backgroundColourId, Colours_::panel);
    lnf.setColour (juce::TextEditor::outlineColourId, line);
    lnf.setColour (juce::TextEditor::textColourId, text);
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
