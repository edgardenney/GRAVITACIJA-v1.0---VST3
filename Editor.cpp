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
    : AudioProcessorEditor (&p), proc (p), viz (p), matrix (p.apvts), wave (p.apvts)
{
    setLookAndFeel (&laf);
    addAndMakeVisible (viz);

    // ---- macros + master (next to the visualiser)
    macroPanel = newPanel ("Macros  /  Master", 4, 100);
    macroPanel->caption = "Route macros anywhere in the Modulation tab.";
    addKnob (*macroPanel, MAC1, "Macro 1"); addKnob (*macroPanel, MAC2, "Macro 2");
    addKnob (*macroPanel, MAC3, "Macro 3"); addKnob (*macroPanel, MAC4, "Macro 4");
    addKnob (*macroPanel, M_VOL, "Master");
    addAndMakeVisible (*macroPanel);

    // ---- SOUND page
    {
        auto* a = newPanel ("Osc A  -  Wavetable", 5, 84);
        a->setExtra (&wave, 70);
        addKnob (*a, A_WAVE, "Position"); addKnob (*a, A_WARP, "Warp"); addKnob (*a, A_OCT, "Octave");
        addKnob (*a, A_SEMI, "Semi"); addKnob (*a, A_FINE, "Fine");
        addKnob (*a, A_LEVEL, "Level"); addKnob (*a, A_UNI, "Unison"); addKnob (*a, A_DETUNE, "Detune");
        addKnob (*a, A_SPREAD, "Spread");

        auto* b = newPanel ("Osc B  -  Gravity", 4, 84);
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

        for (auto* pn : { a, b, f, e }) pages[0].addAndMakeVisible (*pn);
    }

    // ---- MODULATION page
    {
        auto* l1 = newPanel ("LFO 1", 1, 76);
        auto* s1 = new Choice (proc.apvts, L1_SHAPE); owned.add (s1); l1->setExtra (s1, 26);
        addKnob (*l1, L1_RATE, "Rate");
        auto* l2 = newPanel ("LFO 2", 1, 76);
        auto* s2 = new Choice (proc.apvts, L2_SHAPE); owned.add (s2); l2->setExtra (s2, 26);
        addKnob (*l2, L2_RATE, "Rate");
        auto* mm = newPanel ("Modulation Matrix  -  8 slots", 1, 0);
        mm->setExtra (&matrix, 0);
        mm->caption = "";
        for (auto* pn : { l1, l2, mm }) pages[1].addAndMakeVisible (*pn);
    }

    // ---- EFFECTS page
    {
        auto* c = newPanel ("Chorus", 3, 84);
        addKnob (*c, CH_MIX, "Mix"); addKnob (*c, CH_RATE, "Rate"); addKnob (*c, CH_DEPTH, "Depth");
        auto* d = newPanel ("Ping-Pong Delay", 3, 84);
        addKnob (*d, DL_TIME, "Time"); addKnob (*d, DL_FB, "Feedback"); addKnob (*d, DL_MIX, "Mix");
        auto* r = newPanel ("Reverb", 3, 84);
        addKnob (*r, RV_SIZE, "Size"); addKnob (*r, RV_DAMP, "Damp"); addKnob (*r, RV_MIX, "Mix");
        for (auto* pn : { c, d, r }) pages[2].addAndMakeVisible (*pn);
    }

    for (int i = 0; i < 3; ++i) addChildComponent (pages[i]);

    // ---- header: tabs + preset browser
    const char* names[3] = { "SOUND", "MODULATION", "EFFECTS" };
    for (int i = 0; i < 3; ++i)
    {
        tabs[i].setButtonText (names[i]);
        tabs[i].setClickingTogglesState (true);
        tabs[i].setRadioGroupId (77);
        tabs[i].onClick = [this, i] { showPage (i); };
        addAndMakeVisible (tabs[i]);
    }
    tabs[0].setToggleState (true, dontSendNotification);

    aboutBtn.setButtonText ("ABOUT");
    aboutBtn.onClick = [this] { aboutScreen.setVisible (true); aboutScreen.toFront (true); };
    aboutScreen.closeButton.onClick = [this] { aboutScreen.setVisible (false); };
    addAndMakeVisible (aboutBtn);
    addChildComponent (aboutScreen);

    prevBtn.setButtonText ("<");
    nextBtn.setButtonText (">");
    prevBtn.onClick = [this] { proc.setPreset (proc.currentPreset.load() - 1); };
    nextBtn.onClick = [this] { proc.setPreset (proc.currentPreset.load() + 1); };
    presetBtn.onClick = [this] { showPresetMenu(); };
    addAndMakeVisible (prevBtn); addAndMakeVisible (nextBtn); addAndMakeVisible (presetBtn);

    showPage (0);
    updatePresetText();
    startTimerHz (10);
    setSize (1120, 650);
}

GravEditor::~GravEditor() { setLookAndFeel (nullptr); }

void GravEditor::showPage (int idx)
{
    for (int i = 0; i < 3; ++i) pages[i].setVisible (i == idx);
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

void GravEditor::paint (Graphics& g)
{
    g.setGradientFill (ColourGradient (Colour (0xff0d1030), 0.f, 0.f, pal::bg, (float) getWidth(), (float) getHeight(), false));
    g.fillAll();

    // subtle starfield
    Random r (7);
    for (int i = 0; i < 90; ++i)
    {
        g.setColour (Colours::white.withAlpha (r.nextFloat() * 0.12f));
        g.fillEllipse (r.nextFloat() * (float) getWidth(), r.nextFloat() * (float) getHeight(), 1.6f, 1.6f);
    }

    // logo
    g.setColour (pal::cyan.withAlpha (0.9f));
    g.drawEllipse (18.f, 15.f, 30.f, 30.f, 1.4f);
    g.setColour (pal::mag.withAlpha (0.9f));
    g.drawEllipse (23.f, 20.f, 20.f, 20.f, 1.4f);
    g.setColour (Colours::white);
    g.fillEllipse (30.f, 27.f, 6.f, 6.f);
    g.setGradientFill (ColourGradient (pal::cyan, 20.f, 10.f, pal::mag, 260.f, 44.f, false));
    g.setFont (Font (FontOptions (30.f, Font::bold)));
    g.drawText ("CORE//SYNTH", 60, 10, 260, 40, Justification::centredLeft);
    g.setColour (pal::dim);
    g.setFont (Font (FontOptions (10.f)));
    g.drawText ("GRAVITY-DRIVEN HYBRID SYNTHESIZER", 62, 46, 300, 12, Justification::centredLeft);
}

void GravEditor::resized()
{
    if (panels.size() < 11 || macroPanel == nullptr) return;
    auto r = getLocalBounds().reduced (16, 0);

    // header
    auto head = r.removeFromTop (60);
    head.removeFromLeft (310);
    auto tabArea = head.removeFromLeft (330).reduced (0, 14);
    for (int i = 0; i < 3; ++i) tabs[i].setBounds (tabArea.removeFromLeft (108).reduced (2, 0));
    auto presetArea = head.reduced (0, 14);
    aboutBtn.setBounds (presetArea.removeFromRight (58));
    presetArea.removeFromRight (6);
    nextBtn.setBounds (presetArea.removeFromRight (32));
    presetArea.removeFromRight (4);
    prevBtn.setBounds (presetArea.removeFromRight (32));
    presetArea.removeFromRight (4);
    presetBtn.setBounds (presetArea);

    // top row: visualiser + macros
    r.removeFromTop (8);
    auto top = r.removeFromTop (250);
    viz.setBounds (top.removeFromLeft (560));
    top.removeFromLeft (12);
    macroPanel->setBounds (top);

    // pages
    r.removeFromTop (12);
    r.removeFromBottom (14);
    for (int i = 0; i < 3; ++i) pages[i].setBounds (r);

    const int W = r.getWidth(), H = r.getHeight();
    aboutScreen.setBounds (getLocalBounds());
    auto sound = Rectangle<int> (0, 0, W, H);
    auto cut = [&] (int w) { auto b = sound.removeFromLeft (w); sound.removeFromLeft (8); return b; };
    panels[1]->setBounds (cut (380));   // Osc A
    panels[2]->setBounds (cut (270));   // Osc B
    panels[3]->setBounds (cut (160));   // Filter
    panels[4]->setBounds (sound);       // Envelopes

    // modulation page
    panels[5]->setBounds (0, 0, 200, 148);
    panels[6]->setBounds (0, 156, 200, H - 156);
    panels[7]->setBounds (208, 0, W - 208, H);

    // effects page
    const int fw = (W - 16) / 3;
    panels[8]->setBounds (0, 0, fw, 150);
    panels[9]->setBounds (fw + 8, 0, fw, 150);
    panels[10]->setBounds ((fw + 8) * 2, 0, fw, 150);
}
