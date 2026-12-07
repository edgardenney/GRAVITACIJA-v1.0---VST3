#include "Editor.h"

using namespace juce;

OscillatorRackScreen::SlotRow::SlotRow (OscillatorRackScreen& screen, int slotIndex)
    : owner (screen), index (slotIndex)
{
    number.setJustificationType (Justification::centred);
    addAndMakeVisible (number);

    enabled.onClick = [this]
    {
        const auto desired = owner.proc.getDesiredOscillatorRackState();
        if (index < desired.count)
        {
            if (owner.proc.setOscillatorSlotEnabled (index, ! desired.slots[(size_t) index].enabled))
                owner.updateFromAudio();
        }
    };
    addAndMakeVisible (enabled);

    kind.addItem ("Wavetable", 1);
    kind.addItem ("Sampler", 2);
    kind.addItem ("Granular", 3);
    kind.addItem ("Gravity", 4);
    kind.addItem ("Bass", 5);
    kind.onChange = [this]
    {
        const auto selected = kind.getSelectedId();
        if (selected > 0)
            if (owner.proc.setOscillatorSlotKind (index, (OscillatorKind) (selected - 1)))
                owner.updateFromAudio();
    };
    addAndMakeVisible (kind);

    up.onClick = [this]
    {
        if (owner.proc.moveOscillatorSlot (index, index - 1)) owner.updateFromAudio();
    };
    down.onClick = [this]
    {
        if (owner.proc.moveOscillatorSlot (index, index + 1)) owner.updateFromAudio();
    };
    duplicate.onClick = [this]
    {
        if (owner.proc.duplicateOscillatorSlot (index)) owner.updateFromAudio();
    };
    remove.onClick = [this]
    {
        if (owner.proc.removeOscillatorSlot (index)) owner.updateFromAudio();
    };
    for (auto* button : { &up, &down, &duplicate, &remove })
        addAndMakeVisible (*button);
}

void OscillatorRackScreen::SlotRow::refresh (const OscillatorSlot* slot, bool canMoveUp, bool canMoveDown)
{
    setVisible (slot != nullptr);
    if (slot == nullptr)
        return;

    number.setText (String (index + 1), dontSendNotification);
    enabled.setButtonText (slot->enabled ? "ON" : "OFF");
    enabled.setToggleState (slot->enabled, dontSendNotification);
    kind.setSelectedId ((int) slot->kind + 1, dontSendNotification);
    up.setEnabled (canMoveUp);
    down.setEnabled (canMoveDown);
    duplicate.setEnabled (true);
    remove.setEnabled (true);
}

void OscillatorRackScreen::SlotRow::paint (Graphics& g)
{
    g.setColour (pal::panel.brighter (0.05f));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.f);
    g.setColour (pal::edge);
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 8.f, 1.f);
}

void OscillatorRackScreen::SlotRow::resized()
{
    auto area = getLocalBounds().reduced (10, 5);
    number.setBounds (area.removeFromLeft (30));
    area.removeFromLeft (6);
    enabled.setBounds (area.removeFromLeft (52));
    area.removeFromLeft (8);
    kind.setBounds (area.removeFromLeft (220));
    area.removeFromLeft (8);
    remove.setBounds (area.removeFromRight (68));
    area.removeFromRight (4);
    duplicate.setBounds (area.removeFromRight (52));
    area.removeFromRight (4);
    down.setBounds (area.removeFromRight (44));
    area.removeFromRight (4);
    up.setBounds (area.removeFromRight (44));
}

OscillatorRackScreen::OscillatorRackScreen (GravProc& processor) : proc (processor)
{
    for (size_t i = 0; i < rows.size(); ++i)
    {
        rows[i] = std::make_unique<SlotRow> (*this, (int) i);
        listContent.addAndMakeVisible (*rows[i]);
    }

    viewport.setViewedComponent (&listContent, false);
    viewport.setScrollBarsShown (true, false);
    addAndMakeVisible (viewport);
    addButton.onClick = [this]
    {
        if (proc.addOscillatorSlot())
            updateFromAudio();
        else
            status.setText ("Rack is full or waiting for the audio thread.", dontSendNotification);
    };
    addAndMakeVisible (addButton);
    addAndMakeVisible (status);
    addAndMakeVisible (doneButton);
    doneButton.onClick = [this] { setVisible (false); };
    startTimerHz (20);
    updateFromAudio();
}

void OscillatorRackScreen::paint (Graphics& g)
{
    g.fillAll (Colours::black.withAlpha (0.82f));
    auto card = getLocalBounds().toFloat().withSizeKeepingCentre (900.f, 560.f);
    g.setColour (pal::panel);
    g.fillRoundedRectangle (card, 18.f);
    g.setColour (pal::edge);
    g.drawRoundedRectangle (card, 18.f, 1.5f);
    g.setColour (pal::cyan);
    g.setFont (Font (FontOptions (24.f, Font::bold)));
    g.drawText ("OSCILLATOR RACK", card.toNearestInt().reduced (28).withHeight (42),
                Justification::centredLeft);
    g.setColour (pal::dim);
    g.setFont (Font (FontOptions (12.f)));
    g.drawText ("Parallel wavetable/gravity sources. Scroll to manage all 32 slots; ordering is organizational.",
                card.toNearestInt().reduced (28).withTrimmedTop (48).withHeight (24),
                Justification::centredLeft);
}

void OscillatorRackScreen::resized()
{
    auto card = getLocalBounds().withSizeKeepingCentre (900, 560).reduced (28);
    card.removeFromTop (78);
    auto footer = card.removeFromBottom (40);
    viewport.setBounds (card);
    addButton.setBounds (footer.removeFromLeft (190));
    doneButton.setBounds (footer.removeFromRight (100));
    status.setBounds (footer.reduced (12, 0));
    layoutRows (proc.getDesiredOscillatorRackState().count);
}

void OscillatorRackScreen::timerCallback()
{
    updateFromAudio();
}

void OscillatorRackScreen::updateFromAudio()
{
    const auto applied = proc.getOscillatorRackState();
    const auto state = proc.getDesiredOscillatorRackState();
    for (size_t i = 0; i < rows.size(); ++i)
        rows[i]->refresh (i < state.count ? &state.slots[i] : nullptr, i > 0, i + 1 < state.count);

    layoutRows (state.count);
    addButton.setEnabled (state.count < OscillatorRackState::maxSlots);
    const auto stateText = proc.hasPendingOscillatorRackChanges()
                         ? "PENDING: audio still uses " + String ((int) applied.count) + " slots"
                         : "APPLIED: " + String ((int) applied.count) + " / "
                           + String ((int) OscillatorRackState::maxSlots) + " slots";
    status.setText (stateText,
                    dontSendNotification);
}

void OscillatorRackScreen::layoutRows (int count)
{
    const auto contentWidth = viewport.getWidth();
    const int rowHeight = 48, rowGap = 8;
    listContent.setSize (contentWidth, juce::jmax (1, count) * (rowHeight + rowGap));
    for (size_t i = 0; i < rows.size(); ++i)
        rows[i]->setBounds (0, (int) i * (rowHeight + rowGap), contentWidth, rowHeight);
}

OscillatorModuleStrip::ModuleCard::ModuleCard (GravProc& p, int slot)
    : processor (p), index (slot)
{
    kind.addItem ("WAVETABLE", (int) OscillatorKind::wavetable + 1);
    kind.addItem ("SAMPLER", (int) OscillatorKind::sampler + 1);
    kind.addItem ("GRANULAR", (int) OscillatorKind::granular + 1);
    kind.addItem ("GRAVITY", (int) OscillatorKind::gravity + 1);
    kind.addItem ("BASS / SUB", (int) OscillatorKind::bass + 1);
    kind.onChange = [this]
    {
        const int selected = kind.getSelectedId();
        if (selected > 0 && processor.setOscillatorSlotKind (index, (OscillatorKind) (selected - 1)))
        {
            currentKind = (OscillatorKind) (selected - 1);
            updateVisibleControls();
            resized();
            repaint();
        }
    };
    addAndMakeVisible (kind);
    enabled.onClick = [this]
    {
        const auto state = processor.getDesiredOscillatorRackState();
        if (index < state.count)
            processor.setOscillatorSlotEnabled (index, ! state.slots[(size_t) index].enabled);
    };
    addAndMakeVisible (enabled);

    filterAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (
        processor.apvts, oscillatorParamID (index, OP_FILTER), filterSend);
    loopAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (
        processor.apvts, oscillatorParamID (index, OP_LOOP), loop);
    filterSend.setButtonText ("FILTER SEND");
    loop.setButtonText ("LOOP");
    addAndMakeVisible (filterSend);
    addAndMakeVisible (loop);
    sampleButton.onClick = [this] { showSampleChooser(); };
    addAndMakeVisible (sampleButton);

    for (int param = 0; param < OSC_PARAM_COUNT; ++param)
        if (param != OP_LOOP && param != OP_FILTER)
        {
            const auto& spec = kOscillatorParamSpecs[param];
            knobs[(size_t) param] = std::make_unique<Knob> (
                processor.apvts, oscillatorParamID (index, param), spec.name, spec.df);
            addAndMakeVisible (*knobs[(size_t) param]);
        }
    updateVisibleControls();
}

void OscillatorModuleStrip::ModuleCard::refresh (const OscillatorSlot* slot)
{
    setVisible (slot != nullptr);
    if (slot == nullptr)
        return;
    enabled.setToggleState (slot->enabled, dontSendNotification);
    enabled.setButtonText (slot->enabled ? "ON" : "OFF");
    if (currentKind != slot->kind)
    {
        currentKind = slot->kind;
        updateVisibleControls();
    }
    kind.setSelectedId ((int) slot->kind + 1, dontSendNotification);
    const auto sampleName = processor.getOscillatorSampleName (index);
    sampleButton.setButtonText (sampleName == "LOAD SAMPLE" ? sampleName : sampleName.substring (0, 18));
    sampleButton.setTooltip (sampleName);
}

void OscillatorModuleStrip::ModuleCard::updateVisibleControls()
{
    visibleParamCount = 0;
    const auto add = [this] (int param) { visibleParams[(size_t) visibleParamCount++] = param; };
    for (const int param : { OP_LEVEL, OP_OCT, OP_SEMI, OP_FINE, OP_PAN, OP_PHASE })
        add (param);
    if (currentKind == OscillatorKind::wavetable)
        for (const int param : { OP_DETUNE, OP_WAVE, OP_WARP, OP_UNISON, OP_SPREAD })
            add (param);
    else if (currentKind == OscillatorKind::sampler)
        for (const int param : { OP_SAMPLE_START, OP_SAMPLE_END })
            add (param);
    else if (currentKind == OscillatorKind::granular)
        for (const int param : { OP_SAMPLE_START, OP_SAMPLE_END, OP_GRAIN_SIZE,
                                 OP_GRAIN_DENSITY, OP_GRAIN_POSITION })
            add (param);
    else if (currentKind == OscillatorKind::gravity)
        for (const int param : { OP_WAVE, OP_WARP, OP_DETUNE, OP_SPREAD })
            add (param);
    else if (currentKind == OscillatorKind::bass)
        add (OP_BASS_SHAPE);
    for (int param = 0; param < OSC_PARAM_COUNT; ++param)
        if (knobs[(size_t) param] != nullptr)
        {
            knobs[(size_t) param]->setVisible (false);
            knobs[(size_t) param]->l.setText (kOscillatorParamSpecs[param].name, dontSendNotification);
        }
    for (int i = 0; i < visibleParamCount; ++i)
        knobs[(size_t) visibleParams[(size_t) i]]->setVisible (true);
    if (currentKind == OscillatorKind::wavetable)
    {
        knobs[OP_WAVE]->l.setText ("Position", dontSendNotification);
        knobs[OP_UNISON]->l.setText ("Voices", dontSendNotification);
    }
    else if (currentKind == OscillatorKind::gravity)
    {
        knobs[OP_WAVE]->l.setText ("Pull", dontSendNotification);
        knobs[OP_WARP]->l.setText ("Chaos", dontSendNotification);
        knobs[OP_DETUNE]->l.setText ("Bright", dontSendNotification);
        knobs[OP_SPREAD]->l.setText ("Swirl", dontSendNotification);
    }
    else if (currentKind == OscillatorKind::sampler || currentKind == OscillatorKind::granular)
    {
        knobs[OP_SAMPLE_START]->l.setText ("Start", dontSendNotification);
        knobs[OP_SAMPLE_END]->l.setText ("End", dontSendNotification);
        knobs[OP_GRAIN_SIZE]->l.setText ("Grain", dontSendNotification);
        knobs[OP_GRAIN_DENSITY]->l.setText ("Density", dontSendNotification);
        knobs[OP_GRAIN_POSITION]->l.setText ("Position", dontSendNotification);
    }
    else if (currentKind == OscillatorKind::bass)
        knobs[OP_BASS_SHAPE]->l.setText ("Waveform", dontSendNotification);
    sampleButton.setVisible (currentKind == OscillatorKind::sampler
                          || currentKind == OscillatorKind::granular);
    loop.setVisible (currentKind == OscillatorKind::sampler);
}

void OscillatorModuleStrip::ModuleCard::showSampleChooser()
{
    chooser = std::make_unique<FileChooser> ("Load sample", File{}, "*.wav;*.aif;*.aiff;*.flac;*.ogg");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                          [this] (const FileChooser& fileChooser)
    {
        const auto file = fileChooser.getResult();
        if (file.existsAsFile())
        {
            String error;
            if (! processor.loadOscillatorSample (index, file, error))
                AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon,
                    "Sample could not be loaded", error);
            else
            {
                const auto state = processor.getDesiredOscillatorRackState();
                if (index < state.count)
                    refresh (&state.slots[(size_t) index]);
            }
        }
    });
}

void OscillatorModuleStrip::ModuleCard::paint (Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setGradientFill (ColourGradient (pal::panel.brighter (0.05f), bounds.getTopLeft(),
                                       pal::panel.darker (0.12f), bounds.getBottomLeft(), false));
    g.fillRoundedRectangle (bounds, 11.f);
    g.setColour (pal::edge);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 11.f, 1.f);
    g.setColour (pal::cyan.withAlpha (0.8f));
    g.fillRoundedRectangle (9.f, 9.f, 3.f, 14.f, 1.5f);
    g.setColour (pal::text);
    g.setFont (Font (FontOptions (11.f, Font::bold)));
    g.drawText ("OSC " + String (index + 1), 18, 7, 68, 18, Justification::centredLeft);

    auto graph = Rectangle<float> (10.f, 65.f, (float) getWidth() - 20.f, 55.f);
    g.setColour (Colour (0xff0a1116));
    g.fillRoundedRectangle (graph, 6.f);
    g.setColour (pal::edge.withAlpha (0.65f));
    g.drawRoundedRectangle (graph, 6.f, 1.f);
    Path wavePath;
    const auto* sample = processor.getOscillatorSample (index);
    if (currentKind == OscillatorKind::gravity)
    {
        const auto centre = graph.getCentre();
        const float scaleX = graph.getWidth() * 0.22f, scaleY = graph.getHeight() * 0.38f;
        for (int particle = 0; particle < 16; ++particle)
        {
            const float px = centre.x + processor.viz.x[particle].load() * scaleX;
            const float py = centre.y + processor.viz.y[particle].load() * scaleY;
            const float alpha = juce::jlimit (0.25f, 1.f, processor.viz.a[particle].load());
            const float radius = 1.5f + alpha * 2.5f;
            g.setColour ((particle % 2 == 0 ? pal::cyan : pal::mag).withAlpha (alpha));
            g.fillEllipse (px - radius, py - radius, radius * 2.f, radius * 2.f);
        }
        return;
    }
    int bassShape = 0;
    if (currentKind == OscillatorKind::bass)
        if (const auto* shape = processor.apvts.getRawParameterValue (oscillatorParamID (index, OP_BASS_SHAPE)))
            bassShape = (int) shape->load();
    const int points = juce::jmax (2, (int) graph.getWidth());
    for (int x = 0; x < points; ++x)
    {
        const float phase = (float) x / (float) (points - 1);
        float value = 0.f;
        if (currentKind == OscillatorKind::sampler || currentKind == OscillatorKind::granular)
        {
            if (sample != nullptr && sample->audio.getNumSamples() > 0)
            {
                const int sampleIndex = juce::jlimit (0, sample->audio.getNumSamples() - 1,
                    (int) (phase * (float) sample->audio.getNumSamples()));
                value = (sample->audio.getReadPointer (0)[sampleIndex]
                       + sample->audio.getReadPointer (1)[sampleIndex]) * 0.5f;
            }
            else
                value = 0.f;
        }
        else if (currentKind == OscillatorKind::wavetable)
        {
            const auto* wave = processor.apvts.getRawParameterValue (oscillatorParamID (index, OP_WAVE));
            const auto* warp = processor.apvts.getRawParameterValue (oscillatorParamID (index, OP_WARP));
            const float p = warp != nullptr && warp->load() > 0.001f
                ? std::pow (phase, 1.f + 3.f * warp->load()) : phase;
            value = wavetable().read (3, wave != nullptr ? wave->load() : 0.25f, p);
        }
        else if (currentKind == OscillatorKind::bass && bassShape == 1)
            value = 1.f - 4.f * std::abs (phase - 0.5f);
        else if (currentKind == OscillatorKind::bass && bassShape == 2)
            value = 2.f * phase - 1.f;
        else if (currentKind == OscillatorKind::bass && bassShape == 3)
            value = phase < 0.5f ? 1.f : -1.f;
        else
            value = std::sin (phase * 6.2831853f);
        const float px = graph.getX() + 5.f + phase * (graph.getWidth() - 10.f);
        const float py = graph.getCentreY() - juce::jlimit (-1.f, 1.f, value) * graph.getHeight() * 0.39f;
        if (x == 0) wavePath.startNewSubPath (px, py); else wavePath.lineTo (px, py);
    }
    g.setGradientFill (ColourGradient (pal::cyan, graph.getX(), 0.f, pal::mag, graph.getRight(), 0.f, false));
    g.strokePath (wavePath, PathStrokeType (1.7f));
    if ((currentKind == OscillatorKind::sampler || currentKind == OscillatorKind::granular)
        && sample == nullptr)
    {
        g.setColour (pal::dim.withAlpha (0.8f));
        g.setFont (Font (FontOptions (9.f, Font::bold)));
        g.drawText ("NO SAMPLE LOADED", graph.toNearestInt(), Justification::centred);
    }
}

void OscillatorModuleStrip::ModuleCard::resized()
{
    enabled.setBounds (getWidth() - 52, 8, 44, 22);
    kind.setBounds (82, 8, getWidth() - 138, 22);
    sampleButton.setBounds (10, 32, getWidth() - 20, 22);
    filterSend.setBounds (10, 124, 92, 22);
    loop.setBounds (108, 124, 62, 22);

    auto area = getLocalBounds().reduced (8);
    area.removeFromTop (150);
    const int columns = 3;
    const int cellWidth = area.getWidth() / columns;
    const int rows = juce::jmax (1, (visibleParamCount + columns - 1) / columns);
    const int cellHeight = juce::jmax (42, area.getHeight() / rows);
    for (int i = 0; i < visibleParamCount; ++i)
    {
        const int row = i / columns, column = i % columns;
        knobs[(size_t) visibleParams[(size_t) i]]->setBounds (
            area.getX() + column * cellWidth, area.getY() + row * cellHeight,
            cellWidth, cellHeight);
    }
}

OscillatorModuleStrip::OscillatorModuleStrip (GravProc& p) : processor (p)
{
    viewport.setViewedComponent (&content, false);
    viewport.setScrollBarsShown (false, true);
    addAndMakeVisible (viewport);
    startTimerHz (12);
    refreshRack();
}

void OscillatorModuleStrip::paint (Graphics& g)
{
    g.setColour (pal::dim);
    g.setFont (Font (FontOptions (10.f, Font::bold)));
    g.drawText ("OSCILLATOR MODULES  /  INDEPENDENT SOURCES", 4, 0, getWidth() - 8, 16,
                Justification::centredLeft);
}

void OscillatorModuleStrip::resized()
{
    viewport.setBounds (getLocalBounds().withTrimmedTop (18));
    constexpr int cardWidth = 230, gap = 8;
    content.setSize (juce::jmax (viewport.getWidth(), displayedCount * (cardWidth + gap)),
                     viewport.getHeight());
    for (size_t i = 0; i < cards.size(); ++i)
        if (cards[i] != nullptr)
            cards[i]->setBounds ((int) i * (cardWidth + gap), 0, cardWidth, viewport.getHeight());
}

void OscillatorModuleStrip::timerCallback()
{
    refreshRack();
}

void OscillatorModuleStrip::refreshRack()
{
    const auto state = processor.getDesiredOscillatorRackState();
    displayedCount = state.count;
    for (size_t i = 0; i < cards.size(); ++i)
    {
        if (i < state.count)
        {
            if (cards[i] == nullptr)
            {
                cards[i] = std::make_unique<ModuleCard> (processor, (int) i);
                content.addAndMakeVisible (*cards[i]);
            }
            cards[i]->refresh (&state.slots[i]);
        }
        else if (cards[i] != nullptr)
            cards[i]->setVisible (false);
    }
    resized();
}

void FilterResponseView::paint (Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced (4.f, 2.f);
    g.setColour (Colour (0xff0b1116));
    g.fillRoundedRectangle (bounds, 7.f);
    const float cutoff = juce::jlimit (20.f, 20000.f, parameters.getRawParameterValue ("f_cut")->load());
    const float resonance = juce::jlimit (0.f, 1.f, parameters.getRawParameterValue ("f_res")->load());
    const int type = (int) parameters.getRawParameterValue ("f_type")->load();
    const float q = 0.5f + resonance * 8.f;
    const float minHz = 20.f, maxHz = 20000.f;
    const auto xFor = [bounds, minHz, maxHz] (float hz)
    {
        const float ratio = std::log (juce::jlimit (minHz, maxHz, hz) / minHz) / std::log (maxHz / minHz);
        return bounds.getX() + ratio * bounds.getWidth();
    };
    for (int line = 1; line < 4; ++line)
    {
        const float y = bounds.getY() + bounds.getHeight() * (float) line / 4.f;
        g.setColour (pal::edge.withAlpha (0.45f));
        g.drawHorizontalLine ((int) y, bounds.getX(), bounds.getRight());
    }
    Path response;
    constexpr int samples = 180;
    for (int i = 0; i < samples; ++i)
    {
        const float x = (float) i / (float) (samples - 1);
        const float hz = minHz * std::pow (maxHz / minHz, x);
        const float ratio = hz / cutoff;
        const float denominator = std::sqrt ((1.f - ratio * ratio) * (1.f - ratio * ratio)
                                             + (ratio / q) * (ratio / q));
        float magnitude = 0.f;
        if (type == 0) magnitude = 1.f / denominator;
        else if (type == 1) magnitude = (ratio / q) / denominator;
        else if (type == 2) magnitude = ratio * ratio / denominator;
        else magnitude = std::abs (1.f - ratio * ratio) / denominator;
        const float db = juce::jlimit (-24.f, 12.f, 20.f * std::log10 (juce::jmax (magnitude, 0.001f)));
        const float y = bounds.getBottom() - (db + 24.f) / 36.f * bounds.getHeight();
        const float px = bounds.getX() + x * bounds.getWidth();
        if (i == 0) response.startNewSubPath (px, y); else response.lineTo (px, y);
    }
    g.setColour (pal::mag.withAlpha (0.7f));
    g.drawVerticalLine ((int) xFor (cutoff), bounds.getY(), bounds.getBottom());
    g.setGradientFill (ColourGradient (pal::cyan, bounds.getX(), 0.f, pal::mag, bounds.getRight(), 0.f, false));
    g.strokePath (response, PathStrokeType (2.f));
    g.setColour (pal::dim);
    g.setFont (Font (FontOptions (9.f)));
    g.drawText ("20 Hz", bounds.toNearestInt().removeFromBottom (12), Justification::centredLeft);
    g.drawText ("20 kHz", (int) bounds.getRight() - 48, (int) bounds.getBottom() - 12, 44, 11,
                Justification::centredRight);
}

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
    : AudioProcessorEditor (&p), proc (p), matrix (p.apvts), filterResponse (p.apvts),
      oscillatorModules (p), envelopes (p.apvts), rackScreen (p)
{
    setLookAndFeel (&laf);

    // ---- SOUND page
    {
        pages[0].addAndMakeVisible (oscillatorModules);
        auto* f = newPanel ("Multi-Mode Filter", 2, 78);
        f->setExtra (&filterResponse, 106);
        auto* ft = new Choice (proc.apvts, F_TYPE); owned.add (ft); f->add (ft);
        addKnob (*f, F_CUT, "Cutoff"); addKnob (*f, F_RES, "Reso");
        addKnob (*f, F_DRIVE, "Drive"); addKnob (*f, F_KEY, "Key Trk");

        auto* e = newPanel ("Envelopes  -  Amp / Mod", 4, 84);
        e->setExtra (&envelopes, 88);
        addKnob (*e, AE_A, "Amp A"); addKnob (*e, AE_D, "Amp D"); addKnob (*e, AE_S, "Amp S"); addKnob (*e, AE_R, "Amp R");
        addKnob (*e, ME_A, "Mod A"); addKnob (*e, ME_D, "Mod D"); addKnob (*e, ME_S, "Mod S"); addKnob (*e, ME_R, "Mod R");

        for (auto* pn : { f, e }) pages[0].addAndMakeVisible (*pn);
    }

    // ---- performance macros
    {
        macroPanel = newPanel ("Macros  /  Master", 3, 92);
        addKnob (*macroPanel, MAC1, "Macro 1"); addKnob (*macroPanel, MAC2, "Macro 2");
        addKnob (*macroPanel, MAC3, "Macro 3"); addKnob (*macroPanel, MAC4, "Macro 4");
        addKnob (*macroPanel, M_VOL, "Master");
        pages[0].addAndMakeVisible (*macroPanel);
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

    rackBtn.setButtonText ("RACK");
    rackBtn.onClick = [this] { rackScreen.setVisible (true); rackScreen.toFront (true); };
    addAndMakeVisible (rackBtn);
    addChildComponent (rackScreen);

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
    setResizeLimits (1100, 760, 1800, 1200);
    setSize (1280, 860);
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

void EnvelopePreview::drawEnvelope (Graphics& g, Rectangle<float> area, const char* label,
                                    const char* attackId, const char* decayId, const char* sustainId,
                                    const char* releaseId, const Colour& colour)
{
    const auto read = [this] (const char* id, float fallback)
    {
        if (auto* value = parameters.getRawParameterValue (id))
            return value->load();
        return fallback;
    };

    const float attack = juce::jmax (0.001f, read (attackId, 0.1f));
    const float decay = juce::jmax (0.001f, read (decayId, 0.2f));
    const float sustain = juce::jlimit (0.f, 1.f, read (sustainId, 0.5f));
    const float release = juce::jmax (0.001f, read (releaseId, 0.3f));
    const auto bounds = area.reduced (1.f);

    g.setColour (Colour (0xff0a0c1e));
    g.fillRoundedRectangle (bounds, 7.f);
    g.setColour (colour.withAlpha (0.8f));
    g.setFont (Font (FontOptions (9.f, Font::bold)));
    g.drawText (label, bounds.toNearestInt().reduced (8, 3).removeFromTop (12),
                Justification::centredLeft);

    const float left = bounds.getX() + 28.f;
    const float right = bounds.getRight() - 8.f;
    const float top = bounds.getY() + 17.f;
    const float bottom = bounds.getBottom() - 5.f;
    const float width = juce::jmax (1.f, right - left);
    const float height = juce::jmax (1.f, bottom - top);
    const auto baseline = bottom;
    const auto peak = top + 2.f;
    const auto sustainY = bottom - height * sustain;

    for (int i = 1; i < 3; ++i)
    {
        const float y = top + height * (float) i / 3.f;
        g.setColour (pal::edge.withAlpha (0.45f));
        g.drawHorizontalLine ((int) y, left, right);
    }

    const float attackWeight = std::log1p (attack * 8.f);
    const float decayWeight = std::log1p (decay * 8.f);
    const float releaseWeight = std::log1p (release * 8.f);
    const float sustainWeight = 0.8f;
    const float totalWeight = attackWeight + decayWeight + sustainWeight + releaseWeight;
    const float attackX = left + width * attackWeight / totalWeight;
    const float decayX = attackX + width * decayWeight / totalWeight;
    const float releaseX = decayX + width * sustainWeight / totalWeight;

    Path curve;
    curve.startNewSubPath (left, baseline);
    curve.lineTo (attackX, peak);
    curve.lineTo (decayX, sustainY);
    curve.lineTo (releaseX, sustainY);
    curve.lineTo (right, baseline);
    g.setColour (colour.withAlpha (0.16f));
    Path fill = curve;
    fill.lineTo (right, baseline);
    fill.lineTo (left, baseline);
    fill.closeSubPath();
    g.fillPath (fill);
    g.setColour (colour);
    g.strokePath (curve, PathStrokeType (1.8f, PathStrokeType::curved, PathStrokeType::rounded));
    for (const auto point : { Point<float> (attackX, peak), Point<float> (decayX, sustainY) })
    {
        g.setColour (Colour (0xff0a0c1e));
        g.fillEllipse (point.x - 3.f, point.y - 3.f, 6.f, 6.f);
        g.setColour (colour);
        g.drawEllipse (point.x - 3.f, point.y - 3.f, 6.f, 6.f, 1.f);
    }
}

void EnvelopePreview::paint (Graphics& g)
{
    auto area = getLocalBounds().toFloat().reduced (2.f, 1.f);
    const float gap = 5.f;
    const float rowHeight = (area.getHeight() - gap) * 0.5f;
    drawEnvelope (g, area.removeFromTop (rowHeight), "AMP",
                  "ae_a", "ae_d", "ae_s", "ae_r", pal::cyan);
    area.removeFromTop (gap);
    drawEnvelope (g, area, "MOD",
                  "me_a", "me_d", "me_s", "me_r", pal::mag);
}

void GravEditor::paint (Graphics& g)
{
    g.setGradientFill (ColourGradient (Colour (0xff151d22), 0.f, 0.f,
                                       pal::bg, (float) getWidth(), (float) getHeight(), false));
    g.fillAll();

    g.setColour (pal::cyan.withAlpha (0.025f));
    for (int x = 20; x < getWidth(); x += 48)
        g.drawVerticalLine (x, 62.f, (float) getHeight());
    for (int y = 80; y < getHeight(); y += 48)
    {
        g.drawHorizontalLine (y, 0.f, (float) getWidth());
    }

    // logo
    g.setColour (pal::cyan.withAlpha (0.9f));
    g.drawEllipse (18.f, 15.f, 30.f, 30.f, 1.4f);
    g.setColour (pal::mag.withAlpha (0.9f));
    g.drawEllipse (23.f, 20.f, 20.f, 20.f, 1.4f);
    g.setColour (Colours::white);
    g.fillEllipse (30.f, 27.f, 6.f, 6.f);
    g.setGradientFill (ColourGradient (pal::cyan, 20.f, 10.f, pal::mag, 260.f, 44.f, false));
    g.setFont (Font (FontOptions (28.f, Font::bold)));
    g.drawText ("CORE//SYNTH", 60, 8, 260, 38, Justification::centredLeft);
    g.setColour (pal::dim);
    g.setFont (Font (FontOptions (10.f)));
    g.drawText ("GRAVITY-DRIVEN HYBRID SYNTHESIZER", 62, 46, 300, 12, Justification::centredLeft);
    g.setColour (pal::edge.withAlpha (0.9f));
    g.drawHorizontalLine (59, 16.f, (float) getWidth() - 16.f);
}

void GravEditor::resized()
{
    if (panels.size() < 9 || macroPanel == nullptr) return;
    auto r = getLocalBounds().reduced (16, 0);

    // header
    auto head = r.removeFromTop (60);
    head.removeFromLeft (310);
    auto tabArea = head.removeFromLeft (330).reduced (0, 14);
    for (int i = 0; i < 3; ++i) tabs[i].setBounds (tabArea.removeFromLeft (108).reduced (2, 0));
    auto presetArea = head.reduced (0, 14);
    aboutBtn.setBounds (presetArea.removeFromRight (58));
    presetArea.removeFromRight (6);
    rackBtn.setBounds (presetArea.removeFromRight (58));
    presetArea.removeFromRight (6);
    nextBtn.setBounds (presetArea.removeFromRight (32));
    presetArea.removeFromRight (4);
    prevBtn.setBounds (presetArea.removeFromRight (32));
    presetArea.removeFromRight (4);
    presetBtn.setBounds (presetArea);

    // Main pages fill the remaining editor area.
    r.removeFromTop (8);
    r.removeFromBottom (12);
    for (int i = 0; i < 3; ++i) pages[i].setBounds (r);

    const int W = r.getWidth(), H = r.getHeight();
    aboutScreen.setBounds (getLocalBounds());
    rackScreen.setBounds (getLocalBounds());
    const int gap = 12;
    const int topHeight = (H - gap) * 55 / 100;
    oscillatorModules.setBounds (0, 0, W, topHeight);
    const int bottomY = topHeight + gap;
    const int bottomHeight = H - bottomY;
    const int filterWidth = (W - 2 * gap) * 32 / 100;
    const int envelopeWidth = (W - 2 * gap) * 38 / 100;
    panels[0]->setBounds (0, bottomY, filterWidth, bottomHeight);
    panels[1]->setBounds (filterWidth + gap, bottomY, envelopeWidth, bottomHeight);
    panels[2]->setBounds (filterWidth + envelopeWidth + 2 * gap, bottomY,
                          W - filterWidth - envelopeWidth - 2 * gap, bottomHeight);

    // modulation page
    const int lfoWidth = 230, lfoGap = 12;
    const int lfoHeight = (H - lfoGap) / 2;
    panels[3]->setBounds (0, 0, lfoWidth, lfoHeight);
    panels[4]->setBounds (0, lfoHeight + lfoGap, lfoWidth, H - lfoHeight - lfoGap);
    panels[5]->setBounds (lfoWidth + lfoGap, 0, W - lfoWidth - lfoGap, H);

    // effects page
    const int fw = (W - 2 * gap) / 3;
    panels[6]->setBounds (0, 0, fw, H);
    panels[7]->setBounds (fw + gap, 0, fw, H);
    panels[8]->setBounds ((fw + gap) * 2, 0, W - (fw + gap) * 2, H);
}
