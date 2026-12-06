#pragma once
#include "Processor.h"

namespace pal
{
    inline const juce::Colour bg (0xff090d15), panel (0xff121a28), edge (0xff2a3a50), cyan (0xff58f0d0),
                              mag (0xffa58cff), amber (0xffffbd72), text (0xffedf5ff), dim (0xff91a3bb);
}

// ------------------------------------------------------------------ look & feel
struct GravLAF : public juce::LookAndFeel_V4
{
    GravLAF()
    {
        using namespace juce;
        setColour (ComboBox::backgroundColourId, Colour (0xff0d1420));
        setColour (ComboBox::outlineColourId, pal::edge);
        setColour (ComboBox::textColourId, pal::text);
        setColour (ComboBox::arrowColourId, pal::cyan);
        setColour (PopupMenu::backgroundColourId, Colour (0xff101827));
        setColour (PopupMenu::textColourId, pal::text);
        setColour (PopupMenu::highlightedBackgroundColourId, pal::cyan.withAlpha (0.2f));
        setColour (PopupMenu::highlightedTextColourId, Colours::white);
        setColour (Label::textColourId, pal::text);
        setColour (Slider::textBoxTextColourId, pal::text);
        setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
        setColour (TextButton::buttonColourId, Colour (0xff111a28));
        setColour (TextButton::buttonOnColourId, pal::cyan.withAlpha (0.16f));
        setColour (TextButton::textColourOffId, pal::text);
        setColour (TextButton::textColourOnId, Colours::white);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&,
                               bool isMouseOverButton, bool isButtonDown) override
    {
        auto bounds = button.getLocalBounds().toFloat().reduced (1.f);
        auto fill = juce::Colour (0xff111a28);
        const auto activeColour = button.findColour (juce::TextButton::buttonOnColourId);
        if (button.getToggleState())
            fill = activeColour;
        else if (isButtonDown)
            fill = pal::cyan.withAlpha (0.2f);
        else if (isMouseOverButton)
            fill = fill.brighter (0.12f);

        g.setGradientFill (juce::ColourGradient (fill.brighter (0.08f), bounds.getTopLeft(),
                                                 fill.darker (0.08f), bounds.getBottomLeft(), false));
        g.fillRoundedRectangle (bounds, 5.f);
        g.setColour (button.getToggleState() ? activeColour.withAlpha (0.95f) : pal::edge);
        g.drawRoundedRectangle (bounds, 5.f, 1.f);
        if (button.getToggleState())
        {
            g.setColour (activeColour.withAlpha (0.85f));
            g.fillRoundedRectangle (bounds.withHeight (2.f).reduced (8.f, 0.f), 1.f);
        }
    }

    void drawComboBox (juce::Graphics& g, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH, juce::ComboBox&) override
    {
        auto bounds = juce::Rectangle<float> (0.f, 0.f, (float) width, (float) height).reduced (0.5f);
        g.setColour (isButtonDown ? pal::cyan.withAlpha (0.16f) : juce::Colour (0xff0d1420));
        g.fillRoundedRectangle (bounds, 5.f);
        g.setColour (pal::edge);
        g.drawRoundedRectangle (bounds, 5.f, 1.f);

        const float cx = (float) buttonX + (float) buttonW * 0.5f;
        const float cy = (float) buttonY + (float) buttonH * 0.5f;
        juce::Path arrow;
        arrow.startNewSubPath (cx - 4.f, cy - 2.f);
        arrow.lineTo (cx, cy + 2.f);
        arrow.lineTo (cx + 4.f, cy - 2.f);
        g.setColour (pal::cyan);
        g.strokePath (arrow, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float a0, float a1, juce::Slider& slider) override
    {
        auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.f);
        const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
        const auto c = b.getCentre();
        const bool highlighted = slider.isEnabled() && (slider.isMouseOver() || slider.isMouseButtonDown());
        const float amount = juce::jlimit (0.f, 1.f, pos);

        auto housing = juce::Rectangle<float> (c.x - r * 0.9f, c.y - r * 0.9f, r * 1.8f, r * 1.8f);
        g.setColour (juce::Colours::black.withAlpha (0.38f));
        g.fillEllipse (housing.translated (0.f, 2.f));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff56667b), c.x - r, c.y - r,
                                                 juce::Colour (0xff111723), c.x + r, c.y + r, false));
        g.fillEllipse (housing);
        g.setColour (pal::edge.brighter (highlighted ? 0.4f : 0.12f));
        g.drawEllipse (housing, 1.f);

        const float faceRadius = r * 0.69f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff27364b), c.x - faceRadius,
                                                 c.y - faceRadius, juce::Colour (0xff0e1420),
                                                 c.x + faceRadius, c.y + faceRadius, false));
        g.fillEllipse (c.x - faceRadius, c.y - faceRadius, faceRadius * 2.f, faceRadius * 2.f);
        g.setColour (juce::Colours::white.withAlpha (0.055f));
        g.drawEllipse (c.x - faceRadius + 1.f, c.y - faceRadius + 1.f,
                       faceRadius * 2.f - 2.f, faceRadius * 2.f - 2.f, 1.f);

        juce::Path track;
        track.addCentredArc (c.x, c.y, r * 0.78f, r * 0.78f, 0.f, a0, a1, true);
        g.setColour (pal::edge.brighter (0.12f));
        g.strokePath (track, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));

        for (int i = 0; i <= 10; ++i)
        {
            const float tickAngle = a0 + (a1 - a0) * (float) i / 10.f;
            const float innerRadius = r * 0.82f;
            const float outerRadius = r * (i % 5 == 0 ? 0.9f : 0.87f);
            juce::Path tick;
            tick.startNewSubPath (c.x + std::sin (tickAngle) * innerRadius,
                                  c.y - std::cos (tickAngle) * innerRadius);
            tick.lineTo (c.x + std::sin (tickAngle) * outerRadius,
                         c.y - std::cos (tickAngle) * outerRadius);
            const auto tickColour = (float) i / 10.f <= amount
                                        ? pal::cyan.withAlpha (highlighted ? 0.95f : 0.72f)
                                        : pal::dim.withAlpha (0.48f);
            g.setColour (tickColour);
            g.strokePath (tick, juce::PathStrokeType (i % 5 == 0 ? 1.5f : 1.f,
                                                       juce::PathStrokeType::curved,
                                                       juce::PathStrokeType::rounded));
        }

        const float ang = a0 + amount * (a1 - a0);
        juce::Path val;
        val.addCentredArc (c.x, c.y, r * 0.78f, r * 0.78f, 0.f, a0, ang, true);
        g.setColour (pal::cyan.withAlpha (highlighted ? 0.2f : 0.1f));
        g.strokePath (val, juce::PathStrokeType (8.f, juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));
        g.setGradientFill (juce::ColourGradient (pal::cyan, c.x - r, c.y, pal::mag,
                                                 c.x + r, c.y, false));
        g.strokePath (val, juce::PathStrokeType (4.f, juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));

        const juce::Point<float> pointer (c.x + std::sin (ang) * r * 0.48f,
                                          c.y - std::cos (ang) * r * 0.48f);
        juce::Path needle;
        needle.startNewSubPath (c.x, c.y);
        needle.lineTo (pointer);
        g.setColour (pal::text.withAlpha (0.86f));
        g.strokePath (needle, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved,
                                                    juce::PathStrokeType::rounded));

        const float hubRadius = r * 0.14f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffffe2b2), c.x - hubRadius,
                                                 c.y - hubRadius, pal::cyan, c.x + hubRadius,
                                                 c.y + hubRadius, false));
        g.fillEllipse (c.x - hubRadius, c.y - hubRadius, hubRadius * 2.f, hubRadius * 2.f);
        g.setColour (juce::Colour (0xff0b111b));
        g.fillEllipse (c.x - hubRadius * 0.42f, c.y - hubRadius * 0.42f,
                       hubRadius * 0.84f, hubRadius * 0.84f);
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

    Knob (juce::AudioProcessorValueTreeState& a, int idx, const juce::String& name)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setPopupDisplayEnabled (true, true, nullptr);
        s.setTooltip ("Double-click to reset " + juce::String (kSpecs[idx].name));
        s.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
        addAndMakeVisible (s);
        l.setText (name, juce::dontSendNotification);
        l.setJustificationType (juce::Justification::centred);
        l.setFont (juce::Font (juce::FontOptions (11.f)));
        l.setColour (juce::Label::textColourId, pal::dim);
        l.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (l);
        att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (a, kSpecs[idx].id, s);
        s.setDoubleClickReturnValue (true, kSpecs[idx].df);
    }
    void resized() override
    {
        auto r = getLocalBounds();
        l.setBounds (r.removeFromBottom (14));
        s.setBounds (r);
    }
};

struct Choice : public juce::Component
{
    juce::ComboBox cb;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
    Choice (juce::AudioProcessorValueTreeState& a, int idx)
    {
        cb.addItemList (juce::StringArray::fromTokens (kSpecs[idx].choices, "|", ""), 1);
        addAndMakeVisible (cb);
        att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (a, kSpecs[idx].id, cb);
    }
    void resized() override { cb.setBounds (getLocalBounds()); }
};

struct Panel : public juce::Component
{
    juce::String title, caption;
    int cols = 4, cellH = 84, extraH = 0;
    juce::Component* extra = nullptr;
    std::vector<juce::Component*> items;
    const std::atomic<float>* activeValue = nullptr;
    float neutralValue = 0.f;

    void add (juce::Component* c) { addAndMakeVisible (c); items.push_back (c); }
    void setExtra (juce::Component* c, int h) { extra = c; extraH = h; addAndMakeVisible (c); }
    void setActiveParameter (juce::AudioProcessorValueTreeState& state, int index)
    {
        activeValue = state.getRawParameterValue (kSpecs[index].id);
        neutralValue = kSpecs[index].df;
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat().reduced (1.f);
        const bool active = activeValue != nullptr && std::abs (activeValue->load() - neutralValue) > 0.001f;
        g.setColour (juce::Colours::black.withAlpha (0.24f));
        g.fillRoundedRectangle (b.translated (0.f, 3.f), 9.f);
        g.setGradientFill (juce::ColourGradient (pal::panel.brighter (0.11f), b.getTopLeft(),
                                                 pal::panel.darker (0.18f), b.getBottomLeft(), false));
        g.fillRoundedRectangle (b, 9.f);
        g.setColour (pal::edge.withAlpha (0.9f));
        g.drawRoundedRectangle (b, 9.f, 1.f);
        g.setColour (juce::Colour (0xff0c1320).withAlpha (0.7f));
        g.fillRoundedRectangle (juce::Rectangle<float> (2.f, 2.f, b.getWidth() - 4.f, 27.f), 8.f);
        g.setColour (pal::edge.withAlpha (0.65f));
        g.drawHorizontalLine (30, 12.f, b.getRight() - 10.f);
        g.setColour (active ? pal::cyan : pal::edge.brighter (0.1f));
        g.fillRoundedRectangle (juce::Rectangle<float> (2.f, 10.f, 3.f, 12.f), 1.5f);
        if (activeValue != nullptr)
        {
            g.setColour (active ? pal::cyan : pal::edge);
            g.fillEllipse ((float) getWidth() - 19.f, 11.f, 6.f, 6.f);
        }
        g.setColour (pal::text);
        g.setFont (juce::Font (juce::FontOptions (11.f, juce::Font::bold)));
        g.drawText (title.toUpperCase(), 14, 6, getWidth() - 42, 21, juce::Justification::centredLeft);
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
        r.removeFromTop (24);
        if (extra != nullptr)
        {
            extra->setBounds (extraH > 0 ? r.removeFromTop (extraH) : r);
            r.removeFromTop (4);
        }
        if (items.empty()) return;
        const int rows = (static_cast<int> (items.size()) + cols - 1) / cols;
        const int contentHeight = rows * cellH;
        if (contentHeight < r.getHeight())
            r.removeFromTop ((r.getHeight() - contentHeight) / 2);
        const int cw = r.getWidth() / cols;
        int row = 0, col = 0;
        for (auto* c : items)
        {
            c->setBounds (r.getX() + col * cw, r.getY() + row * cellH, cw, cellH);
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
        clip.addRoundedRectangle (b, 10.f);
        g.saveState();
        g.reduceClipRegion (clip);

        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff17243a), b.getCentre(),
                                                 juce::Colour (0xff070b12), b.getTopLeft(), true));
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
                const auto col = i % 3 == 0 ? pal::cyan : (i % 3 == 1 ? pal::mag : pal::amber);
                const float r = 2.f + a * 7.f;
                tg.setColour (col.withAlpha (0.16f));
                tg.fillEllipse (px - r * 2.2f, py - r * 2.2f, r * 4.4f, r * 4.4f);
                tg.setColour (col.withAlpha (0.55f + a * 0.45f));
                tg.fillEllipse (px - r, py - r, r * 2.f, r * 2.f);
            }
        }
        g.drawImageAt (trail, 0, 0);

        // singularity + orbit rings
        g.setColour (pal::cyan.withAlpha (0.075f));
        for (int k = 1; k <= 3; ++k)
            g.drawEllipse (c.x - sx * (float) k * 0.6f, c.y - sy * (float) k * 0.6f, sx * (float) k * 1.2f, sy * (float) k * 1.2f, 1.f);
        const float cr = 16.f + juce::jmin (energy, 8.f) * 2.f;
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.9f), c, juce::Colours::transparentBlack,
                                                 c.translated (cr, 0.f), true));
        g.fillEllipse (c.x - cr, c.y - cr, cr * 2.f, cr * 2.f);

        g.setColour (pal::dim);
        g.setFont (juce::Font (juce::FontOptions (11.f, juce::Font::bold)));
        g.drawText ("ASTRAEON CORE  /  16 BODIES  /  " + juce::String (live ? "LIVE" : "IDLE"), 16, 10, 320, 16,
                    juce::Justification::centredLeft);
        g.restoreState();
        g.setColour (pal::edge);
        g.drawRoundedRectangle (b.reduced (0.5f), 10.f, 1.2f);
    }
};

// ------------------------------------------------------------------ wavetable preview
struct WaveView : public juce::Component, private juce::Timer
{
    juce::AudioProcessorValueTreeState& a;
    GravProc& proc;
    explicit WaveView (GravProc& p) : a (p.apvts), proc (p) { startTimerHz (20); }
    void timerCallback() override { repaint(); }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff121d2d), b.getTopLeft(),
                                                 juce::Colour (0xff090e18), b.getBottomLeft(), false));
        g.fillRoundedRectangle (b, 8.f);
        g.setColour (pal::cyan.withAlpha (0.12f));
        for (int i = 1; i < 8; ++i)
        {
            const float x = b.getX() + b.getWidth() * (float) i / 8.f;
            g.drawVerticalLine (juce::roundToInt (x), b.getY() + 4.f, b.getBottom() - 4.f);
        }
        g.setColour (pal::edge.withAlpha (0.45f));
        g.drawHorizontalLine (juce::roundToInt (b.getCentreY()), b.getX() + 4.f, b.getRight() - 4.f);
        const int mode = (int) a.getRawParameterValue ("a_mode")->load();
        const auto* sample = proc.getCurrentSample();
        if (mode > 0 && sample == nullptr)
        {
            g.setColour (pal::dim);
            g.setFont (juce::Font (juce::FontOptions (10.f, juce::Font::bold)));
            g.drawFittedText ("LOAD A SAMPLE TO ENABLE THIS ENGINE",
                              getLocalBounds().reduced (8), juce::Justification::centred, 1);
            return;
        }

        const float pos = a.getRawParameterValue ("a_wave")->load();
        const float warp = a.getRawParameterValue ("a_warp")->load();
        juce::Path path;
        const int N = 160;
        for (int i = 0; i < N; ++i)
        {
            const float ph = (float) i / (float) (N - 1);
            float y = 0.f;
            if (mode == 0)
            {
                const float pw = warp > 0.001f ? std::pow (ph, 1.f + 3.f * warp) : ph;
                y = wavetable().read (3, pos, pw);
            }
            else
            {
                const int length = sample->audio.getNumSamples();
                const int index = juce::jlimit (0, length - 1,
                                                juce::roundToInt (ph * (float) (length - 1)));
                y = (sample->audio.getSample (0, index) + sample->audio.getSample (1, index)) * 0.5f;
            }
            const float X = b.getX() + 6.f + (b.getWidth() - 12.f) * ph;
            const float Y = b.getCentreY() - y * (b.getHeight() * 0.42f);
            if (i == 0) path.startNewSubPath (X, Y); else path.lineTo (X, Y);
        }
        g.setGradientFill (juce::ColourGradient (pal::cyan, b.getX(), 0.f, pal::mag, b.getRight(), 0.f, false));
        g.strokePath (path, juce::PathStrokeType (2.f));
        if (mode > 0)
        {
            g.setColour (pal::dim);
            g.setFont (juce::Font (juce::FontOptions (9.f, juce::Font::bold)));
            g.drawFittedText (sample->name, getLocalBounds().reduced (8).removeFromTop (14),
                              juce::Justification::centredLeft, 1);
        }
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawHorizontalLine ((int) b.getCentreY(), b.getX() + 4.f, b.getRight() - 4.f);
    }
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
        for (int i = 0; i < 12; ++i)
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
        const int rh = (getHeight() - 18) / 12;
        for (int i = 0; i < 12; ++i)
        {
            auto row = juce::Rectangle<float> (30.f, (float) (18 + i * rh + 2),
                                               (float) getWidth() - 34.f, (float) rh - 4.f);
            if ((i & 1) == 0)
            {
                g.setColour (pal::cyan.withAlpha (0.025f));
                g.fillRoundedRectangle (row, 6.f);
            }
            g.setColour (pal::cyan.withAlpha (0.7f));
            g.drawText (juce::String (i + 1), 4, 18 + i * rh, 24, rh, juce::Justification::centred);
            g.setColour (pal::mag);
            g.drawText (juce::String::fromUTF8 ("\xe2\x86\x92"), 200, 18 + i * rh, 28, rh, juce::Justification::centred);
        }
    }

    void resized() override
    {
        const int rh = (getHeight() - 18) / 12;
        for (int i = 0; i < 12; ++i)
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

    GravityView viz;
    MatrixView matrix;
    WaveView wave;
    Choice fxChain;
    juce::Label fxChainLabel;
    std::unique_ptr<juce::FileChooser> sampleChooser;
    juce::TextButton* sampleButton = nullptr;
    juce::Component pages[5];
    juce::TextButton tabs[5], prevBtn, nextBtn, presetBtn;
    Panel* macroPanel = nullptr;
    int shownPreset = -1;

    Panel* newPanel (const juce::String& title, int cols, int cellH);
    Knob* addKnob (Panel& p, int idx, const juce::String& label);
    void showPage (int i);
    void showPresetMenu();
    void showSampleChooser();
    void updatePresetText();
    void timerCallback() override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GravEditor)
};
