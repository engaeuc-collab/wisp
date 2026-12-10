#include "PluginEditor.h"
#include "PluginProcessor.h"

#include <cmath>
#include <complex>

namespace
{
    const char* knobIds[] = {
        "a_shape", "a_level", "a_pan", "a_oct", "a_fm",
        "b_shape", "b_level", "b_pan", "b_oct", "b_fm",
        "cutoff", "resonance", "filterAmount",
        "attack", "decay", "sustain", "release",
        "filterAttack", "filterDecay", "filterSustain", "filterRelease",
        "unison", "detune", "spread",
        "volume",
        "gate_thresh", "gate_smooth", "gate_mix",
        "fxfilter_cutoff", "fxfilter_reso", "fxfilter_mix",
        "phaser_rate", "phaser_depth", "phaser_mix",
        "chorus_rate", "chorus_depth", "chorus_mix",
        "dist_drive", "dist_tone", "dist_mix",
        "eq_low", "eq_mid", "eq_high",
        "comp_thresh", "comp_ratio", "comp_mix",
        "delay_time", "delay_feedback", "delay_mix",
        "reverb_size", "reverb_damp", "reverb_mix"
    };

    const char* knobNames[] = {
        "SHAPE", "LEVEL", "PAN", "OCT", "FM",
        "SHAPE", "LEVEL", "PAN", "OCT", "FM",
        "CUTOFF", "RESO", "ENV AMT",
        "ATTACK", "DECAY", "SUSTAIN", "RELEASE",
        "ATTACK", "DECAY", "SUSTAIN", "RELEASE",
        "UNISON", "DETUNE", "SPREAD",
        "VOLUME",
        "THRESH", "SMOOTH", "MIX",
        "CUTOFF", "RESO", "MIX",
        "RATE", "DEPTH", "MIX",
        "RATE", "DEPTH", "MIX",
        "DRIVE", "TONE", "MIX",
        "LOW", "MID", "HIGH",
        "THRESH", "RATIO", "MIX",
        "TIME", "FEEDBACK", "MIX",
        "SIZE", "DAMP", "MIX"
    };

    juce::Font labelFont (float height, float kerning = 0.12f, bool bold = true)
    {
        auto font = juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
        return font.withExtraKerningFactor (kerning);
    }

    Theme makeTheme (const juce::String& name,
                     juce::uint32 background, juce::uint32 panel, juce::uint32 panelHeader,
                     juce::uint32 border, juce::uint32 text, juce::uint32 dimText,
                     juce::uint32 accent, juce::uint32 accent2,
                     juce::uint32 knobBody, juce::uint32 knobRim)
    {
        Theme theme;
        theme.name         = name;
        theme.background   = juce::Colour (background);
        theme.panel        = juce::Colour (panel);
        theme.panelHeader  = juce::Colour (panelHeader);
        theme.border       = juce::Colour (border);
        theme.text         = juce::Colour (text);
        theme.dimText      = juce::Colour (dimText);
        theme.accent       = juce::Colour (accent);
        theme.accent2      = juce::Colour (accent2);
        theme.knobBody     = juce::Colour (knobBody);
        theme.knobRim      = juce::Colour (knobRim);
        return theme;
    }

    Theme mixThemes (const Theme& a, const Theme& b, float amount)
    {
        auto mix = [] (juce::Colour x, juce::Colour y, float t)
        {
            return x.interpolatedWith (y, t);
        };

        Theme result;
        result.name         = amount < 0.5f ? a.name : b.name;
        result.background   = mix (a.background,   b.background,   amount);
        result.panel        = mix (a.panel,        b.panel,        amount);
        result.panelHeader  = mix (a.panelHeader,  b.panelHeader,  amount);
        result.border       = mix (a.border,       b.border,       amount);
        result.text         = mix (a.text,         b.text,         amount);
        result.dimText      = mix (a.dimText,      b.dimText,      amount);
        result.accent       = mix (a.accent,       b.accent,       amount);
        result.accent2      = mix (a.accent2,      b.accent2,      amount);
        result.knobBody     = mix (a.knobBody,     b.knobBody,     amount);
        result.knobRim      = mix (a.knobRim,      b.knobRim,      amount);
        return result;
    }

    /** Display-only wave shape change. It never touches the audio. */
    float applyDisplayFx (float value, int fx)
    {
        switch (fx)
        {
            case 1: return std::tanh (value * 2.2f) / std::tanh (2.2f);          // soft clip
            case 2: return std::sin (value * juce::MathConstants<float>::halfPi); // fold
            case 3: return value >= 0.0f                                         // asym
                              ? std::tanh (value * 3.0f) / std::tanh (3.0f)
                              : std::tanh (value * 0.8f) / std::tanh (0.8f) * 0.7f;
            case 4: return std::round (value * 8.0f) / 8.0f;                     // crush
            default: return value;
        }
    }

    double lowPassDecibels (double frequency, double cutoff, double q)
    {
        constexpr double rate = 48000.0;

        const auto w0 = juce::MathConstants<double>::twoPi
                          * juce::jlimit (20.0, rate * 0.45, cutoff) / rate;
        const auto cosW = std::cos (w0);
        const auto alpha = std::sin (w0) / (2.0 * q);

        const auto b0 = (1.0 - cosW) * 0.5;
        const auto b1 = 1.0 - cosW;
        const auto a0 = 1.0 + alpha;
        const auto a1 = -2.0 * cosW;
        const auto a2 = 1.0 - alpha;

        const auto w = juce::MathConstants<double>::twoPi * frequency / rate;
        const std::complex<double> z1 (std::cos (-w), std::sin (-w));
        const auto z2 = z1 * z1;

        const auto response = (b0 + b1 * z1 + b0 * z2) / (a0 + a1 * z1 + a2 * z2);
        return 20.0 * std::log10 (juce::jmax (1.0e-6, std::abs (response)));
    }

    void paintHills (juce::Graphics& g, juce::Rectangle<int> area, const Theme& theme)
    {
        if (area.getWidth() <= 0 || area.getHeight() <= 0)
            return;

        auto paintHill = [&] (float heightFactor, float alpha, juce::Colour colour)
        {
            const float x = (float) area.getX();
            const float w = (float) area.getWidth();
            const float baseY = (float) area.getBottom() - (float) area.getHeight() * heightFactor;

            juce::Path path;
            path.startNewSubPath (x, (float) area.getBottom());
            path.lineTo (x, baseY + 20.0f);
            path.cubicTo (x + w * 0.18f, baseY - 35.0f,
                          x + w * 0.36f, baseY + 45.0f,
                          x + w * 0.55f, baseY + 5.0f);
            path.cubicTo (x + w * 0.72f, baseY - 30.0f,
                          x + w * 0.86f, baseY + 30.0f,
                          x + w,         baseY + 2.0f);
            path.lineTo (x + w, (float) area.getBottom());
            path.closeSubPath();

            g.setColour (colour.withAlpha (alpha));
            g.fillPath (path);
        };

        paintHill (0.42f, 0.05f, theme.accent2);
        paintHill (0.26f, 0.05f, theme.accent);
    }
}

//==============================================================================
WispLookAndFeel::WispLookAndFeel()
{
    setTheme (theme, 0);
}

void WispLookAndFeel::setTheme (const Theme& newTheme, int seasonIndex)
{
    theme = newTheme;
    season = juce::jlimit (0, 3, seasonIndex);

    setColour (juce::Slider::textBoxTextColourId, theme.dimText);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::rotarySliderFillColourId, theme.accent);
    setColour (juce::Slider::rotarySliderOutlineColourId, theme.knobRim);

    setColour (juce::Label::textColourId, theme.dimText);
    setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);

    setColour (juce::ComboBox::backgroundColourId, theme.panelHeader);
    setColour (juce::ComboBox::textColourId, theme.text);
    setColour (juce::ComboBox::outlineColourId, theme.border);
    setColour (juce::ComboBox::arrowColourId, theme.accent);
    setColour (juce::ComboBox::focusedOutlineColourId, theme.accent);

    setColour (juce::PopupMenu::backgroundColourId, theme.panel);
    setColour (juce::PopupMenu::textColourId, theme.text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, theme.accent.withAlpha (0.22f));
    setColour (juce::PopupMenu::highlightedTextColourId, theme.text);

    setColour (juce::ToggleButton::textColourId, theme.dimText);
    setColour (juce::ToggleButton::tickColourId, theme.accent);
    setColour (juce::ToggleButton::tickDisabledColourId, theme.border);

    setColour (juce::TextButton::buttonColourId, theme.panelHeader);
    setColour (juce::TextButton::buttonOnColourId, theme.accent.withAlpha (0.22f));
    setColour (juce::TextButton::textColourOffId, theme.dimText);
    setColour (juce::TextButton::textColourOnId, theme.text);
}

void WispLookAndFeel::drawSeasonMotif (juce::Graphics& g, float centreX, float centreY, float radius) const
{
    const float inner = radius - 5.5f;
    const float outer = radius - 3.0f;

    if (outer <= inner)
        return;

    const auto pointAt = [centreX, centreY] (float angle, float distance)
    {
        return juce::Point<float> (centreX + std::cos (angle) * distance,
                                   centreY + std::sin (angle) * distance);
    };

    switch (season)
    {
        case 0:     // Spring: small leaves.
            for (int i = 0; i < 3; ++i)
            {
                const float angle = juce::MathConstants<float>::twoPi * (float) i / 3.0f
                                      + juce::MathConstants<float>::halfPi;

                juce::Path leaf;
                leaf.addEllipse (inner, -1.6f, outer - inner, 3.2f);
                g.setColour (theme.accent2.withAlpha (0.55f));
                g.fillPath (leaf, juce::AffineTransform::rotation (angle).translated (centreX, centreY));
            }
            break;

        case 1:     // Summer: sun rays.
            for (int i = 0; i < 8; ++i)
            {
                const float angle = juce::MathConstants<float>::twoPi * (float) i / 8.0f;
                g.setColour (theme.accent.withAlpha (0.35f));
                g.drawLine (juce::Line<float> (pointAt (angle, inner), pointAt (angle, outer)), 1.0f);
            }
            break;

        case 2:     // Autumn: four falling leaf dashes.
            for (int i = 0; i < 4; ++i)
            {
                const float angle = juce::MathConstants<float>::twoPi * (float) i / 4.0f + 0.5f;

                juce::Path dash;
                dash.addRoundedRectangle (inner, -1.1f, outer - inner + 1.0f, 2.2f, 1.1f);
                g.setColour (theme.accent2.withAlpha (0.60f));
                g.fillPath (dash, juce::AffineTransform::rotation (angle).translated (centreX, centreY));
            }
            break;

        default:    // Winter: frost spikes.
            for (int i = 0; i < 6; ++i)
            {
                const float angle = juce::MathConstants<float>::twoPi * (float) i / 6.0f;
                g.setColour (theme.accent2.withAlpha (0.45f));
                g.drawLine (juce::Line<float> (pointAt (angle, inner), pointAt (angle, outer)), 1.2f);
            }
            break;
    }
}

void WispLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                        float sliderPos, float rotaryStartAngle,
                                        float rotaryEndAngle, juce::Slider&)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (2.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const float centreX = bounds.getCentreX();
    const float centreY = bounds.getCentreY();
    const float arcRadius = radius - 1.5f;
    const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

    drawSeasonMotif (g, centreX, centreY, radius);

    juce::Path track;
    track.addCentredArc (centreX, centreY, arcRadius, arcRadius, 0.0f,
                         rotaryStartAngle, rotaryEndAngle, true);
    g.setColour (theme.knobRim.withAlpha (0.55f));
    g.strokePath (track, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));

    if (sliderPos > 0.002f)
    {
        juce::Path value;
        value.addCentredArc (centreX, centreY, arcRadius, arcRadius, 0.0f,
                             rotaryStartAngle, angle, true);
        g.setColour (theme.accent);
        g.strokePath (value, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));
    }

    const float bodyRadius = radius - 6.5f;

    if (bodyRadius > 2.0f)
    {
        g.setColour (theme.knobBody);
        g.fillEllipse (centreX - bodyRadius, centreY - bodyRadius,
                       bodyRadius * 2.0f, bodyRadius * 2.0f);

        g.setColour (theme.knobRim.withAlpha (0.8f));
        g.drawEllipse (centreX - bodyRadius, centreY - bodyRadius,
                       bodyRadius * 2.0f, bodyRadius * 2.0f, 1.0f);

        juce::Path pointer;
        pointer.addRoundedRectangle (-1.1f, -bodyRadius + 3.0f, 2.2f, bodyRadius * 0.6f, 1.1f);
        g.setColour (theme.accent);
        g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centreX, centreY));
    }
}

juce::Label* WispLookAndFeel::createSliderTextBox (juce::Slider& slider)
{
    auto* label = juce::LookAndFeel_V4::createSliderTextBox (slider);

    // Let the label find its text colour in the look and feel, so a theme
    // change recolours the values without rebuilding the sliders.
    label->removeColour (juce::Label::textColourId);
    label->removeColour (juce::Label::backgroundColourId);
    label->removeColour (juce::Label::outlineColourId);

    label->setFont (juce::Font (juce::FontOptions (9.0f)));
    label->setJustificationType (juce::Justification::centred);
    return label;
}

void WispLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool,
                                    int, int, int, int, juce::ComboBox& box)
{
    auto bounds = juce::Rectangle<int> (0, 0, width, height).toFloat().reduced (0.5f);

    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (bounds, 3.0f);

    g.setColour (box.findColour (juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle (bounds, 3.0f, 1.0f);

    const float centreX = (float) width - 10.0f;
    const float centreY = (float) height * 0.5f;

    juce::Path arrow;
    arrow.startNewSubPath (centreX - 4.0f, centreY - 2.0f);
    arrow.lineTo (centreX, centreY + 2.0f);
    arrow.lineTo (centreX + 4.0f, centreY - 2.0f);
    g.setColour (box.findColour (juce::ComboBox::arrowColourId));
    g.strokePath (arrow, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));
}

juce::Font WispLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return labelFont (9.5f, 0.10f, false);
}

//==============================================================================
SectionPanel::SectionPanel (juce::String titleText, juce::String tagText)
    : title (std::move (titleText)), tag (std::move (tagText))
{
    setInterceptsMouseClicks (false, false);
}

void SectionPanel::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    constexpr float corner = 4.0f;

    juce::Path body;
    body.addRoundedRectangle (bounds, corner);
    g.setColour (theme.panel);
    g.fillPath (body);

    juce::Path header;
    header.addRoundedRectangle (bounds.getX(), bounds.getY(), bounds.getWidth(),
                                (float) headerHeight, corner, corner, true, true, false, false);
    g.setColour (theme.panelHeader);
    g.fillPath (header);

    g.setColour (theme.border);
    g.drawRoundedRectangle (bounds, corner, 1.0f);

    g.setColour (theme.accent);
    g.fillRect (bounds.getX() + 8.0f, bounds.getY() + 7.0f, 3.0f, (float) headerHeight - 14.0f);

    const auto headerArea = juce::Rectangle<int> ((int) bounds.getX(), (int) bounds.getY(),
                                                  (int) bounds.getWidth(), headerHeight);

    g.setColour (theme.text);
    g.setFont (labelFont (10.0f, 0.18f));
    g.drawText (title.toUpperCase(), headerArea.withTrimmedLeft (17).withTrimmedRight (72),
                juce::Justification::centredLeft, false);

    if (tag.isNotEmpty())
    {
        g.setColour (theme.dimText.withAlpha (0.9f));
        g.setFont (labelFont (8.5f, 0.10f, false));
        g.drawText (tag.toUpperCase(), headerArea.withTrimmedRight (10),
                    juce::Justification::centredRight, false);
    }
}

juce::Rectangle<int> SectionPanel::contentBounds() const
{
    return getLocalBounds().reduced (8).withTrimmedTop (headerHeight + 2);
}

//==============================================================================
TabButton::TabButton (juce::String text)
    : juce::Button (text)
{
    setClickingTogglesState (true);
}

void TabButton::paintButton (juce::Graphics& g, bool isMouseOver, bool)
{
    auto r = getLocalBounds().toFloat();
    const bool on = getToggleState();

    if (on || isMouseOver)
    {
        g.setColour (theme.accent.withAlpha (on ? 0.14f : 0.07f));
        g.fillRoundedRectangle (r, 3.0f);
    }

    g.setColour (on ? theme.text : theme.dimText);
    g.setFont (labelFont (10.5f, 0.22f));
    g.drawText (getButtonText(), getLocalBounds(), juce::Justification::centred, false);

    if (on)
    {
        g.setColour (theme.accent);
        g.fillRect (r.getX() + 8.0f, r.getBottom() - 2.0f, r.getWidth() - 16.0f, 2.0f);
    }
}

//==============================================================================
WaveDisplay::WaveDisplay (WispProcessor& p, const char* shapeParamId, const char* waveFxParamId)
    : processor (p), shapeId (shapeParamId), fxId (waveFxParamId)
{
    startTimerHz (30);
}

void WaveDisplay::timerCallback()
{
    const auto* shapeValue = processor.apvts.getRawParameterValue (shapeId);
    const auto* fxValue = processor.apvts.getRawParameterValue (fxId);

    if (shapeValue == nullptr || fxValue == nullptr)
        return;

    const float shape = shapeValue->load();
    const int fx = (int) fxValue->load();

    if (std::abs (shape - lastShape) > 0.01f || fx != lastFx)
    {
        lastShape = shape;
        lastFx = fx;
        repaint();
    }
}

void WaveDisplay::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();

    if (area.isEmpty())
        return;

    const auto* shapeValue = processor.apvts.getRawParameterValue (shapeId);
    const auto* fxValue = processor.apvts.getRawParameterValue (fxId);

    if (shapeValue == nullptr || fxValue == nullptr)
        return;

    const float shape = shapeValue->load() * 0.01f;
    const float framePosition = shape * (float) (WavetableData::numFrames - 1);
    const int fx = (int) fxValue->load();
    const auto& table = processor.getWavetable();

    // Glossy dark glass panel, like the 3D display of a modern synth.
    juce::ColourGradient back (theme.background.brighter (0.06f), area.getX(), area.getY(),
                                theme.background.darker (0.35f), area.getX(), area.getBottom(), false);
    g.setGradientFill (back);
    g.fillRoundedRectangle (area, 4.0f);

    auto grid = area.reduced (10.0f, 8.0f);
    const float centreX = grid.getCentreX();

    // A faint floor of depth lines helps the eye read the depth.
    g.setColour (theme.accent.withAlpha (0.06f));

    for (int i = 1; i < 4; ++i)
    {
        const float y = grid.getY() + grid.getHeight() * (float) i / 5.0f;
        g.fillRect (grid.getX() + 16.0f, y, grid.getWidth() - 32.0f, 1.0f);
    }

    constexpr int slices = WavetableData::numFrames;
    constexpr int steps = 240;

    float cx[slices], cy[slices], halfW[slices], halfH[slices];

    // Far frames are smaller and sit higher, like a tilted stack.
    for (int i = 0; i < slices; ++i)
    {
        const float depth = (float) i / (float) (slices - 1);
        const float scale = 0.60f + 0.40f * depth;

        cx[i] = centreX;
        cy[i] = grid.getCentreY() - (1.0f - depth) * grid.getHeight() * 0.10f;
        halfW[i] = grid.getWidth() * 0.46f * (0.82f + 0.18f * depth);
        halfH[i] = grid.getHeight() * 0.34f * scale;
    }

    auto buildSlice = [&] (juce::Path& path, float frame, int index)
    {
        for (int i = 0; i <= steps; ++i)
        {
            const float phase = (float) i / (float) steps;
            const float value = applyDisplayFx (table.displaySample (frame, phase), fx);
            const float x = cx[index] - halfW[index] + phase * halfW[index] * 2.0f;
            const float y = cy[index] - value * halfH[index];

            if (i == 0)
                path.startNewSubPath (x, y);
            else
                path.lineTo (x, y);
        }
    };

    // Back frames first: soft glow, then a thin core line.
    for (int i = 0; i < slices; ++i)
    {
        juce::Path slice;
        buildSlice (slice, (float) i, i);

        const float depth = (float) i / (float) (slices - 1);

        g.setColour (theme.accent.withAlpha (0.08f + 0.14f * depth));
        g.strokePath (slice, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));
        g.setColour (theme.accent.withAlpha (0.28f + 0.42f * depth));
        g.strokePath (slice, juce::PathStrokeType (1.0f + 0.5f * depth,
                                                   juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));
    }

    // Thin lines between frames turn the stack into a wire surface.
    g.setColour (theme.accent.withAlpha (0.09f));

    for (int i = 0; i < slices - 1; ++i)
    {
        for (int k = 1; k < 16; ++k)
        {
            const float phase = (float) k / 16.0f;
            const float a = applyDisplayFx (table.displaySample ((float) i, phase), fx);
            const float b = applyDisplayFx (table.displaySample ((float) i + 1, phase), fx);

            g.drawLine (cx[i] - halfW[i] + phase * halfW[i] * 2.0f, cy[i] - a * halfH[i],
                        cx[i + 1] - halfW[i + 1] + phase * halfW[i + 1] * 2.0f,
                        cy[i + 1] - b * halfH[i + 1], 1.0f);
        }
    }

    // The frame under the Shape knob, bright and in front.
    const float frontY = grid.getCentreY();
    const float frontHalfW = grid.getWidth() * 0.46f;
    const float frontHalfH = grid.getHeight() * 0.34f;

    juce::Path current;
    cx[slices - 1] = centreX;
    cy[slices - 1] = frontY;
    halfW[slices - 1] = frontHalfW;
    halfH[slices - 1] = frontHalfH;

    for (int i = 0; i <= steps; ++i)
    {
        const float phase = (float) i / (float) steps;
        const float value = applyDisplayFx (table.displaySample (framePosition, phase), fx);
        const float x = centreX - frontHalfW + phase * frontHalfW * 2.0f;
        const float y = frontY - value * frontHalfH;

        if (i == 0)
            current.startNewSubPath (x, y);
        else
            current.lineTo (x, y);
    }

    juce::Path filled (current);
    filled.lineTo (centreX + frontHalfW, frontY);
    filled.lineTo (centreX - frontHalfW, frontY);
    filled.closeSubPath();

    juce::ColourGradient fill (theme.accent.withAlpha (0.22f), 0.0f, frontY - frontHalfH,
                               theme.accent.withAlpha (0.0f), 0.0f, frontY + frontHalfH, false);
    g.setGradientFill (fill);
    g.fillPath (filled);

    g.setColour (theme.accent.withAlpha (0.20f));
    g.strokePath (current, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));
    g.setColour (theme.accent2);
    g.strokePath (current, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));

    // Soft gloss on the glass, then the frame.
    juce::ColourGradient gloss (juce::Colours::white.withAlpha (0.05f), area.getX(), area.getY(),
                                 juce::Colours::transparentWhite, area.getX(), area.getCentreY(), false);
    g.setGradientFill (gloss);
    g.fillRoundedRectangle (area, 4.0f);

    g.setColour (theme.border);
    g.drawRoundedRectangle (area.reduced (0.5f), 4.0f, 1.0f);

    const auto percent = juce::roundToInt (framePosition / (float) (WavetableData::numFrames - 1) * 100.0f);
    g.setColour (theme.dimText);
    g.setFont (labelFont (8.5f, 0.10f, false));
    g.drawText ("WT POS  " + juce::String (percent) + " %",
                getLocalBounds().reduced (10, 2).removeFromBottom (13),
                juce::Justification::centredLeft, false);
}

//==============================================================================
FilterDisplay::FilterDisplay (WispProcessor& p)
    : processor (p)
{
    startTimerHz (20);
}

void FilterDisplay::timerCallback()
{
    const auto* cutoffValue = processor.apvts.getRawParameterValue ("cutoff");
    const auto* resonanceValue = processor.apvts.getRawParameterValue ("resonance");

    if (cutoffValue == nullptr || resonanceValue == nullptr)
        return;

    const float cutoff = cutoffValue->load();
    const float resonance = resonanceValue->load();

    if (std::abs (cutoff - lastCutoff) > 0.5f || std::abs (resonance - lastResonance) > 0.05f)
    {
        lastCutoff = cutoff;
        lastResonance = resonance;
        repaint();
    }
}

void FilterDisplay::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();

    if (area.isEmpty())
        return;

    g.setColour (theme.background.brighter (0.035f));
    g.fillRoundedRectangle (area, 4.0f);
    g.setColour (theme.border);
    g.drawRoundedRectangle (area.reduced (0.5f), 4.0f, 1.0f);

    auto grid = area.reduced (8.0f, 8.0f);

    g.setColour (theme.border.withAlpha (0.5f));

    for (int i = 1; i < 8; ++i)
    {
        const float x = grid.getX() + grid.getWidth() * (float) i / 8.0f;
        g.fillRect (x, grid.getY(), 1.0f, grid.getHeight());
    }

    for (int i = 1; i < 4; ++i)
    {
        const float y = grid.getY() + grid.getHeight() * (float) i / 4.0f;
        g.fillRect (grid.getX(), y, grid.getWidth(), 1.0f);
    }

    const auto* cutoffValue = processor.apvts.getRawParameterValue ("cutoff");
    const auto* resonanceValue = processor.apvts.getRawParameterValue ("resonance");

    if (cutoffValue == nullptr || resonanceValue == nullptr)
        return;

    const float cutoff = juce::jlimit (20.0f, 18000.0f, cutoffValue->load());
    const float resonance = resonanceValue->load() * 0.01f;
    const double q = 0.6 + resonance * 11.0;

    juce::Path curve;
    constexpr int steps = 200;

    for (int i = 0; i <= steps; ++i)
    {
        const float t = (float) i / (float) steps;
        const double frequency = 20.0 * std::pow (1000.0, (double) t);
        const double decibels = lowPassDecibels (frequency, cutoff, q);
        const double level = juce::jlimit (0.0, 1.0, (decibels + 42.0) / 60.0);

        const float x = grid.getX() + t * grid.getWidth();
        const float y = grid.getBottom() - (float) level * grid.getHeight();

        if (i == 0)
            curve.startNewSubPath (x, y);
        else
            curve.lineTo (x, y);
    }

    juce::Path filled (curve);
    filled.lineTo (grid.getRight(), grid.getBottom());
    filled.lineTo (grid.getX(), grid.getBottom());
    filled.closeSubPath();

    juce::ColourGradient fill (theme.accent.withAlpha (0.18f), 0.0f, grid.getY(),
                               theme.accent.withAlpha (0.0f), 0.0f, grid.getBottom(), false);
    g.setGradientFill (fill);
    g.fillPath (filled);

    g.setColour (theme.accent);
    g.strokePath (curve, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));
}

//==============================================================================
WispEditor::WispEditor (WispProcessor& p)
    : AudioProcessorEditor (&p),
      processor (p),
      waveA (p, "a_shape", "a_wavefx"),
      waveB (p, "b_shape", "b_wavefx"),
      filterDisplay (p),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    themes[0] = makeTheme ("Spring", 0xff0f1410, 0xff171f16, 0xff1e281c, 0xff2c3a28,
                           0xffe8efe2, 0xff8fa085, 0xffa8d08d, 0xffd8e9c0, 0xff1c2419, 0xff3a4a33);
    themes[1] = makeTheme ("Summer", 0xff0c120e, 0xff121b15, 0xff18251c, 0xff26382a,
                           0xffe9f0e7, 0xff8aa08f, 0xffe8c15a, 0xff7fbf8a, 0xff16211a, 0xff33472f);
    themes[2] = makeTheme ("Autumn", 0xff140f0b, 0xff1e1611, 0xff271c14, 0xff3a2a1e,
                           0xfff0e6da, 0xffa08066, 0xffe08a3c, 0xffc96b3b, 0xff231a13, 0xff4a3524);
    themes[3] = makeTheme ("Winter", 0xff0b1014, 0xff121920, 0xff18222b, 0xff263540,
                           0xffe4edf2, 0xff8298a6, 0xff9fd3e8, 0xff6f9fbb, 0xff131d25, 0xff2f4453);

    themeIndex = juce::jlimit (0, numThemes - 1, (int) processor.apvts.state.getProperty ("theme", 0));
    currentTheme = themes[themeIndex];

    setLookAndFeel (&lookAndFeel);

    // ---- Top bar -----------------------------------------------------------
    brand.setText ("WISP", juce::dontSendNotification);
    brand.setFont (labelFont (21.0f, 0.34f));
    brand.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (brand);

    seasonLabel.setText ("SEASON", juce::dontSendNotification);
    seasonLabel.setFont (labelFont (8.5f, 0.16f, false));
    seasonLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (seasonLabel);

    oscTab.setRadioGroupId (400);
    mixTab.setRadioGroupId (400);
    oscTab.onClick = [this] { showPage (Page::osc); };
    mixTab.onClick = [this] { showPage (Page::mix); };
    addAndMakeVisible (oscTab);
    addAndMakeVisible (mixTab);

    themeBox.addItem ("Spring", 1);
    themeBox.addItem ("Summer", 2);
    themeBox.addItem ("Autumn", 3);
    themeBox.addItem ("Winter", 4);
    themeBox.setSelectedId (themeIndex + 1, juce::dontSendNotification);
    themeBox.onChange = [this]
    {
        const int index = themeBox.getSelectedId() - 1;

        if (index >= 0)
            setThemeIndex (index, true);
    };
    addAndMakeVisible (themeBox);

    // ---- Pages -------------------------------------------------------------
    addAndMakeVisible (oscPage);
    addAndMakeVisible (mixPage);

    for (auto* panel : { &oscAPanel, &oscBPanel, &filterPanel, &ampPanel,
                         &filterEnvPanel, &unisonPanel, &outPanel })
        oscPage.addAndMakeVisible (*panel);

    for (auto* panel : { &gateCard, &filterCard, &phaserCard, &chorusCard,
                         &distCard, &eqCard, &compCard, &delayCard, &reverbCard })
        mixPage.addAndMakeVisible (*panel);

    oscPage.addAndMakeVisible (waveA);
    oscPage.addAndMakeVisible (waveB);
    oscPage.addAndMakeVisible (filterDisplay);

    // ---- Wave FX menus -----------------------------------------------------
    waveFxLabelA.setText ("WAVE FX", juce::dontSendNotification);
    waveFxLabelB.setText ("WAVE FX", juce::dontSendNotification);
    waveFxLabelA.setFont (labelFont (8.0f, 0.14f, false));
    waveFxLabelB.setFont (labelFont (8.0f, 0.14f, false));
    oscPage.addAndMakeVisible (waveFxLabelA);
    oscPage.addAndMakeVisible (waveFxLabelB);

    oscPage.addAndMakeVisible (waveFxA);
    oscPage.addAndMakeVisible (waveFxB);

    const juce::StringArray waveFxChoices { "Clean", "Soft Clip", "Fold", "Asym", "Crush" };

    for (int i = 0; i < waveFxChoices.size(); ++i)
    {
        waveFxA.addItem (waveFxChoices[i], i + 1);
        waveFxB.addItem (waveFxChoices[i], i + 1);
    }

    waveFxAAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        processor.apvts, "a_wavefx", waveFxA);
    waveFxBAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        processor.apvts, "b_wavefx", waveFxB);

    // ---- Mix effect modes --------------------------------------------------
    mixPage.addAndMakeVisible (filterModeBox);
    mixPage.addAndMakeVisible (distModeBox);

    const juce::StringArray filterModeChoices { "LP12", "LP24", "HP12", "HP24", "BP12", "BP24",
                                               "Notch12", "Notch24", "Peak12", "Peak24",
                                               "AllPass12", "AllPass24" };

    for (int i = 0; i < filterModeChoices.size(); ++i)
        filterModeBox.addItem (filterModeChoices[i], i + 1);

    const juce::StringArray distModeChoices { "Soft", "Hard", "Fold", "Asym", "Crush", "Downsample" };

    for (int i = 0; i < distModeChoices.size(); ++i)
        distModeBox.addItem (distModeChoices[i], i + 1);

    filterModeAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        processor.apvts, "fxfilter_mode", filterModeBox);
    distModeAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        processor.apvts, "dist_mode", distModeBox);

    multiBandButton.setTooltip ("Split the compressor into three bands");
    mixPage.addAndMakeVisible (multiBandButton);

    multiBandAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processor.apvts, "comp_multi", multiBandButton);

    // ---- Knobs -------------------------------------------------------------
    for (int i = 0; i < numKnobs; ++i)
    {
        auto& page = (i < 25) ? oscPage : mixPage;
        setupKnob (i, page);
    }

    // ---- Keyboard ----------------------------------------------------------
    keyboard.setAvailableRange (24, 108);
    keyboard.setScrollButtonsVisible (false);
    addAndMakeVisible (keyboard);

    applyTheme (currentTheme);
    showPage (Page::osc);

    setSize (1040, 720);
    setResizable (true, true);
    setResizeLimits (900, 620, 1500, 950);
}

WispEditor::~WispEditor()
{
    setLookAndFeel (nullptr);
}

//==============================================================================
void WispEditor::setupKnob (int index, juce::Component& parent)
{
    auto& knob = knobs[index];

    knob.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    knob.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 12);
    parent.addAndMakeVisible (knob.slider);

    knob.label.setText (knobNames[index], juce::dontSendNotification);
    knob.label.setFont (labelFont (9.0f, 0.12f));
    knob.label.setJustificationType (juce::Justification::centred);
    parent.addAndMakeVisible (knob.label);

    knob.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        processor.apvts, knobIds[index], knob.slider);

    if (auto* parameter = processor.apvts.getParameter (knobIds[index]))
        knob.slider.setDoubleClickReturnValue (true,
                                               parameter->convertFrom0to1 (parameter->getDefaultValue()));
}

//==============================================================================
void WispEditor::paint (juce::Graphics& g)
{
    const auto& theme = currentTheme;

    g.fillAll (theme.background);

    // Soft glow, like sun through leaves.
    juce::ColourGradient glow (theme.accent.withAlpha (0.10f),
                                (float) getWidth() * 0.78f, 70.0f,
                                theme.accent.withAlpha (0.0f),
                                (float) getWidth() * 0.78f, 470.0f, true);
    g.setGradientFill (glow);
    g.fillAll();

    paintHills (g, hillsArea, theme);

    if (! keyboardFrame.isEmpty())
    {
        g.setColour (theme.panel);
        g.fillRoundedRectangle (keyboardFrame.toFloat(), 4.0f);
        g.setColour (theme.border);
        g.drawRoundedRectangle (keyboardFrame.toFloat().reduced (0.5f), 4.0f, 1.0f);
    }

    auto header = getLocalBounds().removeFromTop (60).toFloat();
    g.setGradientFill (juce::ColourGradient (theme.panelHeader, 0.0f, 0.0f,
                                              theme.background, 0.0f, 60.0f, false));
    g.fillRect (header);

    g.setColour (theme.border);
    g.fillRect (0, 59, getWidth(), 1);

    g.setColour (theme.accent);
    g.fillRect (14, 22, 3, 16);
}

//==============================================================================
void WispEditor::placeKnobRow (juce::Rectangle<int> area, int firstKnob, int count, int knobSize)
{
    if (count <= 0 || area.getWidth() <= 0 || area.getHeight() <= 0)
        return;

    const int blockHeight = knobSize + 25;
    auto block = area.withSizeKeepingCentre (area.getWidth(),
                                             juce::jmin (area.getHeight(), blockHeight));
    const int cellWidth = block.getWidth() / count;

    for (int i = 0; i < count; ++i)
    {
        auto cell = (i == count - 1) ? block : block.removeFromLeft (cellWidth);
        auto& knob = knobs[firstKnob + i];

        knob.label.setBounds (cell.removeFromTop (12));

        const int size = juce::jmin (knobSize, cell.getWidth() - 2, cell.getHeight() - 13);
        knob.slider.setBounds (cell.withSizeKeepingCentre (size,
                                                          juce::jmin (cell.getHeight(), size + 13)));
    }
}

void WispEditor::layoutOscPage (juce::Rectangle<int> area)
{
    if (area.isEmpty())
        return;

    const int gap = 10;

    auto top = area.removeFromTop (juce::roundToInt ((float) area.getHeight() * 0.545f));
    auto leftHalf = top.removeFromLeft ((top.getWidth() - gap) / 2);
    top.removeFromLeft (gap);
    oscAPanel.setBounds (leftHalf);
    oscBPanel.setBounds (top);

    area.removeFromTop (gap);
    auto bottom = area;

    const int width = bottom.getWidth();
    const int filterWidth = juce::roundToInt ((float) width * 0.235f);
    const int ampWidth    = juce::roundToInt ((float) width * 0.235f);
    const int fenvWidth   = juce::roundToInt ((float) width * 0.235f);
    const int uniWidth    = juce::roundToInt ((float) width * 0.145f);

    filterPanel.setBounds (bottom.removeFromLeft (filterWidth));
    bottom.removeFromLeft (gap);
    ampPanel.setBounds (bottom.removeFromLeft (ampWidth));
    bottom.removeFromLeft (gap);
    filterEnvPanel.setBounds (bottom.removeFromLeft (fenvWidth));
    bottom.removeFromLeft (gap);
    unisonPanel.setBounds (bottom.removeFromLeft (uniWidth));
    bottom.removeFromLeft (gap);
    outPanel.setBounds (bottom);

    {
        auto content = oscAPanel.getBounds().withTrimmedTop (26).reduced (10);
        auto knobZone = content.removeFromBottom (86);
        auto comboRow = content.removeFromBottom (24);

        waveA.setBounds (content.reduced (0, 2));
        waveFxLabelA.setBounds (comboRow.removeFromLeft (56).reduced (0, 4));
        waveFxA.setBounds (comboRow.removeFromLeft (140).reduced (0, 2));
        placeKnobRow (knobZone, 0, 5, 50);
    }

    {
        auto content = oscBPanel.getBounds().withTrimmedTop (26).reduced (10);
        auto knobZone = content.removeFromBottom (86);
        auto comboRow = content.removeFromBottom (24);

        waveB.setBounds (content.reduced (0, 2));
        waveFxLabelB.setBounds (comboRow.removeFromLeft (56).reduced (0, 4));
        waveFxB.setBounds (comboRow.removeFromLeft (140).reduced (0, 2));
        placeKnobRow (knobZone, 5, 5, 50);
    }

    {
        auto content = filterPanel.contentBounds().translated (filterPanel.getX(), filterPanel.getY());
        auto knobZone = content.removeFromBottom (92);

        filterDisplay.setBounds (content.reduced (2, 2));
        placeKnobRow (knobZone, 10, 3, 46);
    }

    {
        auto content = ampPanel.contentBounds().translated (ampPanel.getX(), ampPanel.getY());
        placeKnobRow (content, 13, 4, 42);
    }

    {
        auto content = filterEnvPanel.contentBounds().translated (filterEnvPanel.getX(), filterEnvPanel.getY());
        placeKnobRow (content, 17, 4, 42);
    }

    {
        auto content = unisonPanel.contentBounds().translated (unisonPanel.getX(), unisonPanel.getY());
        placeKnobRow (content, 21, 3, 36);
    }

    {
        auto content = outPanel.contentBounds().translated (outPanel.getX(), outPanel.getY());
        placeKnobRow (content, 24, 1, 46);
    }
}

void WispEditor::layoutMixPage (juce::Rectangle<int> area)
{
    if (area.isEmpty())
        return;

    const int gap = 10;
    const int cardWidth = (area.getWidth() - 2 * gap) / 3;
    const int cardHeight = (area.getHeight() - 2 * gap) / 3;

    SectionPanel* cards[9] = { &gateCard, &filterCard, &phaserCard,
                               &chorusCard, &distCard, &eqCard,
                               &compCard, &delayCard, &reverbCard };

    for (int i = 0; i < 9; ++i)
    {
        const int row = i / 3;
        const int column = i % 3;

        cards[i]->setBounds (area.getX() + column * (cardWidth + gap),
                             area.getY() + row * (cardHeight + gap),
                             cardWidth, cardHeight);
    }

    auto placeCard = [this] (SectionPanel& card, int firstKnob, juce::Component* headerControl)
    {
        auto content = card.contentBounds().translated (card.getX(), card.getY());
        placeKnobRow (content, firstKnob, 3, 46);

        if (headerControl != nullptr)
            headerControl->setBounds (card.getX() + card.getWidth() - 120,
                                      card.getY() + 3, 112, 18);
    };

    placeCard (gateCard, 25, nullptr);
    placeCard (filterCard, 28, &filterModeBox);
    placeCard (phaserCard, 31, nullptr);
    placeCard (chorusCard, 34, nullptr);
    placeCard (distCard, 37, &distModeBox);
    placeCard (eqCard, 40, nullptr);
    placeCard (compCard, 43, &multiBandButton);
    placeCard (delayCard, 46, nullptr);
    placeCard (reverbCard, 49, nullptr);
}

void WispEditor::resized()
{
    auto area = getLocalBounds();

    auto header = area.removeFromTop (60);
    juce::ignoreUnused (header);

    constexpr int comboWidth = 132;
    themeBox.setBounds (getWidth() - 16 - comboWidth, 18, comboWidth, 24);
    seasonLabel.setBounds (themeBox.getX() - 64, 18, 56, 24);

    brand.setBounds (28, 6, 220, 48);
    oscTab.setBounds (250, 16, 76, 28);
    mixTab.setBounds (332, 16, 76, 28);

    area.reduce (12, 12);

    const int keyboardHeight = juce::jlimit (64, 90, juce::roundToInt ((float) getHeight() * 0.105f));
    auto keys = area.removeFromBottom (keyboardHeight);
    keyboardFrame = keys;
    keyboard.setBounds (keys.reduced (4));
    keyboard.setKeyWidth (juce::jmax (9.0f, (float) (keys.getWidth() - 10) / 51.0f));
    area.removeFromBottom (10);

    hillsArea = area;
    oscPage.setBounds (area);
    mixPage.setBounds (area);

    const auto pageArea = juce::Rectangle<int> (0, 0, area.getWidth(), area.getHeight());
    layoutOscPage (pageArea);
    layoutMixPage (pageArea);
}

//==============================================================================
void WispEditor::showPage (Page page)
{
    currentPage = page;
    oscPage.setVisible (page == Page::osc);
    mixPage.setVisible (page == Page::mix);
    oscTab.setToggleState (page == Page::osc, juce::dontSendNotification);
    mixTab.setToggleState (page == Page::mix, juce::dontSendNotification);
    repaint();
}

void WispEditor::setThemeIndex (int index, bool animate)
{
    index = juce::jlimit (0, numThemes - 1, index);
    themeBox.setSelectedId (index + 1, juce::dontSendNotification);

    if (index == themeIndex && ! themeAnimating)
        return;

    processor.apvts.state.setProperty ("theme", index, nullptr);

    if (! animate)
    {
        themeIndex = index;
        themeAnimating = false;
        stopTimer();
        applyTheme (themes[index]);
        return;
    }

    fromTheme = currentTheme;
    toTheme = themes[index];
    themeIndex = index;
    themeProgress = 0.0f;
    themeAnimating = true;
    startTimerHz (60);
}

void WispEditor::timerCallback()
{
    if (! themeAnimating)
    {
        stopTimer();
        return;
    }

    themeProgress = juce::jmin (1.0f, themeProgress + 1.0f / 27.0f);
    applyTheme (mixThemes (fromTheme, toTheme, themeProgress));

    if (themeProgress >= 1.0f)
    {
        themeAnimating = false;
        stopTimer();
    }
}

void WispEditor::applyTheme (const Theme& theme)
{
    currentTheme = theme;
    lookAndFeel.setTheme (theme, themeIndex);

    for (auto* panel : { &oscAPanel, &oscBPanel, &filterPanel, &ampPanel,
                         &filterEnvPanel, &unisonPanel, &outPanel,
                         &gateCard, &filterCard, &phaserCard, &chorusCard, &distCard,
                         &eqCard, &compCard, &delayCard, &reverbCard })
        panel->setTheme (theme);

    waveA.setTheme (theme);
    waveB.setTheme (theme);
    filterDisplay.setTheme (theme);

    oscTab.setTheme (theme);
    mixTab.setTheme (theme);

    brand.setColour (juce::Label::textColourId, theme.text);
    seasonLabel.setColour (juce::Label::textColourId, theme.dimText);
    waveFxLabelA.setColour (juce::Label::textColourId, theme.dimText);
    waveFxLabelB.setColour (juce::Label::textColourId, theme.dimText);

    auto styleCombo = [&theme] (juce::ComboBox& box)
    {
        box.setColour (juce::ComboBox::backgroundColourId, theme.panelHeader);
        box.setColour (juce::ComboBox::textColourId, theme.text);
        box.setColour (juce::ComboBox::outlineColourId, theme.border);
        box.setColour (juce::ComboBox::arrowColourId, theme.accent);
        box.setColour (juce::ComboBox::focusedOutlineColourId, theme.accent);
        box.repaint();
    };

    styleCombo (themeBox);
    styleCombo (waveFxA);
    styleCombo (waveFxB);
    styleCombo (filterModeBox);
    styleCombo (distModeBox);

    multiBandButton.setColour (juce::ToggleButton::textColourId, theme.dimText);
    multiBandButton.setColour (juce::ToggleButton::tickColourId, theme.accent);
    multiBandButton.setColour (juce::ToggleButton::tickDisabledColourId, theme.border);
    multiBandButton.repaint();

    keyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId,
                        juce::Colour (0xffe4e4d8).interpolatedWith (theme.accent, 0.18f));
    keyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId, theme.background.darker (0.2f));
    keyboard.setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, theme.background);
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, theme.accent.withAlpha (0.55f));
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, theme.accent.withAlpha (0.18f));
    keyboard.setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colour (0x50000000));
    keyboard.repaint();

    for (auto& knob : knobs)
    {
        knob.label.setColour (juce::Label::textColourId, theme.dimText);
        knob.slider.setColour (juce::Slider::textBoxTextColourId, theme.dimText);
        knob.slider.setColour (juce::Slider::rotarySliderFillColourId, theme.accent);
        knob.label.repaint();
        knob.slider.repaint();
    }

    repaint();
}
