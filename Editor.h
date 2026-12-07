#pragma once
#include "Processor.h"
#include <array>
#include <memory>

namespace pal
{
    inline const juce::Colour bg (0xff0b1014), panel (0xff171e24), edge (0xff303b43), cyan (0xff54d9d0),
                              mag (0xffffae59), amber (0xffffce72), text (0xffe5edf0), dim (0xff92a0a9);
}

struct AboutScreen : public juce::Component
{
    juce::TextButton closeButton { "CLOSE" };

    AboutScreen() { addAndMakeVisible (closeButton); }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colours::black.withAlpha (0.78f));

        auto card = getLocalBounds().toFloat().withSizeKeepingCentre (640.f, 360.f);
        g.setColour (pal::panel);
        g.fillRoundedRectangle (card, 18.f);
        g.setColour (pal::edge);
        g.drawRoundedRectangle (card, 18.f, 1.5f);

        const auto centre = card.getCentre();
        g.setColour (pal::cyan.withAlpha (0.7f));
        g.drawEllipse (centre.x - 42.f, card.getY() + 38.f, 84.f, 84.f, 1.5f);
        g.setColour (pal::mag.withAlpha (0.8f));
        g.drawEllipse (centre.x - 30.f, card.getY() + 50.f, 60.f, 60.f, 1.5f);
        g.setColour (juce::Colours::white);
        g.fillEllipse (centre.x - 4.f, card.getY() + 76.f, 8.f, 8.f);

        g.setGradientFill (juce::ColourGradient (pal::cyan, centre.x - 210.f, 0.f,
                                                 pal::mag, centre.x + 210.f, 0.f, false));
        g.setFont (juce::Font (juce::FontOptions (32.f, juce::Font::bold)));
        g.drawText ("CORE//SYNTH", card.toNearestInt().withTrimmedTop (132).withHeight (48),
                    juce::Justification::centred);
        g.setColour (pal::text);
        g.setFont (juce::Font (juce::FontOptions (14.f)));
        g.drawText ("A gravity-driven hybrid synthesizer", card.toNearestInt().withTrimmedTop (190).withHeight (24),
                    juce::Justification::centred);
        g.setColour (pal::dim);
        g.setFont (juce::Font (juce::FontOptions (12.f)));
        g.drawText ("Created by Edgars Dzenis", card.toNearestInt().withTrimmedTop (224).withHeight (22),
                    juce::Justification::centred);
        g.drawText ("VST3  |  Version 1.0.0", card.toNearestInt().withTrimmedTop (250).withHeight (22),
                    juce::Justification::centred);
    }

    void resized() override
    {
        closeButton.setBounds (getWidth() / 2 - 50, getHeight() / 2 + 125, 100, 30);
    }
};

class OscillatorRackScreen : public juce::Component, private juce::Timer
{
    struct SlotRow : public juce::Component
    {
        OscillatorRackScreen& owner;
        int index;
        juce::Label number;
        juce::ToggleButton enabled { "ON" };
        juce::ComboBox kind;
        juce::TextButton up { "UP" }, down { "DOWN" }, duplicate { "DUP" }, remove { "REMOVE" };

        SlotRow (OscillatorRackScreen&, int);
        void refresh (const OscillatorSlot*, bool canMoveUp, bool canMoveDown);
        void paint (juce::Graphics&) override;
        void resized() override;
    };

public:
    explicit OscillatorRackScreen (GravProc&);
    juce::TextButton doneButton { "DONE" };
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    GravProc& proc;
    juce::Component listContent;
    juce::Viewport viewport;
    std::array<std::unique_ptr<SlotRow>, OscillatorRackState::maxSlots> rows;
    juce::TextButton addButton { "+ ADD OSCILLATOR" };
    juce::Label status;

    void timerCallback() override;
    void updateFromAudio();
    void layoutRows (int count);
};

// ------------------------------------------------------------------ look & feel
struct GravLAF : public juce::LookAndFeel_V4
{
    GravLAF()
    {
        using namespace juce;
        setColour (ComboBox::backgroundColourId, Colour (0xff20282e));
        setColour (ComboBox::outlineColourId, pal::edge);
        setColour (ComboBox::textColourId, pal::text);
        setColour (ComboBox::arrowColourId, pal::cyan);
        setColour (PopupMenu::backgroundColourId, Colour (0xff141a1f));
        setColour (PopupMenu::textColourId, pal::text);
        setColour (PopupMenu::highlightedBackgroundColourId, pal::cyan.withAlpha (0.25f));
        setColour (PopupMenu::highlightedTextColourId, Colours::white);
        setColour (Label::textColourId, pal::text);
        setColour (Slider::textBoxTextColourId, pal::text);
        setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
        setColour (TextButton::buttonColourId, Colour (0xff20282e));
        setColour (TextButton::buttonOnColourId, pal::cyan.withAlpha (0.24f));
        setColour (TextButton::textColourOffId, pal::text);
        setColour (TextButton::textColourOnId, Colours::white);
        setColour (ComboBox::buttonColourId, Colour (0xff20282e));
        setColour (ToggleButton::textColourId, pal::text);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&,
                               bool highlighted, bool down) override
    {
        auto bounds = button.getLocalBounds().toFloat().reduced (1.f);
        auto fill = button.getToggleState() ? juce::Colour (0xff214044)
                                           : juce::Colour (0xff20282e);
        if (highlighted || down)
            fill = fill.brighter (down ? 0.12f : 0.06f);
        g.setColour (fill);
        g.fillRoundedRectangle (bounds, 6.f);
        g.setColour (button.getToggleState() ? pal::cyan.withAlpha (0.8f) : pal::edge);
        g.drawRoundedRectangle (bounds, 6.f, 1.f);
        if (button.getToggleState())
        {
            g.setColour (pal::cyan);
            g.fillRoundedRectangle (bounds.getX() + 5.f, bounds.getBottom() - 3.f,
                                    juce::jmax (8.f, bounds.getWidth() - 10.f), 2.f, 1.f);
        }
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float a0, float a1, juce::Slider&) override
    {
        auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.f);
        const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
        const auto c = b.getCentre();

        g.setColour (juce::Colour (0xff20282e));
        g.fillEllipse (c.x - r * 0.78f, c.y - r * 0.78f, r * 1.56f, r * 1.56f);

        juce::Path track;
        track.addCentredArc (c.x, c.y, r - 2.f, r - 2.f, 0.f, a0, a1, true);
        g.setColour (pal::edge);
        g.strokePath (track, juce::PathStrokeType (3.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float ang = a0 + pos * (a1 - a0);
        juce::Path val;
        val.addCentredArc (c.x, c.y, r - 2.f, r - 2.f, 0.f, a0, ang, true);
        g.setGradientFill (juce::ColourGradient (pal::cyan, c.x - r, c.y, pal::mag, c.x + r, c.y, false));
        g.strokePath (val, juce::PathStrokeType (3.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const juce::Point<float> p (c.x + std::sin (ang) * r * 0.55f, c.y - std::cos (ang) * r * 0.55f);
        g.setColour (juce::Colours::white);
        g.fillEllipse (p.x - 2.5f, p.y - 2.5f, 5.f, 5.f);
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                           juce::Slider::SliderStyle, juce::Slider&) override
    {
        auto bar = juce::Rectangle<float> ((float) x, (float) y + (float) h * 0.5f - 3.f, (float) w, 6.f);
        g.setColour (pal::edge);
        g.fillRoundedRectangle (bar, 3.f);
        const float cx = (float) x + (float) w * 0.5f;
        g.setGradientFill (juce::ColourGradient (pal::cyan, cx, 0.f, pal::mag, pos > cx ? (float) x + (float) w : (float) x, 0.f, false));
        g.fillRoundedRectangle (juce::Rectangle<float> (juce::jmin (cx, pos), bar.getY(), std::abs (pos - cx), 6.f), 3.f);
        g.setColour (juce::Colours::white);
        g.fillEllipse (pos - 5.f, (float) y + (float) h * 0.5f - 5.f, 10.f, 10.f);
    }
};

// ------------------------------------------------------------------ widgets
struct Knob : public juce::Component
{
    juce::Slider s;
    juce::Label l;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;

    Knob (juce::AudioProcessorValueTreeState& a, const juce::String& parameterID,
          const juce::String& name, double defaultValue)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setPopupDisplayEnabled (true, true, nullptr);
        s.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
        addAndMakeVisible (s);
        l.setText (name, juce::dontSendNotification);
        l.setJustificationType (juce::Justification::centred);
        l.setFont (juce::Font (juce::FontOptions (11.f)));
        l.setColour (juce::Label::textColourId, pal::dim);
        l.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (l);
        att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (a, parameterID, s);
        s.setDoubleClickReturnValue (true, defaultValue);
    }
    Knob (juce::AudioProcessorValueTreeState& a, int idx, const juce::String& name)
        : Knob (a, kSpecs[idx].id, name, kSpecs[idx].df) {}
    void resized() override
    {
        auto r = getLocalBounds();
        l.setBounds (r.removeFromBottom (18));
        const auto dialArea = r.reduced (2);
        const int diameter = juce::jmin (84, dialArea.getWidth(), dialArea.getHeight());
        s.setBounds (dialArea.withSizeKeepingCentre (diameter, diameter));
    }
};

struct Choice : public juce::Component
{
    juce::ComboBox cb;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
    Choice (juce::AudioProcessorValueTreeState& a, const juce::String& parameterID,
            const juce::String& choices)
    {
        cb.addItemList (juce::StringArray::fromTokens (choices, "|", ""), 1);
        addAndMakeVisible (cb);
        att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (a, parameterID, cb);
    }
    Choice (juce::AudioProcessorValueTreeState& a, int idx)
        : Choice (a, kSpecs[idx].id, kSpecs[idx].choices) {}
    void resized() override { cb.setBounds (getLocalBounds()); }
};

struct Panel : public juce::Component
{
    juce::String title, caption;
    int cols = 4, cellH = 84, extraH = 0;
    juce::Component* extra = nullptr;
    std::vector<juce::Component*> items;

    void add (juce::Component* c) { addAndMakeVisible (c); items.push_back (c); }
    void setExtra (juce::Component* c, int h) { extra = c; extraH = h; addAndMakeVisible (c); }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat().reduced (1.f);
        g.setGradientFill (juce::ColourGradient (pal::panel.brighter (0.04f), 0.f, 0.f,
                                                 pal::panel.darker (0.12f), 0.f, b.getHeight(), false));
        g.fillRoundedRectangle (b, 12.f);
        g.setColour (pal::edge);
        g.drawRoundedRectangle (b, 12.f, 1.2f);
        g.setGradientFill (juce::ColourGradient (pal::cyan, 12.f, 0.f, pal::mag, 120.f, 0.f, false));
        g.fillRoundedRectangle (14.f, 13.f, 3.f, 12.f, 1.5f);
        g.setColour (pal::text);
        g.setFont (juce::Font (juce::FontOptions (11.f, juce::Font::bold)));
        g.drawText (title.toUpperCase(), 24, 7, getWidth() - 30, 22, juce::Justification::centredLeft);
        g.setColour (pal::edge.withAlpha (0.65f));
        g.drawHorizontalLine (31, 14.f, (float) getWidth() - 14.f);
        if (caption.isNotEmpty())
        {
            g.setColour (pal::dim);
            g.setFont (juce::Font (juce::FontOptions (11.f)));
            g.drawFittedText (caption, 190, getHeight() - 78, getWidth() - 214, 40, juce::Justification::centredLeft, 2);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (8);
        r.removeFromTop (28);
        if (extra != nullptr)
        {
            extra->setBounds (extraH > 0 ? r.removeFromTop (extraH) : r);
            r.removeFromTop (4);
        }
        if (items.empty()) return;
        const int cw = r.getWidth() / cols;
        const int rowCount = (int) (items.size() + (size_t) cols - 1) / cols;
        const int rowHeight = juce::jmax (1, juce::jmin (r.getHeight() / rowCount,
                                                         juce::jmax (cellH, 120)));
        r.removeFromTop (juce::jmax (0, (r.getHeight() - rowHeight * rowCount) / 2));
        int row = 0, col = 0;
        for (auto* c : items)
        {
            c->setBounds (r.getX() + col * cw, r.getY() + row * rowHeight, cw, rowHeight);
            if (++col == cols) { col = 0; ++row; }
        }
    }
};

// ------------------------------------------------------------------ gravity visualiser
struct GravityView : public juce::Component, private juce::Timer
{
    GravProc& p;
    juce::Image trail;
    float t = 0.f;

    explicit GravityView (GravProc& pr) : p (pr) { startTimerHz (30); }
    void timerCallback() override { repaint(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        const int w = getWidth(), h = getHeight();
        if (w < 4 || h < 4) return;

        juce::Path clip;
        clip.addRoundedRectangle (b, 14.f);
        g.saveState();
        g.reduceClipRegion (clip);

        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff172128), b.getCentre(),
                                                  juce::Colour (0xff080c10), b.getTopLeft(), true));
        g.fillRect (b);

        if (! trail.isValid() || trail.getWidth() != w || trail.getHeight() != h)
            trail = juce::Image (juce::Image::ARGB, w, h, true);
        trail.multiplyAllAlphas (0.87f);

        const auto c = b.getCentre();
        const float sx = b.getWidth() * 0.5f * 0.46f, sy = b.getHeight() * 0.5f * 0.46f;
        const bool live = p.viz.active.load() > 0;
        t += 0.02f;
        float energy = 0.f;
        {
            juce::Graphics tg (trail);
            for (int i = 0; i < 16; ++i)
            {
                float x, y, a;
                if (live) { x = p.viz.x[i].load(); y = p.viz.y[i].load(); a = p.viz.a[i].load(); }
                else
                {
                    const float ang = t * (0.25f + (float) i * 0.045f) + (float) i;
                    const float rad = 0.5f + 1.1f * ((float) i / 16.f) + 0.12f * std::sin (t + (float) i);
                    x = std::cos (ang) * rad * 1.5f; y = std::sin (ang * 0.9f) * rad * 1.3f; a = 0.3f;
                }
                a = juce::jlimit (0.f, 1.f, a);
                energy += a;
                const float px = c.x + x * sx, py = c.y + y * sy;
                const auto col = i % 3 == 0 ? pal::mag : (i % 3 == 1 ? pal::cyan : pal::amber);
                const float r = 2.f + a * 7.f;
                tg.setColour (col.withAlpha (0.16f));
                tg.fillEllipse (px - r * 2.2f, py - r * 2.2f, r * 4.4f, r * 4.4f);
                tg.setColour (col.withAlpha (0.55f + a * 0.45f));
                tg.fillEllipse (px - r, py - r, r * 2.f, r * 2.f);
            }
        }
        g.drawImageAt (trail, 0, 0);

        // singularity + orbit rings
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        for (int k = 1; k <= 3; ++k)
            g.drawEllipse (c.x - sx * (float) k * 0.6f, c.y - sy * (float) k * 0.6f, sx * (float) k * 1.2f, sy * (float) k * 1.2f, 1.f);
        const float cr = 16.f + juce::jmin (energy, 8.f) * 2.f;
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.9f), c, juce::Colours::transparentBlack,
                                                 c.translated (cr, 0.f), true));
        g.fillEllipse (c.x - cr, c.y - cr, cr * 2.f, cr * 2.f);

        g.setColour (pal::dim);
        g.setFont (juce::Font (juce::FontOptions (11.f, juce::Font::bold)));
        g.drawText ("GRAVITY ENGINE  |  16 BODIES  |  " + juce::String (live ? "LIVE" : "IDLE"), 16, 10, 320, 16,
                    juce::Justification::centredLeft);
        g.restoreState();
        g.setColour (pal::edge);
        g.drawRoundedRectangle (b.reduced (0.5f), 14.f, 1.2f);
    }
};

// ------------------------------------------------------------------ wavetable preview
struct WaveView : public juce::Component, private juce::Timer
{
    juce::AudioProcessorValueTreeState& a;
    explicit WaveView (juce::AudioProcessorValueTreeState& s) : a (s) { startTimerHz (20); }
    void timerCallback() override { repaint(); }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setColour (juce::Colour (0xff0d1318));
        g.fillRoundedRectangle (b, 8.f);
        const float pos = a.getRawParameterValue ("a_wave")->load();
        const float warp = a.getRawParameterValue ("a_warp")->load();
        juce::Path path;
        const int N = 160;
        for (int i = 0; i < N; ++i)
        {
            const float ph = (float) i / (float) N;
            const float pw = warp > 0.001f ? std::pow (ph, 1.f + 3.f * warp) : ph;
            const float y = wavetable().read (3, pos, pw);
            const float X = b.getX() + 6.f + (b.getWidth() - 12.f) * ph;
            const float Y = b.getCentreY() - y * (b.getHeight() * 0.42f);
            if (i == 0) path.startNewSubPath (X, Y); else path.lineTo (X, Y);
        }
        g.setGradientFill (juce::ColourGradient (pal::cyan, b.getX(), 0.f, pal::mag, b.getRight(), 0.f, false));
        g.strokePath (path, juce::PathStrokeType (2.f));
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawHorizontalLine ((int) b.getCentreY(), b.getX() + 4.f, b.getRight() - 4.f);
    }
};

struct FilterResponseView : public juce::Component, private juce::Timer
{
    juce::AudioProcessorValueTreeState& parameters;
    explicit FilterResponseView (juce::AudioProcessorValueTreeState& state) : parameters (state)
    {
        startTimerHz (12);
    }
    void timerCallback() override { repaint(); }
    void paint (juce::Graphics&) override;
};

class OscillatorModuleStrip : public juce::Component, private juce::Timer
{
    struct ModuleCard : public juce::Component
    {
        GravProc& processor;
        const int index;
        juce::ComboBox kind;
        juce::ToggleButton enabled { "ON" }, filterSend { "FILTER" }, loop { "LOOP" };
        juce::TextButton sampleButton { "LOAD SAMPLE" };
        std::array<std::unique_ptr<Knob>, OSC_PARAM_COUNT> knobs;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> filterAttachment, loopAttachment;
        std::unique_ptr<juce::FileChooser> chooser;
        std::array<int, OSC_PARAM_COUNT> visibleParams {};
        int visibleParamCount = 0;
        OscillatorKind currentKind = OscillatorKind::wavetable;
        juce::String sampleStatus;

        ModuleCard (GravProc&, int);
        void refresh (const OscillatorSlot*);
        void paint (juce::Graphics&) override;
        void resized() override;
        void updateVisibleControls();
        void showSampleChooser();
    };

public:
    explicit OscillatorModuleStrip (GravProc&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    GravProc& processor;
    juce::Viewport viewport;
    juce::Component content;
    std::array<std::unique_ptr<ModuleCard>, OscillatorRackState::maxSlots> cards;
    int displayedCount = 0;
    void timerCallback() override;
    void refreshRack();
};

struct EnvelopePreview : public juce::Component, private juce::Timer
{
    juce::AudioProcessorValueTreeState& parameters;

    explicit EnvelopePreview (juce::AudioProcessorValueTreeState& state) : parameters (state)
    {
        startTimerHz (20);
    }

    void timerCallback() override { repaint(); }
    void paint (juce::Graphics&) override;
    void drawEnvelope (juce::Graphics&, juce::Rectangle<float>, const char*,
                       const char*, const char*, const char*, const char*, const juce::Colour&);
};

// ------------------------------------------------------------------ mod matrix
struct MatrixView : public juce::Component
{
    struct Row
    {
        Choice src, dst;
        juce::Slider amt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
        Row (juce::AudioProcessorValueTreeState& a, int i)
            : src (a, MS1_SRC + 3 * i), dst (a, MS1_DST + 3 * i)
        {
            amt.setSliderStyle (juce::Slider::LinearHorizontal);
            amt.setTextBoxStyle (juce::Slider::TextBoxRight, false, 56, 20);
            amt.setNumDecimalPlacesToDisplay (2);
            att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (a, kSpecs[MS1_AMT + 3 * i].id, amt);
            amt.setDoubleClickReturnValue (true, 0.0);
            amt.textFromValueFunction = [] (double v) { return juce::String (v, 2); };
            amt.valueFromTextFunction = [] (const juce::String& t) { return (double) t.getFloatValue(); };
            amt.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
            amt.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
            amt.setColour (juce::Slider::textBoxTextColourId, pal::text);
            amt.updateText();
        }
    };
    std::vector<std::unique_ptr<Row>> rows;

    explicit MatrixView (juce::AudioProcessorValueTreeState& a)
    {
        for (int i = 0; i < 8; ++i)
        {
            rows.push_back (std::make_unique<Row> (a, i));
            addAndMakeVisible (rows.back()->src);
            addAndMakeVisible (rows.back()->dst);
            addAndMakeVisible (rows.back()->amt);
        }
    }

    void paint (juce::Graphics& g) override
    {
        g.setFont (juce::Font (juce::FontOptions (10.f, juce::Font::bold)));
        g.setColour (pal::dim);
        g.drawText ("SOURCE", 34, 0, 150, 16, juce::Justification::centredLeft);
        g.drawText ("DESTINATION", 232, 0, 150, 16, juce::Justification::centredLeft);
        g.drawText ("AMOUNT", 424, 0, 100, 16, juce::Justification::centredLeft);
        const int rh = (getHeight() - 18) / 8;
        g.setFont (juce::Font (juce::FontOptions (13.f, juce::Font::bold)));
        for (int i = 0; i < 8; ++i)
        {
            g.setColour (pal::cyan.withAlpha (0.7f));
            g.drawText (juce::String (i + 1), 4, 18 + i * rh, 24, rh, juce::Justification::centred);
            g.setColour (pal::mag);
            g.drawText (juce::String::fromUTF8 ("\xe2\x86\x92"), 200, 18 + i * rh, 28, rh, juce::Justification::centred);
        }
    }

    void resized() override
    {
        const int rh = (getHeight() - 18) / 8;
        for (int i = 0; i < 8; ++i)
        {
            const int y = 18 + i * rh + 3;
            auto& r = *rows[(size_t) i];
            r.src.setBounds (34, y, 164, rh - 6);
            r.dst.setBounds (232, y, 186, rh - 6);
            r.amt.setBounds (424, y, getWidth() - 430, rh - 6);
        }
    }
};

// ------------------------------------------------------------------ editor
class GravEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit GravEditor (GravProc&);
    ~GravEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    GravProc& proc;
    GravLAF laf;
    juce::OwnedArray<juce::Component> owned;
    juce::OwnedArray<Panel> panels;

    MatrixView matrix;
    FilterResponseView filterResponse;
    OscillatorModuleStrip oscillatorModules;
    EnvelopePreview envelopes;
    juce::Component pages[3];
    juce::TextButton tabs[3], prevBtn, nextBtn, presetBtn, rackBtn, aboutBtn;
    AboutScreen aboutScreen;
    OscillatorRackScreen rackScreen;
    Panel* macroPanel = nullptr;
    int shownPreset = -1;

    Panel* newPanel (const juce::String& title, int cols, int cellH);
    Knob* addKnob (Panel& p, int idx, const juce::String& label);
    void showPage (int i);
    void showPresetMenu();
    void updatePresetText();
    void timerCallback() override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GravEditor)
};
