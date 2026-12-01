#include "PluginEditor.h"

namespace
{
    juce::String u (const char* s) { return juce::String::fromUTF8 (s); }
    juce::String u (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }

    // Nom de note 12-TET le plus proche + écart en cents, pour une hauteur absolue en cents depuis Do
    juce::String nearestName (double absCents)
    {
        const auto names = MicroMaqamProcessor::noteNames();
        const int n = (int) std::lround (absCents / 100.0);
        const double dev = absCents - n * 100.0;
        juce::String s = names[mm::posMod (n, 12)];
        if (std::abs (dev) >= 0.5)
            s << " " << (dev > 0 ? "+" : "") << juce::String (dev, 1) << "c";
        return s;
    }
}

// ============================================================ ScaleCircle

void ScaleCircle::paint (juce::Graphics& g)
{
    using namespace Colours_;
    auto area = getLocalBounds().toFloat().reduced (22.0f);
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

    const bool octave = std::abs (scale.period - 1200.0) < 0.01;
    if (octave)
    {
        // repères 12-TET, avec nom des notes (la fondamentale est en haut)
        const auto names = MicroMaqamProcessor::noteNames();
        g.setFont (juce::FontOptions (11.0f));
        for (int i = 0; i < 12; ++i)
        {
            auto p1 = pointAt (i / 12.0, r - 6), p2 = pointAt (i / 12.0, r + 2);
            g.setColour (line.brighter (0.3f));
            g.drawLine ({ p1, p2 }, 1.0f);
            auto lp = pointAt (i / 12.0, r + 13);
            g.setColour (dim);
            g.drawText (names[(root + i) % 12], juce::Rectangle<float> (40, 14).withCentre (lp), juce::Justification::centred);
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
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (juce::String ((int) scale.cents.size()) + u (" degrés"), juce::Rectangle<float> (120, 16).withCentre (c),
                juce::Justification::centred);
}

// ============================================================ KeyStrip

void KeyStrip::paint (juce::Graphics& g)
{
    using namespace Colours_;
    const int firstKey = 48, numOct = 3;                 // Do3 .. Si5
    const auto b = getLocalBounds().toFloat();
    const int whites = numOct * 7;
    const float ww = b.getWidth() / whites;
    const bool isBlack[12] = { 0,1,0,1,0,0,1,0,1,0,1,0 };

    auto label = [&] (int key) -> juce::String
    {
        if (table.muted[(size_t) key]) return "x";
        if (table.sequential) return table.degree[(size_t) key] >= 0 ? juce::String (table.degree[(size_t) key] + 1) : juce::String();
        const int dev = (int) std::lround ((table.semis[(size_t) key] - key) * 100.0);
        return dev == 0 ? juce::String ("0") : (dev > 0 ? "+" : "") + juce::String (dev);
    };

    auto keyColour = [&] (int key, bool black)
    {
        if (table.muted[(size_t) key]) return black ? juce::Colour (0xff121216) : juce::Colour (0xff4a4a52);
        const int deg = table.degree[(size_t) key];
        if (deg == 0) return gold;
        const double devC = (table.semis[(size_t) key] - key) * 100.0;
        const bool micro = ! table.sequential && std::abs (devC - 100.0 * std::round (devC / 100.0)) > 1.0;
        if (deg < 0) return black ? juce::Colour (0xff141418) : juce::Colour (0xff8c8c96);
        if (micro) return black ? teal.darker (0.3f) : teal.brighter (0.4f);
        return black ? juce::Colour (0xff5a5a72) : juce::Colour (0xfff2efe6);
    };

    g.setFont (juce::FontOptions (10.0f));
    int w = 0;
    for (int k = firstKey; k < firstKey + numOct * 12; ++k)
    {
        if (isBlack[k % 12]) continue;
        juce::Rectangle<float> r (b.getX() + w * ww, b.getY(), ww - 1.0f, b.getHeight());
        g.setColour (keyColour (k, false));
        g.fillRoundedRectangle (r, 2.0f);
        g.setColour (Colours_::bg);
        g.drawText (label (k), r.removeFromBottom (16), juce::Justification::centred);
        ++w;
    }
    w = 0;
    for (int k = firstKey; k < firstKey + numOct * 12; ++k)
    {
        if (! isBlack[k % 12]) { ++w; continue; }
        juce::Rectangle<float> r (b.getX() + w * ww - ww * 0.32f, b.getY(), ww * 0.64f, b.getHeight() * 0.58f);
        g.setColour (keyColour (k, true));
        g.fillRoundedRectangle (r, 2.0f);
        g.setColour (Colours_::text);
        g.drawText (label (k), r.removeFromBottom (14), juce::Justification::centred);
    }
}

// ============================================================ Editor

juce::Label& MicroMaqamEditor::makeLabel (const char* t)
{
    auto* l = labels.add (new juce::Label ({}, u (t)));
    l->setFont (juce::FontOptions (12.5f));
    l->setColour (juce::Label::textColourId, Colours_::dim);
    addAndMakeVisible (l);
    return *l;
}

MicroMaqamEditor::MicroMaqamEditor (MicroMaqamProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    using namespace Colours_;
    lnf.setColourScheme ({ bg, panel, panel, line, text, gold.withAlpha (0.8f), bg, panel, text });
    lnf.setColour (juce::Slider::thumbColourId, gold);
    lnf.setColour (juce::Slider::trackColourId, gold.withAlpha (0.5f));
    lnf.setColour (juce::ComboBox::arrowColourId, gold);
    lnf.setColour (juce::PopupMenu::headerTextColourId, gold);
    lnf.setColour (juce::ToggleButton::tickColourId, gold);
    setLookAndFeel (&lnf);

    // --- menu des gammes, groupé par tradition ---
    std::string cat;
    const auto& all = mm::builtinScales();
    for (size_t i = 0; i < all.size(); ++i)
    {
        if (all[i].category != cat) { cat = all[i].category; scaleBox.addSectionHeading (u (cat)); }
        scaleBox.addItem (u (all[i].name), (int) i + 1);
    }
    scaleBox.addSectionHeading (u ("Personnalisée"));
    scaleBox.addItem (u ("Personnalisée : ") + proc.getCustomScaleName(), (int) all.size() + 1);

    rootBox.addItemList (MicroMaqamProcessor::noteNames(), 1);
    mappingBox.addItemList ({ u ("Auto (12 notes si ≤ 12 degrés, sinon séquentiel)"), u ("Clavier 12 notes (ré-accorde chaque touche)"),
                              u ("Séquentiel (1 touche = 1 degré)") }, 1);
    unmappedBox.addItemList ({ u ("Jouer en 12-TET"), u ("Muettes"), u ("Degré le plus proche") }, 1);
    outputBox.addItemList ({ u ("Pitch bend multicanal (MPE) - tout instrument"), u ("MIDI Tuning Standard (SysEx)"),
                             u ("MTS-ESP (instruments compatibles)") }, 1);

    for (auto* c : { &scaleBox, &rootBox, &mappingBox, &unmappedBox, &outputBox }) addAndMakeVisible (c);

    for (auto* s : { &fineSlider, &refASlider, &bendSlider, &pbInSlider, &chFirstSlider, &chLastSlider })
    {
        s->setSliderStyle (juce::Slider::LinearHorizontal);
        s->setTextBoxStyle (juce::Slider::TextBoxRight, false, 56, 22);
        addAndMakeVisible (s);
    }

    rpnToggle.setButtonText (u ("Envoyer la plage de bend à l'instrument (RPN 0)"));
    addAndMakeVisible (rpnToggle);

    importButton.setButtonText (u ("Importer un .scl..."));
    importButton.onClick = [this] { importScala(); };
    resendButton.setButtonText (u ("Renvoyer l'accordage"));
    resendButton.onClick = [this] { proc.resendTuning(); };
    addAndMakeVisible (importButton);
    addAndMakeVisible (resendButton);

    auto& st = proc.apvts;
    scaleAtt    = std::make_unique<ComboAtt> (st, ParamIDs::scale, scaleBox);
    rootAtt     = std::make_unique<ComboAtt> (st, ParamIDs::root, rootBox);
    mappingAtt  = std::make_unique<ComboAtt> (st, ParamIDs::mapping, mappingBox);
    unmappedAtt = std::make_unique<ComboAtt> (st, ParamIDs::unmapped, unmappedBox);
    outputAtt   = std::make_unique<ComboAtt> (st, ParamIDs::output, outputBox);
    fineAtt     = std::make_unique<SliderAtt> (st, ParamIDs::rootFine, fineSlider);
    refAAtt     = std::make_unique<SliderAtt> (st, ParamIDs::refA, refASlider);
    bendAtt     = std::make_unique<SliderAtt> (st, ParamIDs::bendRange, bendSlider);
    pbInAtt     = std::make_unique<SliderAtt> (st, ParamIDs::pbIn, pbInSlider);
    chFirstAtt  = std::make_unique<SliderAtt> (st, ParamIDs::chFirst, chFirstSlider);
    chLastAtt   = std::make_unique<SliderAtt> (st, ParamIDs::chLast, chLastSlider);
    rpnAtt      = std::make_unique<ButtonAtt> (st, ParamIDs::sendRpn, rpnToggle);

    // libellés (dans l'ordre utilisé par resized)
    for (auto* t : { "Gamme", "Note fondamentale", "Ajustement fin (cents)", "Diapason La4 (Hz)", "Disposition du clavier",
                     "Touches hors gamme (mode 12 notes)", "Méthode de sortie vers l'instrument",
                     "Plage bend instrument (±demi-tons)", "Molette pitch bend (±demi-tons)", "Premier canal", "Dernier canal" })
        makeLabel (t);

    scaleTitle.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    scaleTitle.setColour (juce::Label::textColourId, gold);
    scaleInfo.setFont (juce::FontOptions (13.0f));
    scaleInfo.setColour (juce::Label::textColourId, text);
    statusLabel.setFont (juce::FontOptions (12.5f));
    statusLabel.setColour (juce::Label::textColourId, dim);
    statusLabel.setJustificationType (juce::Justification::topLeft);
    statusLabel.setMinimumHorizontalScale (1.0f);
    for (auto* l : { &scaleTitle, &scaleInfo, &statusLabel }) addAndMakeVisible (l);

    degreeList.setMultiLine (true);
    degreeList.setReadOnly (true);
    degreeList.setScrollbarsShown (true);
    degreeList.setCaretVisible (false);
    degreeList.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 12.5f, juce::Font::plain));
    degreeList.setColour (juce::TextEditor::backgroundColourId, panel);
    degreeList.setColour (juce::TextEditor::outlineColourId, line);
    degreeList.setColour (juce::TextEditor::textColourId, text);
    addAndMakeVisible (degreeList);
    addAndMakeVisible (circle);
    addAndMakeVisible (keys);

    setSize (940, 640);
    refresh (true);
    startTimerHz (12);
}

MicroMaqamEditor::~MicroMaqamEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void MicroMaqamEditor::importScala()
{
    chooser = std::make_unique<juce::FileChooser> (u ("Choisir un fichier Scala"), juce::File(), "*.scl");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (! f.existsAsFile()) return;
        juce::String err;
        if (! proc.importScala (f, err))
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, u ("Fichier Scala invalide"), err);
            return;
        }
        scaleBox.changeItemText (MicroMaqamProcessor::customScaleIndex() + 1, u ("Personnalisée : ") + proc.getCustomScaleName());
        refresh (true);
    });
}

void MicroMaqamEditor::timerCallback() { refresh (false); }

void MicroMaqamEditor::refresh (bool force)
{
    const auto scale = proc.getCurrentScale();
    const auto params = proc.getTuningParams();
    const auto table = mm::computeTuning (scale, params);

    // clé de comparaison : nom + racine + nombre de degrés + période
    std::string key = scale.name + "|" + std::to_string (params.rootPc) + "|" + std::to_string (scale.size()) + "|" + std::to_string (scale.period);
    for (double c : scale.cents) key += "," + std::to_string (c);

    if (force || key != lastScaleKey)
    {
        lastScaleKey = key;
        scaleTitle.setText (u (scale.name) + u (" sur ") + MicroMaqamProcessor::noteNames()[params.rootPc], juce::dontSendNotification);
        scaleInfo.setText (u (scale.category) + u ("  -  ") + u (scale.info), juce::dontSendNotification);
        circle.setData (scale, params.rootPc);

        juce::String list;
        list << u ("Deg.    Cents   Note proche\n");
        for (int i = 0; i < scale.size(); ++i)
        {
            const double c = scale.cents[(size_t) i];
            list << juce::String (i + 1).paddedLeft (' ', 3) << "  " << juce::String (c, 1).paddedLeft (' ', 7) << "   "
                 << nearestName (params.rootPc * 100.0 + c) << "\n";
        }
        list << u (" ---  ") << juce::String (scale.period, 1).paddedLeft (' ', 7) << u ("   (période)\n");
        degreeList.setText (list, false);
        if (scaleBox.getNumItems() > 0)
            scaleBox.changeItemText (MicroMaqamProcessor::customScaleIndex() + 1, u ("Personnalisée : ") + proc.getCustomScaleName());
    }

    if (force || table != lastTable)
    {
        lastTable = table;
        keys.setData (table);
    }

    const auto mode = (mm::OutputMode) outputBox.getSelectedItemIndex();
    const bool pb = mode == mm::OutputMode::PitchBend;
    for (juce::Component* c : { (juce::Component*) &bendSlider, (juce::Component*) &chFirstSlider, (juce::Component*) &chLastSlider,
                                (juce::Component*) &rpnToggle, (juce::Component*) &pbInSlider })
        c->setEnabled (pb);
    unmappedBox.setEnabled (! table.sequential);

    auto status = proc.getStatusText();
    status << "\n" << (table.sequential ? u ("Mode séquentiel : chaque touche du clavier joue le degré suivant ; la fondamentale est sur ")
                                        : u ("Mode 12 notes : chaque touche est ré-accordée ; les chiffres indiquent l'écart en cents. Fondamentale : "))
           << MicroMaqamProcessor::noteNames()[params.rootPc] << "4 (MIDI " << table.rootKey << ").";
    if (status != lastStatus) { lastStatus = status; statusLabel.setText (status, juce::dontSendNotification); }
}

void MicroMaqamEditor::paint (juce::Graphics& g)
{
    using namespace Colours_;
    g.fillAll (bg);
    auto top = getLocalBounds().removeFromTop (44);
    g.setColour (panel);
    g.fillRect (top);
    g.setColour (gold);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("MicroMaqam", top.reduced (16, 0), juce::Justification::centredLeft);
    g.setColour (dim);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (u ("Gammes microtonales : maqamat, makamlar, dastgah, ragas, EDO, Scala"), top.reduced (16, 0),
                juce::Justification::centredRight);
    g.setColour (line);
    g.drawVerticalLine (372, 56.0f, (float) getHeight() - 12.0f);
}

void MicroMaqamEditor::resized()
{
    auto area = getLocalBounds().reduced (16).withTrimmedTop (44);
    auto left = area.removeFromLeft (340);
    area.removeFromLeft (32);

    int li = 0;
    auto row = [&] (int h = 24) { auto r = left.removeFromTop (h); left.removeFromTop (8); return r; };
    auto labelled = [&] (juce::Rectangle<int> r, juce::Component& c)
    {
        labels[li++]->setBounds (r.removeFromTop (16));
        c.setBounds (r.removeFromTop (24));
    };
    auto half = [] (juce::Rectangle<int> r, bool second) { return second ? r.withTrimmedLeft (r.getWidth() / 2 + 6) : r.withWidth (r.getWidth() / 2 - 6); };

    labelled (row (40), scaleBox);
    { auto r = row (26); importButton.setBounds (half (r, false)); resendButton.setBounds (half (r, true)); }
    { auto r = row (40); labelled (half (r, false), rootBox); labelled (half (r, true), fineSlider); }
    labelled (row (40), refASlider);
    labelled (row (40), mappingBox);
    labelled (row (40), unmappedBox);
    labelled (row (40), outputBox);
    { auto r = row (40); labelled (half (r, false), bendSlider); labelled (half (r, true), pbInSlider); }
    { auto r = row (40); labelled (half (r, false), chFirstSlider); labelled (half (r, true), chLastSlider); }
    rpnToggle.setBounds (row (24));

    scaleTitle.setBounds (area.removeFromTop (28));
    scaleInfo.setBounds (area.removeFromTop (20));
    area.removeFromTop (8);
    auto mid = area.removeFromTop (280);
    circle.setBounds (mid.removeFromLeft (290));
    mid.removeFromLeft (12);
    degreeList.setBounds (mid);
    area.removeFromTop (14);
    keys.setBounds (area.removeFromTop (92));
    area.removeFromTop (10);
    statusLabel.setBounds (area);
}
