#include "Editor.h"

using namespace juce;

Panel* GravEditor::newPanel (const String& title, int cols, int cellH)
{
    auto* p = new Panel();
    p->title = title; p->cols = cols; p->cellH = cellH;
    panels.add (p);
    return p;
}

Knob* GravEditor::addKnob (Panel& p, int idx, const String& label)
{
    auto* k = new Knob (proc.apvts, idx, label);
    owned.add (k);
    p.add (k);
    return k;
}

GravEditor::GravEditor (GravProc& p)
    : AudioProcessorEditor (&p), proc (p), viz (p), matrix (p.apvts), wave (p),
      fxChain (p.apvts, FX_CHAIN)
{
    setLookAndFeel (&laf);
    // ---- global macros + master
    macroPanel = newPanel ("Macros  /  Master", 5, 82);
    addKnob (*macroPanel, MAC1, "Macro 1"); addKnob (*macroPanel, MAC2, "Macro 2");
    addKnob (*macroPanel, MAC3, "Macro 3"); addKnob (*macroPanel, MAC4, "Macro 4");
    addKnob (*macroPanel, M_VOL, "Master");
    addAndMakeVisible (*macroPanel);

    // ---- independent oscillator and voice pages
    {
        auto* a = newPanel ("Osc A  -  Source", 4, 70);
        a->setExtra (&wave, 100);
        auto* sourceMode = new Choice (proc.apvts, A_MODE); owned.add (sourceMode); a->add (sourceMode);
        sampleButton = new TextButton ("Load Sample");
        sampleButton->setTooltip ("Load audio for Granular and Sampler engines. Sampler uses one-shot playback rooted at MIDI C4.");
        sampleButton->onClick = [this] { showSampleChooser(); };
        owned.add (sampleButton); a->add (sampleButton);
        addKnob (*a, A_WAVE, "WT Pos"); addKnob (*a, A_WARP, "WT Warp"); addKnob (*a, A_OCT, "Octave");
        addKnob (*a, A_SEMI, "Semi"); addKnob (*a, A_FINE, "Fine");
        addKnob (*a, A_LEVEL, "Level"); addKnob (*a, A_UNI, "WT Voices"); addKnob (*a, A_DETUNE, "WT Detune");
        addKnob (*a, A_SPREAD, "Spread");
        addKnob (*a, GR_SIZE, "Grain Size"); addKnob (*a, GR_DENSITY, "Density");
        addKnob (*a, GR_POS, "Grain Position"); addKnob (*a, GR_JITTER, "Jitter");

        auto* b = newPanel ("Osc B  -  Gravity Field", 4, 100);
        addKnob (*b, B_LEVEL, "Level"); addKnob (*b, B_PULL, "Pull"); addKnob (*b, B_CHAOS, "Chaos");
        addKnob (*b, B_BRIGHT, "Bright"); addKnob (*b, B_OCT, "Octave"); addKnob (*b, B_SWIRL, "Swirl");
        addKnob (*b, SUB_LEVEL, "Sub"); addKnob (*b, NOISE_LEVEL, "Noise");

        auto* f = newPanel ("Filter", 2, 84);
        auto* ft = new Choice (proc.apvts, F_TYPE); owned.add (ft); f->setExtra (ft, 26);
        addKnob (*f, F_CUT, "Cutoff"); addKnob (*f, F_RES, "Reso");
        addKnob (*f, F_DRIVE, "Drive"); addKnob (*f, F_KEY, "Key Trk");

        auto* e = newPanel ("Envelopes  -  Amp / Mod", 4, 84);
        addKnob (*e, AE_A, "Amp A"); addKnob (*e, AE_D, "Amp D"); addKnob (*e, AE_S, "Amp S"); addKnob (*e, AE_R, "Amp R");
        addKnob (*e, ME_A, "Mod A"); addKnob (*e, ME_D, "Mod D"); addKnob (*e, ME_S, "Mod S"); addKnob (*e, ME_R, "Mod R");

        pages[0].addAndMakeVisible (*a);
        pages[1].addAndMakeVisible (viz);
        pages[1].addAndMakeVisible (*b);
        pages[2].addAndMakeVisible (*f);
        pages[2].addAndMakeVisible (*e);
    }

    // ---- MODULATION page
    {
        auto* l1 = newPanel ("LFO 1", 1, 76);
        auto* s1 = new Choice (proc.apvts, L1_SHAPE); owned.add (s1); l1->setExtra (s1, 22);
        addKnob (*l1, L1_RATE, "Rate");
        auto* l2 = newPanel ("LFO 2", 1, 76);
        auto* s2 = new Choice (proc.apvts, L2_SHAPE); owned.add (s2); l2->setExtra (s2, 22);
        addKnob (*l2, L2_RATE, "Rate");
        auto* l3 = newPanel ("LFO 3", 1, 76);
        auto* s3 = new Choice (proc.apvts, L3_SHAPE); owned.add (s3); l3->setExtra (s3, 22);
        addKnob (*l3, L3_RATE, "Rate");
        auto* mm = newPanel ("Modulation Matrix  -  12 slots", 1, 0);
        mm->setExtra (&matrix, 0);
        mm->caption = "";
        for (auto* pn : { l1, l2, l3, mm }) pages[3].addAndMakeVisible (*pn);
    }

    // ---- EFFECTS page
    {
        auto* c = newPanel ("Chorus", 3, 84);
        addKnob (*c, CH_MIX, "Mix"); addKnob (*c, CH_RATE, "Rate"); addKnob (*c, CH_DEPTH, "Depth");
        c->setActiveParameter (proc.apvts, CH_MIX);
        auto* d = newPanel ("Ping-Pong Delay", 3, 84);
        addKnob (*d, DL_TIME, "Time"); addKnob (*d, DL_FB, "Feedback"); addKnob (*d, DL_MIX, "Mix");
        d->setActiveParameter (proc.apvts, DL_MIX);
        auto* r = newPanel ("Reverb", 3, 84);
        addKnob (*r, RV_SIZE, "Size"); addKnob (*r, RV_DAMP, "Damp"); addKnob (*r, RV_MIX, "Mix");
        r->setActiveParameter (proc.apvts, RV_MIX);
        auto* sat = newPanel ("Saturation", 3, 84);
        addKnob (*sat, FX_DIST_DRIVE, "Drive"); addKnob (*sat, FX_DIST_TONE, "Tone"); addKnob (*sat, FX_DIST_MIX, "Mix");
        sat->setActiveParameter (proc.apvts, FX_DIST_MIX);
        auto* ph = newPanel ("Phaser", 3, 84);
        addKnob (*ph, FX_PH_RATE, "Rate"); addKnob (*ph, FX_PH_DEPTH, "Depth"); addKnob (*ph, FX_PH_MIX, "Mix");
        ph->setActiveParameter (proc.apvts, FX_PH_MIX);
        auto* width = newPanel ("Stereo Width", 1, 84);
        addKnob (*width, FX_WIDTH, "Width");
        width->setActiveParameter (proc.apvts, FX_WIDTH);
        for (auto* pn : { c, sat, ph, d, r, width }) pages[4].addAndMakeVisible (*pn);
        fxChainLabel.setText ("FX CHAIN", dontSendNotification);
        fxChainLabel.setFont (Font (FontOptions (10.f, Font::bold)));
        fxChainLabel.setColour (Label::textColourId, pal::dim);
        fxChainLabel.setJustificationType (Justification::centredRight);
        fxChain.cb.setTooltip ("Choose the signal order for the effect chain.");
        pages[4].addAndMakeVisible (fxChainLabel);
        pages[4].addAndMakeVisible (fxChain);
    }

    for (int i = 0; i < 5; ++i) addChildComponent (pages[i]);

    // ---- header: tabs + preset browser
    const char* names[5] = { "OSC A", "OSC B", "VOICE", "MOD", "EFFECTS" };
    for (int i = 0; i < 5; ++i)
    {
        tabs[i].setButtonText (names[i]);
        tabs[i].setClickingTogglesState (true);
        tabs[i].setRadioGroupId (77);
        const Colour accents[] = { pal::cyan, pal::mag, pal::amber, pal::cyan, pal::mag };
        tabs[i].setColour (TextButton::buttonOnColourId, accents[i].withAlpha (0.17f));
        tabs[i].setColour (TextButton::textColourOffId, pal::dim);
        tabs[i].setColour (TextButton::textColourOnId, pal::text);
        tabs[i].onClick = [this, i] { showPage (i); };
        addAndMakeVisible (tabs[i]);
    }
    tabs[0].setToggleState (true, dontSendNotification);

    prevBtn.setButtonText ("<");
    nextBtn.setButtonText (">");
    prevBtn.onClick = [this] { proc.setPreset (proc.currentPreset.load() - 1); };
    nextBtn.onClick = [this] { proc.setPreset (proc.currentPreset.load() + 1); };
    presetBtn.onClick = [this] { showPresetMenu(); };
    addAndMakeVisible (prevBtn); addAndMakeVisible (nextBtn); addAndMakeVisible (presetBtn);

    showPage (0);
    updatePresetText();
    startTimerHz (10);
    setResizable (true, true);
    setResizeLimits (960, 700, 1600, 1000);
    setSize (1200, 820);
}

GravEditor::~GravEditor() { setLookAndFeel (nullptr); }

void GravEditor::showPage (int idx)
{
    for (int i = 0; i < 5; ++i) pages[i].setVisible (i == idx);
}

void GravEditor::updatePresetText()
{
    const int idx = proc.currentPreset.load();
    const auto& ps = factoryPresets();
    if (idx >= 0 && idx < (int) ps.size())
        presetBtn.setButtonText (String (ps[(size_t) idx].name) + "    |    " + ps[(size_t) idx].cat);
    shownPreset = idx;
}

void GravEditor::timerCallback()
{
    if (shownPreset != proc.currentPreset.load()) updatePresetText();
    for (int i = 9; i < 15; ++i)
        panels[i]->repaint();
}

void GravEditor::showPresetMenu()
{
    const auto& ps = factoryPresets();
    StringArray cats;
    for (auto& p : ps) cats.addIfNotAlreadyThere (p.cat);

    PopupMenu menu;
    for (auto& c : cats)
    {
        PopupMenu sub;
        for (int i = 0; i < (int) ps.size(); ++i)
            if (c == ps[(size_t) i].cat)
                sub.addItem (i + 1, ps[(size_t) i].name, true, i == proc.currentPreset.load());
        menu.addSubMenu (c, sub);
    }

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (&presetBtn),
                        [this] (int result) { if (result > 0) proc.setPreset (result - 1); });
}

void GravEditor::showSampleChooser()
{
    sampleChooser = std::make_unique<FileChooser> ("Load an audio sample",
        File::getSpecialLocation (File::userHomeDirectory),
        "*.wav;*.aif;*.aiff;*.flac;*.ogg");
    const Component::SafePointer<GravEditor> safeThis (this);
    sampleChooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
        [safeThis] (const FileChooser& chooser)
        {
            if (safeThis == nullptr) return;
            const auto file = chooser.getResult();
            if (! file.existsAsFile()) return;

            String error;
            if (! safeThis->proc.loadSampleFile (file, error))
                AlertWindow::showMessageBoxAsync (AlertWindow::WarningIcon, "Sample load failed", error);
        });
}

void GravEditor::paint (Graphics& g)
{
    g.setGradientFill (ColourGradient (Colour (0xff172236), 0.f, 0.f, pal::bg,
                                       (float) getWidth(), (float) getHeight(), false));
    g.fillAll();

    g.setGradientFill (ColourGradient (pal::cyan.withAlpha (0.08f), 90.f, 130.f,
                                       Colours::transparentBlack, 330.f, 390.f, true));
    g.fillEllipse (-180.f, -130.f, 520.f, 520.f);
    g.setGradientFill (ColourGradient (pal::mag.withAlpha (0.055f), (float) getWidth() - 100.f,
                                       (float) getHeight() - 90.f, Colours::transparentBlack,
                                       (float) getWidth() - 430.f, (float) getHeight() - 430.f, true));
    g.fillEllipse ((float) getWidth() - 500.f, (float) getHeight() - 500.f, 620.f, 620.f);

    g.setColour (pal::text.withAlpha (0.018f));
    for (int x = 28; x < getWidth(); x += 56)
        g.drawVerticalLine ((float) x, 0.f, (float) getHeight());
    for (int y = 28; y < getHeight(); y += 56)
        g.drawHorizontalLine (y, 0.f, (float) getWidth());
    g.setColour (pal::cyan.withAlpha (0.08f));
    for (int x = 28; x < getWidth(); x += 56)
        for (int y = 28; y < getHeight(); y += 56)
            g.fillEllipse ((float) x - 1.f, (float) y - 1.f, 2.f, 2.f);

    g.setColour (pal::edge.withAlpha (0.7f));
    g.drawHorizontalLine (83, 22.f, (float) getWidth() - 22.f);
    g.setGradientFill (ColourGradient (pal::cyan.withAlpha (0.9f), 22.f, 0.f, pal::mag.withAlpha (0.9f),
                                       (float) getWidth() - 22.f, 0.f, false));
    g.fillRect (22.f, 83.f, (float) getWidth() - 44.f, 1.f);

    const Point<float> markCentre (34.f, 28.f);
    g.setColour (pal::cyan.withAlpha (0.1f));
    g.fillEllipse (14.f, 8.f, 40.f, 40.f);
    g.setColour (pal::edge.brighter (0.25f));
    g.drawEllipse (16.f, 10.f, 36.f, 36.f, 1.f);
    Path orbit;
    orbit.addCentredArc (markCentre.x, markCentre.y, 15.f, 5.5f, -0.55f, 0.f,
                         MathConstants<float>::twoPi, true);
    g.setGradientFill (ColourGradient (pal::cyan, 18.f, 18.f, pal::mag, 50.f, 38.f, false));
    g.strokePath (orbit, PathStrokeType (1.8f));
    g.setColour (pal::text);
    g.fillEllipse (30.f, 24.f, 8.f, 8.f);
    g.setColour (pal::amber);
    g.fillEllipse (42.f, 16.f, 4.f, 4.f);

    g.setGradientFill (ColourGradient (pal::text, 60.f, 10.f, pal::cyan, 250.f, 42.f, false));
    g.setFont (Font (FontOptions (23.f, Font::bold)));
    g.drawText ("ASTRAEON", 62, 8, 214, 30, Justification::centredLeft);
    g.setColour (pal::dim);
    g.setFont (Font (FontOptions (9.f, Font::bold)));
    g.drawText ("ORBITAL SYNTHESIS  /  VIRTUAL INSTRUMENT", 64, 42, 250, 12, Justification::centredLeft);

    g.setColour (pal::dim.withAlpha (0.72f));
    g.setFont (Font (FontOptions (9.f, Font::bold)));
    g.drawText ("DUAL OSCILLATOR  /  12 MOD ROUTES  /  6 FX MODULES",
                24, getHeight() - 21, getWidth() - 48, 12, Justification::centredLeft);
    g.setColour (pal::cyan.withAlpha (0.75f));
    g.fillEllipse ((float) getWidth() - 31.f, (float) getHeight() - 20.f, 5.f, 5.f);
}

void GravEditor::resized()
{
    if (panels.size() < 15 || macroPanel == nullptr) return;
    auto r = getLocalBounds().reduced (22, 12);

    // header
    auto head = r.removeFromTop (66);
    head.removeFromLeft (268);
    auto tabArea = head.removeFromLeft (390).reduced (0, 13);
    const int tabWidth = tabArea.getWidth() / 5;
    for (int i = 0; i < 5; ++i)
        tabs[i].setBounds (tabArea.removeFromLeft (tabWidth).reduced (3, 0));
    auto presetArea = head.reduced (0, 13);
    nextBtn.setBounds (presetArea.removeFromRight (30));
    presetArea.removeFromRight (5);
    prevBtn.setBounds (presetArea.removeFromRight (30));
    presetArea.removeFromRight (5);
    presetBtn.setBounds (presetArea);

    // global macro strip
    r.removeFromTop (8);
    auto top = r.removeFromTop (jlimit (112, 132, getHeight() * 16 / 100));
    macroPanel->setBounds (top);

    // pages
    r.removeFromTop (10);
    r.removeFromBottom (24);
    for (int i = 0; i < 5; ++i) pages[i].setBounds (r);

    const int W = r.getWidth(), H = r.getHeight();
    panels[1]->setBounds (0, 0, W, H);

    const int oscillatorGap = 12;
    const int gravityViewWidth = roundToInt ((float) (W - oscillatorGap) * 0.54f);
    viz.setBounds (0, 0, gravityViewWidth, H);
    panels[2]->setBounds (gravityViewWidth + oscillatorGap, 0,
                          W - gravityViewWidth - oscillatorGap, H);

    const int voiceGap = 10;
    const int filterWidth = roundToInt ((float) (W - voiceGap) * 0.32f);
    panels[3]->setBounds (0, 0, filterWidth, H);
    panels[4]->setBounds (filterWidth + voiceGap, 0, W - filterWidth - voiceGap, H);

    // modulation page
    const int sideWidth = jlimit (180, 240, W / 5);
    const int modulationGap = 7;
    const int lfoHeight = (H - modulationGap * 2) / 3;
    panels[5]->setBounds (0, 0, sideWidth, lfoHeight);
    panels[6]->setBounds (0, lfoHeight + modulationGap, sideWidth, lfoHeight);
    panels[7]->setBounds (0, (lfoHeight + modulationGap) * 2,
                          sideWidth, H - (lfoHeight + modulationGap) * 2);
    panels[8]->setBounds (sideWidth + modulationGap, 0, W - sideWidth - modulationGap, H);

    // effects page
    const int effectsGap = 10;
    const int fw = (W - effectsGap * 2) / 3;
    const int effectsTop = 30;
    const int effectsRowHeight = (H - effectsTop - effectsGap) / 2;
    fxChainLabel.setBounds (W - 245, 2, 78, 24);
    fxChain.setBounds (W - 160, 2, 152, 24);
    panels[9]->setBounds (0, effectsTop, fw, effectsRowHeight);
    panels[12]->setBounds (0, effectsTop + effectsRowHeight + effectsGap, fw,
                           H - effectsTop - effectsRowHeight - effectsGap);
    panels[13]->setBounds (fw + effectsGap, effectsTop + effectsRowHeight + effectsGap, fw,
                           H - effectsTop - effectsRowHeight - effectsGap);
    panels[10]->setBounds (fw + effectsGap, effectsTop, fw, effectsRowHeight);
    panels[11]->setBounds ((fw + effectsGap) * 2, effectsTop,
                           W - (fw + effectsGap) * 2, effectsRowHeight);
    panels[14]->setBounds ((fw + effectsGap) * 2, effectsTop + effectsRowHeight + effectsGap,
                           W - (fw + effectsGap) * 2, H - effectsTop - effectsRowHeight - effectsGap);
}
