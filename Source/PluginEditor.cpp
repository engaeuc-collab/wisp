#include "PluginEditor.h"
#include "PluginProcessor.h"

#include <cmath>
#include <complex>

namespace
{
    const char* knobIds[] = {
        "a_shape", "a_level", "a_pan", "a_oct", "a_fine", "a_fm",
        "b_shape", "b_level", "b_pan", "b_oct", "b_fine", "b_fm",
        "c_shape", "c_level", "c_pan", "c_oct", "c_fine",
        "cutoff", "resonance", "filterAmount", "filter_drive", "filter_key",
        "attack", "decay", "sustain", "release",
        "lfo_rate",
        "unison", "detune", "spread",
        "sub_level", "noise_level", "glide", "volume",
        "arp_octaves", "arp_gate", "arp_swing",
        "gate_thresh", "gate_smooth", "gate_mix",
        "fxfilter_cutoff", "fxfilter_reso", "fxfilter_mix",
        "phaser_rate", "phaser_depth", "phaser_mix",
        "chorus_rate", "chorus_depth", "chorus_mix",
        "dist_drive", "dist_tone", "dist_mix",
        "eq_low", "eq_mid", "eq_high",
        "comp_thresh", "comp_ratio", "comp_mix",
        "delay_time", "delay_feedback", "delay_mix",
        "reverb_size", "reverb_damp", "reverb_mix",
        "flanger_rate", "flanger_depth", "flanger_mix",
        "crush_bits", "crush_rate", "crush_mix",
        "hyper_width", "hyper_rate", "hyper_mix"
    };

    const char* knobNames[] = {
        "SHAPE", "LEVEL", "PAN", "OCT", "FINE", "FM",
        "SHAPE", "LEVEL", "PAN", "OCT", "FINE", "FM",
        "SHAPE", "LEVEL", "PAN", "OCT", "FINE",
        "CUTOFF", "RESO", "LFO AMT", "DRIVE", "KEY",
        "ATTACK", "DECAY", "SUSTAIN", "RELEASE",
        "RATE",
        "UNISON", "DETUNE", "SPREAD",
        "SUB", "NOISE", "GLIDE", "VOLUME",
        "OCTAVES", "GATE", "SWING",
        "THRESH", "SMOOTH", "MIX",
        "CUTOFF", "RESO", "MIX",
        "RATE", "DEPTH", "MIX",
        "RATE", "DEPTH", "MIX",
        "DRIVE", "TONE", "MIX",
        "LOW", "MID", "HIGH",
        "THRESH", "RATIO", "MIX",
        "TIME", "FEEDBACK", "MIX",
        "SIZE", "DAMP", "MIX",
        "RATE", "DEPTH", "MIX",
        "BITS", "RATE", "MIX",
        "WIDTH", "RATE", "MIX"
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

    /** Approximate dB response of one voice filter shape. */
    double filterResponseDb (double frequency, double cutoff, double q,
                            double resonance01, int mode)
    {
        const double hz = juce::jmax (20.0, cutoff);
        const double w = frequency / hz;
        const double w2 = w * w;
        const double denom = juce::jmax (1.0e-5,
                                         std::sqrt ((1.0 - w2) * (1.0 - w2)
                                                    + (w / q) * (w / q)));

        double magnitude = 1.0;

        switch (mode)
        {
            case 0: magnitude = 1.0 / denom; break;                            // low pass
            case 1: magnitude = (w / q) / denom; break;                        // band pass
            case 3: magnitude = w2 / denom; break;                             // high pass
            case 4: magnitude = (w2 / denom) * (std::abs (1.0 - w2) / denom); break;
            case 5: magnitude = std::abs (1.0 - w2) / denom; break;            // band notch

            default:                                                           // comb
            {
                const double feedback = 0.25 + juce::jlimit (0.0, 1.0, resonance01) * 0.65;
                const double theta = juce::MathConstants<double>::twoPi * frequency / hz;
                const double re = 1.0 - feedback * std::cos (theta);
                const double im = feedback * std::sin (theta);
                magnitude = (1.0 / std::sqrt (re * re + im * im)) / (1.0 + feedback * 0.8);
                break;
            }
        }

        return 20.0 * std::log10 (juce::jmax (1.0e-6, magnitude));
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
        g.drawText (tag.toUpperCase(), headerArea.withTrimmedRight (38),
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
PowerButton::PowerButton()
    : juce::Button ("On / Off")
{
    setClickingTogglesState (true);
    setTooltip ("Switch this section on or off");
}

void PowerButton::paintButton (juce::Graphics& g, bool isMouseOver, bool)
{
    auto bounds = getLocalBounds().toFloat().reduced (1.0f);
    const float size = juce::jmin (bounds.getWidth(), bounds.getHeight());
    auto circle = bounds.withSizeKeepingCentre (size, size);
    const bool on = getToggleState();

    g.setColour (on ? theme.accent.withAlpha (0.18f) : theme.panelHeader);
    g.fillEllipse (circle);

    g.setColour (on ? theme.accent : theme.knobRim);
    g.drawEllipse (circle.reduced (0.5f), 1.2f);

    const float radius = size * 0.27f;
    const auto centre = circle.getCentre();

    juce::Path ring;
    ring.addCentredArc (centre.x, centre.y, radius, radius, 0.0f,
                        0.25f * juce::MathConstants<float>::pi,
                        1.75f * juce::MathConstants<float>::pi, true);

    g.setColour (isMouseOver ? theme.accent2 : (on ? theme.accent : theme.knobRim));
    g.strokePath (ring, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved,
                                              juce::PathStrokeType::rounded));
    g.fillRect (centre.x - 0.7f, centre.y - radius - 1.5f, 1.4f, radius + 1.5f);
}

//==============================================================================
CloseButton::CloseButton()
    : juce::Button ("Remove")
{
    setTooltip ("Remove this effect");
}

void CloseButton::paintButton (juce::Graphics& g, bool isMouseOver, bool)
{
    auto area = getLocalBounds().toFloat().reduced (5.0f);
    g.setColour (isMouseOver ? theme.accent2 : theme.dimText.withAlpha (0.7f));
    g.drawLine (area.getX(), area.getY(), area.getRight(), area.getBottom(), 1.3f);
    g.drawLine (area.getRight(), area.getY(), area.getX(), area.getBottom(), 1.3f);
}

//==============================================================================
AddEffectButton::AddEffectButton()
    : juce::Button ("Add effect")
{
    setTooltip ("Add an effect to the chain");
}

void AddEffectButton::paintButton (juce::Graphics& g, bool isMouseOver, bool)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);

    g.setColour (isMouseOver ? theme.panelHeader.brighter (0.08f) : theme.panelHeader);
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (theme.border);
    g.drawRoundedRectangle (r, 3.0f, 1.0f);

    g.setColour (theme.accent);
    g.setFont (labelFont (10.5f, 0.14f));
    g.drawText ("+  ADD FX", getLocalBounds().withTrimmedLeft (9).withTrimmedRight (24),
                juce::Justification::centredLeft, false);

    const float cx = (float) getWidth() - 13.0f;
    const float cy = (float) getHeight() * 0.5f;

    juce::Path arrow;
    arrow.startNewSubPath (cx - 4.0f, cy - 2.0f);
    arrow.lineTo (cx, cy + 2.0f);
    arrow.lineTo (cx + 4.0f, cy - 2.0f);
    g.setColour (theme.text);
    g.strokePath (arrow, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));
}

//==============================================================================
EffectRow::EffectRow (int rowIndex, int effectType, const juce::String& name)
    : index (rowIndex), type (effectType), effectName (name)
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);

    addAndMakeVisible (bypassButton);
    addAndMakeVisible (removeButton);

    removeButton.onClick = [this]
    {
        if (onRemove != nullptr)
            onRemove (index);
    };
}

void EffectRow::resized()
{
    auto r = getLocalBounds().reduced (4, 0);
    removeButton.setBounds (r.removeFromRight (22).withSizeKeepingCentre (22, 22));
    bypassButton.setBounds (r.removeFromRight (22).withSizeKeepingCentre (20, 20));
}

void EffectRow::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool hover = isMouseOver (true);

    auto background = selected ? theme.accent.withAlpha (0.16f) : theme.panelHeader;

    if (hover && ! selected)
        background = theme.panelHeader.brighter (0.06f);

    g.setColour (background);
    g.fillRoundedRectangle (r, 3.0f);

    g.setColour (dragging ? theme.accent
                          : (selected ? theme.accent.withAlpha (0.75f)
                                      : theme.border.withAlpha (0.8f)));
    g.drawRoundedRectangle (r, 3.0f, dragging ? 1.6f : 1.0f);

    if (selected)
    {
        g.setColour (theme.accent);
        g.fillRoundedRectangle (r.withWidth (3.0f), 1.5f);
    }

    // Two grip marks show that the row can be dragged.
    g.setColour (theme.dimText.withAlpha (0.55f));

    for (int i = 0; i < 2; ++i)
        g.fillRect (r.getX() + 7.0f, r.getCentreY() - 4.0f + (float) i * 5.0f, 5.0f, 1.0f);

    g.setColour (selected ? theme.text : theme.text.withAlpha (0.86f));
    g.setFont (labelFont (10.5f, 0.08f, false));
    g.drawText (effectName,
                getLocalBounds().withTrimmedLeft (18).withTrimmedRight (50),
                juce::Justification::centredLeft, false);
}

void EffectRow::mouseDown (const juce::MouseEvent&)
{
    dragStartY = (float) getScreenY();
    dragMoved = false;

    if (onSelect != nullptr)
        onSelect (index);
}

void EffectRow::mouseDrag (const juce::MouseEvent& event)
{
    if (! dragMoved && event.getDistanceFromDragStart() < 4)
        return;

    dragMoved = true;
    setDragging (true);

    if (onDragTo != nullptr)
        onDragTo (index, (float) event.getScreenY());
}

void EffectRow::mouseUp (const juce::MouseEvent&)
{
    if (dragMoved && onDrop != nullptr)
        onDrop (index);
    else
        setDragging (false);
}

void EffectRow::setTheme (const Theme& newTheme)
{
    theme = newTheme;
    bypassButton.setTheme (theme);
    removeButton.setTheme (theme);
    repaint();
}

void EffectRow::setSelected (bool isSelected)
{
    if (selected == isSelected)
        return;

    selected = isSelected;
    repaint();
}

void EffectRow::setDragging (bool isDragging)
{
    if (dragging == isDragging)
        return;

    dragging = isDragging;
    repaint();
}

//==============================================================================
void DropMarker::paint (juce::Graphics& g)
{
    g.setColour (colour);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 1.5f);
}

//==============================================================================
void FxChrome::setTheme (const Theme& newTheme)
{
    theme = newTheme;
    repaint();
}

void FxChrome::setFrames (juce::Rectangle<int> rackFrame, juce::Rectangle<int> detailFrame)
{
    rack = rackFrame;
    detail = detailFrame;
    repaint();
}

void FxChrome::setTitle (juce::String newTitle)
{
    title = std::move (newTitle);
    repaint();
}

void FxChrome::paint (juce::Graphics& g)
{
    if (! rack.isEmpty())
    {
        auto r = rack.toFloat().reduced (0.5f);
        g.setColour (theme.panel);
        g.fillRoundedRectangle (r, 4.0f);

        juce::Path header;
        header.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(),
                                    (float) rackHeaderHeight, 4.0f, 4.0f, true, true, false, false);
        g.setColour (theme.panelHeader);
        g.fillPath (header);

        g.setColour (theme.border);
        g.drawRoundedRectangle (r, 4.0f, 1.0f);
    }

    if (detail.isEmpty())
        return;

    auto d = detail.toFloat().reduced (0.5f);
    g.setColour (theme.panel);
    g.fillRoundedRectangle (d, 4.0f);

    juce::Path header;
    header.addRoundedRectangle (d.getX(), d.getY(), d.getWidth(),
                                (float) detailHeaderHeight, 4.0f, 4.0f, true, true, false, false);
    g.setColour (theme.panelHeader);
    g.fillPath (header);

    g.setColour (theme.border);
    g.drawRoundedRectangle (d, 4.0f, 1.0f);

    g.setColour (theme.accent);
    g.fillRect (d.getX() + 10.0f, d.getY() + 9.0f, 3.0f, (float) detailHeaderHeight - 18.0f);

    if (title.isNotEmpty())
    {
        g.setColour (theme.text);
        g.setFont (labelFont (12.5f, 0.16f));
        g.drawText (title.toUpperCase(),
                    detail.withHeight (detailHeaderHeight).withTrimmedLeft (22).withTrimmedRight (190),
                    juce::Justification::centredLeft, false);
    }
    else
    {
        g.setColour (theme.dimText.withAlpha (0.8f));
        g.setFont (labelFont (10.0f, 0.10f, false));
        g.drawText ("ADD AN EFFECT WITH THE + BUTTON", detail,
                    juce::Justification::centred, false);
    }
}

//==============================================================================
WaveDisplay::WaveDisplay (WispProcessor& p, const char* shapeParamId, const char* waveFxParamId,
                          const char* onParamId)
    : processor (p), shapeId (shapeParamId), fxId (waveFxParamId), onId (onParamId)
{
    setInterceptsMouseClicks (false, false);
    startTimerHz (45);
}

void WaveDisplay::timerCallback()
{
    animation += 1.0 / 45.0;

    if (isShowing())
        repaint();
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

    const auto table = processor.getWavetable();

    if (table == nullptr)
        return;

    const int frameCount = table->getNumFrames();
    const float shape = shapeValue->load() * 0.01f;
    const float framePosition = shape * (float) (frameCount - 1);
    const int fx = (int) fxValue->load();
    const auto* onValue = processor.apvts.getRawParameterValue (onId);
    const bool oscOn = onValue == nullptr || onValue->load() > 0.5f;

    // Glossy dark glass panel, like the 3D display of a modern synth.
    juce::ColourGradient back (theme.background.brighter (0.06f), area.getX(), area.getY(),
                                theme.background.darker (0.35f), area.getX(), area.getBottom(), false);
    g.setGradientFill (back);
    g.fillRoundedRectangle (area, 4.0f);

    auto grid = area.reduced (10.0f, 8.0f);
    const float centreX = grid.getCentreX();
    const float centreY = grid.getCentreY();
    const float time = (float) animation;
    const float pulse = 0.5f + 0.5f * std::sin (time * 1.7f);
    const float level = oscOn ? 1.0f : 0.22f;

    // A glowing orb behind the wave, like the MetaTune display.
    const float orbSize = juce::jmin (area.getWidth(), area.getHeight()) * 0.95f;
    juce::ColourGradient orb (theme.accent.withAlpha ((0.16f + 0.05f * pulse) * level),
                               centreX, centreY,
                               theme.background.withAlpha (0.0f),
                               centreX + orbSize * 0.5f, centreY, true);
    g.setGradientFill (orb);
    g.fillEllipse (centreX - orbSize * 0.5f, centreY - orbSize * 0.5f, orbSize, orbSize);

    // Light rings that turn slowly behind the wave.
    for (int r = 0; r < 3; ++r)
    {
        const float spin = time * (0.35f + 0.12f * (float) r) + (float) r * 1.7f;
        const float tilt = 0.30f + 0.10f * std::sin (time * 0.6f + (float) r);
        const float ringW = grid.getWidth() * (0.34f + 0.11f * (float) r);
        const float ringH = ringW * 0.55f;

        juce::Path ring;
        ring.addEllipse (-ringW * 0.5f, -ringH * 0.5f, ringW, ringH);

        const auto transform = juce::AffineTransform::rotation (std::sin (spin) * 0.16f)
                                   .scaled (1.0f, tilt * 2.2f)
                                   .translated (centreX, centreY);

        g.setColour (theme.accent.withAlpha ((0.07f + 0.05f * pulse) * level));
        g.strokePath (ring, juce::PathStrokeType (1.0f), transform);
    }

    // A faint floor of depth lines helps the eye read the depth.
    g.setColour (theme.accent.withAlpha (0.06f));

    for (int i = 1; i < 4; ++i)
    {
        const float y = grid.getY() + grid.getHeight() * (float) i / 5.0f;
        g.fillRect (grid.getX() + 16.0f, y, grid.getWidth() - 32.0f, 1.0f);
    }

    const int slices = frameCount;
    constexpr int steps = 240;

    float cx[WavetableData::maxFrames], cy[WavetableData::maxFrames];
    float halfW[WavetableData::maxFrames], halfH[WavetableData::maxFrames];

    // Far frames are smaller and sit higher, like a tilted stack.
    // Far frames are smaller and sit higher, like a tilted stack. They also
    // breathe and drift a little, so the stack looks alive.
    for (int i = 0; i < slices; ++i)
    {
        const float depth = (float) i / (float) (slices - 1);
        const float breathe = 1.0f + 0.022f * std::sin (time * 1.1f + (float) i * 0.8f);
        const float scale = (0.60f + 0.40f * depth) * breathe;

        cx[i] = centreX + std::sin (time * 0.45f + (float) i * 0.55f) * 2.2f;
        cy[i] = centreY - (1.0f - depth) * grid.getHeight() * 0.10f
                  + std::sin (time * 0.9f + (float) i * 0.7f) * 1.6f;
        halfW[i] = grid.getWidth() * 0.46f * (0.82f + 0.18f * depth);
        halfH[i] = grid.getHeight() * 0.34f * scale;
    }

    auto buildSlice = [&] (juce::Path& path, float frame, int index)
    {
        const float scroll = time * 0.05f * (0.6f + 0.12f * (float) index);

        for (int i = 0; i <= steps; ++i)
        {
            const float raw = (float) i / (float) steps + scroll;
            const float phase = raw - std::floor (raw);
            const float value = applyDisplayFx (table->displaySample (frame, phase), fx);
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
            const float a = applyDisplayFx (table->displaySample ((float) i, phase), fx);
            const float b = applyDisplayFx (table->displaySample ((float) i + 1, phase), fx);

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
        const float raw = (float) i / (float) steps + time * 0.06f;
        const float phase = raw - std::floor (raw);
        const float value = applyDisplayFx (table->displaySample (framePosition, phase), fx);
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

    g.setColour (theme.accent.withAlpha (0.20f + 0.10f * pulse));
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

    // A soft light sweep crosses the glass now and then.
    const float sweep = area.getX() - 80.0f
                          + std::fmod (time * 55.0f, area.getWidth() + 160.0f);
    juce::ColourGradient sheen (juce::Colours::white.withAlpha (0.0f), sweep - 40.0f, area.getY(),
                                 juce::Colours::white.withAlpha (0.05f), sweep, area.getBottom(), false);
    g.setGradientFill (sheen);
    g.fillRoundedRectangle (area, 4.0f);

    g.setColour (theme.border);
    g.drawRoundedRectangle (area.reduced (0.5f), 4.0f, 1.0f);

    const auto percent = juce::roundToInt (framePosition / (float) juce::jmax (1, frameCount - 1)
                                             * 100.0f);
    g.setColour (theme.dimText);
    g.setFont (labelFont (8.5f, 0.10f, false));
    g.drawText ("WT POS  " + juce::String (percent) + " %",
                getLocalBounds().reduced (10, 2).removeFromBottom (13),
                juce::Justification::centredLeft, false);

    g.setColour (theme.accent.withAlpha (0.75f));
    g.drawText (table->getName().toUpperCase().substring (0, 24),
                getLocalBounds().reduced (10, 2).removeFromBottom (13),
                juce::Justification::centredRight, false);

    if (! oscOn)
    {
        g.setColour (theme.background.withAlpha (0.62f));
        g.fillRoundedRectangle (area, 4.0f);

        g.setColour (theme.dimText);
        g.setFont (labelFont (9.0f, 0.18f, false));
        g.drawText ("OSC OFF", getLocalBounds(), juce::Justification::centred, false);
    }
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
    const auto* modeValue = processor.apvts.getRawParameterValue ("filter_mode");
    const auto* onValue = processor.apvts.getRawParameterValue ("filter_on");

    if (cutoffValue == nullptr || resonanceValue == nullptr
        || modeValue == nullptr || onValue == nullptr)
        return;

    const float cutoff = cutoffValue->load();
    const float resonance = resonanceValue->load();
    const int mode = (int) modeValue->load();
    const int on = (int) onValue->load();

    if (std::abs (cutoff - lastCutoff) > 0.5f || std::abs (resonance - lastResonance) > 0.05f
        || mode != lastMode || on != lastOn)
    {
        lastCutoff = cutoff;
        lastResonance = resonance;
        lastMode = mode;
        lastOn = on;
        repaint();
    }
}

void FilterDisplay::mouseDown (const juce::MouseEvent&)
{
    if (onSelectMode != nullptr)
        onSelectMode();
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
    const auto* modeValue = processor.apvts.getRawParameterValue ("filter_mode");
    const auto* onValue = processor.apvts.getRawParameterValue ("filter_on");

    if (cutoffValue == nullptr || resonanceValue == nullptr
        || modeValue == nullptr || onValue == nullptr)
        return;

    const float cutoff = juce::jlimit (20.0f, 18000.0f, cutoffValue->load());
    const float resonance = resonanceValue->load() * 0.01f;
    const double q = 0.55 + resonance * 14.0;
    const int mode = juce::jlimit (0, 5, (int) modeValue->load());
    const bool on = onValue->load() > 0.5f;
    const auto colour = on ? theme.accent : theme.dimText;

    juce::Path curve;
    constexpr int steps = 200;

    for (int i = 0; i <= steps; ++i)
    {
        const float t = (float) i / (float) steps;
        const double frequency = 20.0 * std::pow (1000.0, (double) t);
        const double decibels = filterResponseDb (frequency, cutoff, q, resonance, mode);
        const double level = juce::jlimit (0.0, 1.0, (decibels + 36.0) / 48.0);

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

    juce::ColourGradient fill (colour.withAlpha (on ? 0.18f : 0.07f), 0.0f, grid.getY(),
                               colour.withAlpha (0.0f), 0.0f, grid.getBottom(), false);
    g.setGradientFill (fill);
    g.fillPath (filled);

    g.setColour (colour.withAlpha (on ? 1.0f : 0.55f));
    g.strokePath (curve, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));

    auto labelArea = area.reduced (9.0f, 5.0f).removeFromTop (13.0f);
    g.setColour (theme.dimText);
    g.setFont (labelFont (8.0f, 0.12f, false));

    if (auto* param = processor.apvts.getParameter ("filter_mode"))
        g.drawText (param->getCurrentValueAsText().toUpperCase(), labelArea,
                    juce::Justification::topLeft, false);

    if (! on)
    {
        g.setColour (theme.accent.withAlpha (0.75f));
        g.drawText ("BYPASS", labelArea, juce::Justification::topRight, false);
    }
}

//==============================================================================
LfoDisplay::LfoDisplay (WispProcessor& p)
    : processor (p)
{
    shape = processor.getLfoShape();
    lastVersion = processor.getLfoShapeVersion();
    startTimerHz (24);
}

juce::Rectangle<float> LfoDisplay::curveArea() const
{
    return getLocalBounds().toFloat().reduced (7.0f, 7.0f);
}

juce::Point<float> LfoDisplay::pointPosition (const LfoPoint& point) const
{
    const auto area = curveArea();
    return { area.getX() + point.x * area.getWidth(),
             area.getBottom() - point.y * area.getHeight() };
}

int LfoDisplay::findPoint (juce::Point<float> position) const
{
    int best = -1;
    float bestDistance = 12.0f;

    for (int i = 0; i < shape.count; ++i)
    {
        const float distance = pointPosition (shape.points[i]).getDistanceFrom (position);

        if (distance < bestDistance)
        {
            bestDistance = distance;
            best = i;
        }
    }

    return best;
}

void LfoDisplay::storeShape()
{
    shape.sanitise();
    processor.setLfoShape (shape);
    lastVersion = processor.getLfoShapeVersion();
    repaint();
}

void LfoDisplay::mouseDown (const juce::MouseEvent& event)
{
    dragIndex = findPoint (event.position);
}

void LfoDisplay::mouseDrag (const juce::MouseEvent& event)
{
    if (dragIndex < 0 || dragIndex >= shape.count)
        return;

    const auto area = curveArea();

    if (area.getWidth() <= 1.0f || area.getHeight() <= 1.0f)
        return;

    auto& point = shape.points[dragIndex];
    point.y = juce::jlimit (0.0f, 1.0f,
                            (area.getBottom() - event.position.y) / area.getHeight());

    // The first and last point stay at the ends. The others move between
    // their neighbours.
    if (dragIndex > 0 && dragIndex < shape.count - 1)
    {
        const float left = shape.points[dragIndex - 1].x + 0.005f;
        const float right = shape.points[dragIndex + 1].x - 0.005f;

        if (right > left)
            point.x = juce::jlimit (left, right,
                                    (event.position.x - area.getX()) / area.getWidth());
    }

    storeShape();
}

void LfoDisplay::mouseUp (const juce::MouseEvent&)
{
    dragIndex = -1;
}

void LfoDisplay::mouseDoubleClick (const juce::MouseEvent& event)
{
    dragIndex = -1;

    const int index = findPoint (event.position);

    if (index >= 0)
    {
        // The first and last point stay: they are the ends of the curve.
        if (index == 0 || index == shape.count - 1 || shape.count <= 2)
            return;

        for (int i = index; i < shape.count - 1; ++i)
            shape.points[i] = shape.points[i + 1];

        --shape.count;
    }
    else
    {
        if (shape.count >= LfoShape::maxPoints)
            return;

        const auto area = curveArea();

        if (area.getWidth() <= 1.0f || area.getHeight() <= 1.0f)
            return;

        LfoPoint point;
        point.x = juce::jlimit (0.0f, 1.0f, (event.position.x - area.getX()) / area.getWidth());
        point.y = juce::jlimit (0.0f, 1.0f,
                                (area.getBottom() - event.position.y) / area.getHeight());

        shape.points[shape.count++] = point;
    }

    storeShape();
}

void LfoDisplay::timerCallback()
{
    const int version = processor.getLfoShapeVersion();

    if (version != lastVersion)
    {
        shape = processor.getLfoShape();
        lastVersion = version;
        repaint();
        return;
    }

    const float phase = processor.getLfoPhase();

    if (isShowing() && std::abs (phase - lastPhase) > 0.002f)
    {
        lastPhase = phase;
        repaint();
    }
}

void LfoDisplay::paint (juce::Graphics& g)
{
    const auto area = curveArea();

    g.setColour (theme.panel.darker (0.25f));
    g.fillRoundedRectangle (area, 4.0f);

    g.setColour (theme.border);
    g.drawRoundedRectangle (area.reduced (0.5f), 4.0f, 1.0f);

    g.setColour (theme.border.withAlpha (0.5f));

    for (int i = 1; i < 4; ++i)
        g.drawVerticalLine (juce::roundToInt (area.getX() + area.getWidth() * (float) i / 4.0f),
                            area.getY(), area.getBottom());

    g.drawHorizontalLine (juce::roundToInt (area.getCentreY()), area.getX(), area.getRight());

    juce::Path curve;
    curve.startNewSubPath (pointPosition (shape.points[0]));

    for (int i = 1; i < shape.count; ++i)
        curve.lineTo (pointPosition (shape.points[i]));

    auto filled = curve;
    filled.lineTo (area.getRight(), area.getBottom());
    filled.lineTo (area.getX(), area.getBottom());
    filled.closeSubPath();

    g.setColour (theme.accent.withAlpha (0.16f));
    g.fillPath (filled);

    g.setColour (theme.accent);
    g.strokePath (curve, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));

    for (int i = 0; i < shape.count; ++i)
    {
        const auto position = pointPosition (shape.points[i]);
        const float radius = (i == 0 || i == shape.count - 1) ? 3.0f : 3.6f;

        g.setColour (theme.panel);
        g.fillEllipse (position.x - radius, position.y - radius, radius * 2.0f, radius * 2.0f);
        g.setColour (i == dragIndex ? theme.accent2 : theme.accent);
        g.drawEllipse (position.x - radius, position.y - radius,
                       radius * 2.0f, radius * 2.0f, 1.5f);
    }

    const float phase = juce::jlimit (0.0f, 1.0f, processor.getLfoPhase());
    g.setColour (theme.accent2.withAlpha (0.55f));
    g.drawVerticalLine (juce::roundToInt (area.getX() + phase * area.getWidth()),
                        area.getY(), area.getBottom());

    g.setColour (theme.dimText.withAlpha (0.8f));
    g.setFont (labelFont (7.5f, 0.08f, false));
    g.drawText ("DOUBLE CLICK: ADD OR REMOVE A POINT",
                area.toNearestInt().reduced (6, 3).removeFromBottom (10),
                juce::Justification::bottomRight, false);
}

//==============================================================================
ArpDisplay::ArpDisplay (WispProcessor& p)
    : processor (p)
{
    startTimerHz (30);
}

void ArpDisplay::timerCallback()
{
    const int step = processor.getArpStep();

    if (step != lastStep)
    {
        lastStep = step;
        repaint();
    }
}

void ArpDisplay::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();

    if (area.isEmpty())
        return;

    g.setColour (theme.background.brighter (0.04f));
    g.fillRoundedRectangle (area, 4.0f);
    g.setColour (theme.border);
    g.drawRoundedRectangle (area.reduced (0.5f), 4.0f, 1.0f);

    const int step = juce::jlimit (0, 15, processor.getArpStep() % 16);
    auto lane = area.reduced (12.0f, 20.0f);
    const float cellWidth = lane.getWidth() / 16.0f;

    for (int i = 0; i < 16; ++i)
    {
        const float height = lane.getHeight() * (0.32f + 0.62f
                              * std::abs (std::sin ((float) i * 1.7f + 0.6f)));
        auto cell = juce::Rectangle<float> (lane.getX() + (float) i * cellWidth + 2.0f,
                                            lane.getBottom() - height,
                                            cellWidth - 4.0f, height);
        const bool on = i == step;

        g.setColour (on ? theme.accent : theme.accent.withAlpha (i % 4 == 0 ? 0.28f : 0.14f));
        g.fillRoundedRectangle (cell, 2.0f);

        if (on)
        {
            g.setColour (theme.accent2);
            g.drawRoundedRectangle (cell.expanded (1.0f), 2.5f, 1.2f);
        }
    }

    g.setColour (theme.dimText);
    g.setFont (labelFont (8.5f, 0.12f, false));
    g.drawText ("HOLD NOTES TO PLAY THE PATTERN",
                getLocalBounds().reduced (10, 3).removeFromTop (12),
                juce::Justification::centredLeft, false);
}

//==============================================================================
WispEditor::WispEditor (WispProcessor& p)
    : AudioProcessorEditor (&p),
      processor (p),
      waveA (p, "a_shape", "a_wavefx", "a_on"),
      waveB (p, "b_shape", "b_wavefx", "b_on"),
      waveC (p, "c_shape", "c_wavefx", "c_on"),
      filterDisplay (p),
      arpDisplay (p),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard),
      lfoDisplay (p)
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
    arpTab.setRadioGroupId (400);
    fxTab.setRadioGroupId (400);
    oscTab.onClick = [this] { showPage (Page::osc); };
    arpTab.onClick = [this] { showPage (Page::arp); };
    fxTab.onClick = [this] { showPage (Page::fx); };
    addAndMakeVisible (oscTab);
    addAndMakeVisible (arpTab);
    addAndMakeVisible (fxTab);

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

    // ---- Presets -----------------------------------------------------------
    presetLabel.setText ("PRESET", juce::dontSendNotification);
    presetLabel.setFont (labelFont (8.5f, 0.16f, false));
    presetLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (presetLabel);

    for (int i = 0; i < processor.getNumPrograms(); ++i)
        presetBox.addItem (processor.getProgramName (i), i + 1);

    presetBox.addSeparator();
    presetBox.addItem ("Save preset...", 1001);
    presetBox.addItem ("Load preset...", 1002);

    presetBox.setSelectedId (processor.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();

        if (id == 1001)
        {
            presetBox.setSelectedId (processor.getCurrentProgram() + 1,
                                     juce::dontSendNotification);
            savePresetFile();
            return;
        }

        if (id == 1002)
        {
            presetBox.setSelectedId (processor.getCurrentProgram() + 1,
                                     juce::dontSendNotification);
            loadPresetFile();
            return;
        }

        const int index = id - 1;

        if (index >= 0 && index != processor.getCurrentProgram())
            processor.setCurrentProgram (index);
    };
    addAndMakeVisible (presetBox);

    prevPreset.setTooltip ("Previous preset");
    nextPreset.setTooltip ("Next preset");
    prevPreset.onClick = [this] { selectProgram (processor.getCurrentProgram() - 1); };
    nextPreset.onClick = [this] { selectProgram (processor.getCurrentProgram() + 1); };

    for (auto* button : { &prevPreset, &nextPreset })
    {
        button->setLookAndFeel (&lookAndFeel);
        addAndMakeVisible (*button);
    }

    // ---- Pages -------------------------------------------------------------
    addAndMakeVisible (oscPage);
    addAndMakeVisible (arpPage);
    addAndMakeVisible (fxPage);

    for (auto* panel : { &oscAPanel, &oscBPanel, &oscCPanel, &filterPanel, &ampPanel,
                         &lfoPanel, &unisonPanel, &outPanel })
        oscPage.addAndMakeVisible (*panel);

    arpPage.addAndMakeVisible (arpPanel);
    arpPage.addAndMakeVisible (arpDisplay);

    // The rack background sits behind the rows and the knobs.
    fxPage.addAndMakeVisible (fxChrome);
    fxPage.addAndMakeVisible (addEffectButton);
    fxPage.addAndMakeVisible (dropMarker);
    dropMarker.setVisible (false);

    oscPage.addAndMakeVisible (waveA);
    oscPage.addAndMakeVisible (waveB);
    oscPage.addAndMakeVisible (waveC);
    oscPage.addAndMakeVisible (filterDisplay);

    // ---- Wave FX menus -----------------------------------------------------
    waveFxLabelA.setText ("WAVE FX", juce::dontSendNotification);
    waveFxLabelB.setText ("WAVE FX", juce::dontSendNotification);
    waveFxLabelC.setText ("WAVE FX", juce::dontSendNotification);
    waveFxLabelA.setFont (labelFont (8.0f, 0.14f, false));
    waveFxLabelB.setFont (labelFont (8.0f, 0.14f, false));
    waveFxLabelC.setFont (labelFont (8.0f, 0.14f, false));
    oscPage.addAndMakeVisible (waveFxLabelA);
    oscPage.addAndMakeVisible (waveFxLabelB);
    oscPage.addAndMakeVisible (waveFxLabelC);

    oscPage.addAndMakeVisible (waveFxA);
    oscPage.addAndMakeVisible (waveFxB);
    oscPage.addAndMakeVisible (waveFxC);

    const juce::StringArray waveFxChoices { "Clean", "Soft Clip", "Fold", "Asym", "Crush" };

    for (int i = 0; i < waveFxChoices.size(); ++i)
    {
        waveFxA.addItem (waveFxChoices[i], i + 1);
        waveFxB.addItem (waveFxChoices[i], i + 1);
        waveFxC.addItem (waveFxChoices[i], i + 1);
    }

    waveFxAAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        processor.apvts, "a_wavefx", waveFxA);
    waveFxBAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        processor.apvts, "b_wavefx", waveFxB);
    waveFxCAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        processor.apvts, "c_wavefx", waveFxC);

    // ---- Wavetable loading -------------------------------------------------
    oscPage.addAndMakeVisible (loadWavButton);
    oscPage.addAndMakeVisible (resetWavButton);

    loadWavButton.setTooltip ("Load a WAV file as a wavetable. Drop a WAV anywhere on the window too.");
    resetWavButton.setTooltip ("Go back to the built-in wavetable");
    loadWavButton.onClick = [this] { chooseWavetable(); };
    resetWavButton.onClick = [this] { processor.resetWavetable(); };

    // ---- FX effect modes ---------------------------------------------------
    fxPage.addAndMakeVisible (filterModeBox);
    fxPage.addAndMakeVisible (distModeBox);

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

    // Voice filter shape: low pass, band pass, comb, high pass and notches.
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (
                          processor.apvts.getParameter ("filter_mode")))
    {
        const auto items = choice->getAllValueStrings();

        for (int i = 0; i < items.size(); ++i)
            filterTypeBox.addItem (items[i], i + 1);
    }

    filterTypeAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        processor.apvts, "filter_mode", filterTypeBox);
    oscPage.addAndMakeVisible (filterTypeBox);

    filterDisplay.onSelectMode = [this] { filterTypeBox.showPopup(); };

    // ---- LFO ---------------------------------------------------------------
    oscPage.addAndMakeVisible (lfoDisplay);
    oscPage.addAndMakeVisible (lfoModeBox);
    oscPage.addAndMakeVisible (lfoDivBox);
    oscPage.addAndMakeVisible (lfoFeelBox);
    oscPage.addAndMakeVisible (lfoSyncButton);

    auto fillFromParameter = [this] (juce::ComboBox& box, const char* id)
    {
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (
                              processor.apvts.getParameter (id)))
        {
            const auto items = choice->getAllValueStrings();

            for (int i = 0; i < items.size(); ++i)
                box.addItem (items[i], i + 1);
        }
    };

    fillFromParameter (lfoModeBox, "lfo_mode");
    fillFromParameter (lfoDivBox, "lfo_div");
    fillFromParameter (lfoFeelBox, "lfo_feel");

    lfoModeAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        processor.apvts, "lfo_mode", lfoModeBox);
    lfoDivAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        processor.apvts, "lfo_div", lfoDivBox);
    lfoFeelAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        processor.apvts, "lfo_feel", lfoFeelBox);
    lfoSyncAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processor.apvts, "lfo_sync", lfoSyncButton);

    lfoSyncButton.onClick = [this] { updateLfoControls(); };

    // ---- Arpeggiator ---------------------------------------------------------
    arpOn.setTooltip ("Switch the arpeggiator on or off");
    arpPage.addAndMakeVisible (arpOn);

    arpModeLabel.setText ("MODE", juce::dontSendNotification);
    arpRateLabel.setText ("RATE", juce::dontSendNotification);
    arpModeLabel.setFont (labelFont (8.5f, 0.14f, false));
    arpRateLabel.setFont (labelFont (8.5f, 0.14f, false));
    arpPage.addAndMakeVisible (arpModeLabel);
    arpPage.addAndMakeVisible (arpRateLabel);
    arpPage.addAndMakeVisible (arpModeBox);
    arpPage.addAndMakeVisible (arpRateBox);

    fillFromParameter (arpModeBox, "arp_mode");
    fillFromParameter (arpRateBox, "arp_rate");

    arpModeAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        processor.apvts, "arp_mode", arpModeBox);
    arpRateAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        processor.apvts, "arp_rate", arpRateBox);

    // On/off switches for each oscillator and for both filter sections.
    for (auto* button : { &oscAOn, &oscBOn, &oscCOn, &voiceFilterOn })
        oscPage.addAndMakeVisible (*button);

    oscAOnAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processor.apvts, "a_on", oscAOn);
    oscBOnAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processor.apvts, "b_on", oscBOn);
    oscCOnAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processor.apvts, "c_on", oscCOn);
    voiceFilterOnAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processor.apvts, "filter_on", voiceFilterOn);
    arpOnAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processor.apvts, "arp_on", arpOn);

    multiBandButton.setTooltip ("Split the compressor into three bands");
    fxPage.addAndMakeVisible (multiBandButton);

    multiBandAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processor.apvts, "comp_multi", multiBandButton);

    // ---- Knobs -------------------------------------------------------------
    for (int i = 0; i < numKnobs; ++i)
    {
        auto& page = i < firstArpKnob ? oscPage : (i < firstFxKnob ? arpPage : fxPage);
        setupKnob (i, page);
    }

    loadWavButton.setLookAndFeel (&lookAndFeel);
    resetWavButton.setLookAndFeel (&lookAndFeel);

    for (int i = firstFxKnob; i < numKnobs; ++i)
    {
        knobs[i].slider.setVisible (false);
        knobs[i].label.setVisible (false);
    }

    // ---- FX rack -----------------------------------------------------------
    addEffectButton.onClick = [this] { showAddMenu(); };

    // ---- Keyboard ----------------------------------------------------------
    keyboard.setAvailableRange (24, 108);
    keyboard.setScrollButtonsVisible (false);
    addAndMakeVisible (keyboard);

    applyTheme (currentTheme);

    setSize (1180, 740);
    setResizable (true, true);
    setResizeLimits (1080, 660, 1600, 1000);

    readChainFromParams();
    rebuildRows();
    showPage (Page::osc);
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
void WispEditor::chooseWavetable()
{
    wavChooser = std::make_unique<juce::FileChooser> ("Load a wavetable file", juce::File(),
                                                      "*.wav;*.aif;*.aiff");

    juce::Component::SafePointer<WispEditor> safe (this);

    wavChooser->launchAsync (juce::FileBrowserComponent::openMode
                               | juce::FileBrowserComponent::canSelectFiles,
                             [safe] (const juce::FileChooser& chooser)
                             {
                                 const auto file = chooser.getResult();

                                 if (safe != nullptr && file.existsAsFile())
                                     safe->loadWavetable (file);
                             });
}

void WispEditor::loadWavetable (const juce::File& file)
{
    const auto error = processor.loadWavetableFile (file);

    if (error.isNotEmpty())
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                                "Wavetable", error);
}

bool WispEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& file : files)
        if (file.endsWithIgnoreCase (".wav") || file.endsWithIgnoreCase (".aif")
            || file.endsWithIgnoreCase (".aiff"))
            return true;

    return false;
}

void WispEditor::fileDragEnter (const juce::StringArray&, int, int)
{
    fileDragActive = true;
    repaint();
}

void WispEditor::fileDragExit (const juce::StringArray&)
{
    fileDragActive = false;
    repaint();
}

void WispEditor::filesDropped (const juce::StringArray& files, int, int)
{
    fileDragActive = false;
    repaint();

    for (const auto& file : files)
        if (file.endsWithIgnoreCase (".wav") || file.endsWithIgnoreCase (".aif")
            || file.endsWithIgnoreCase (".aiff"))
        {
            loadWavetable (juce::File (file));
            break;
        }
}

void WispEditor::paintOverChildren (juce::Graphics& g)
{
    if (! fileDragActive)
        return;

    const auto area = getLocalBounds().toFloat().reduced (3.0f);

    g.setColour (currentTheme.accent.withAlpha (0.10f));
    g.fillAll();
    g.setColour (currentTheme.accent);
    g.drawRoundedRectangle (area, 6.0f, 2.0f);

    g.setColour (currentTheme.text);
    g.setFont (labelFont (16.0f, 0.20f));
    g.drawText ("DROP A WAV FILE TO LOAD A WAVETABLE", getLocalBounds(),
                juce::Justification::centred, false);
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
    const int panelWidth = (top.getWidth() - 2 * gap) / 3;
    oscAPanel.setBounds (top.removeFromLeft (panelWidth));
    top.removeFromLeft (gap);
    oscBPanel.setBounds (top.removeFromLeft (panelWidth));
    top.removeFromLeft (gap);
    oscCPanel.setBounds (top);

    area.removeFromTop (gap);
    auto bottom = area;

    const int width = bottom.getWidth();
    const int filterWidth = juce::roundToInt ((float) width * 0.22f);
    const int ampWidth    = juce::roundToInt ((float) width * 0.18f);
    const int lfoWidth    = juce::roundToInt ((float) width * 0.24f);
    const int uniWidth    = juce::roundToInt ((float) width * 0.105f);

    oscAOn.setBounds (oscAPanel.getX() + oscAPanel.getWidth() - 30,
                      oscAPanel.getY() + 3, 22, 18);
    oscBOn.setBounds (oscBPanel.getX() + oscBPanel.getWidth() - 30,
                      oscBPanel.getY() + 3, 22, 18);
    oscCOn.setBounds (oscCPanel.getX() + oscCPanel.getWidth() - 30,
                      oscCPanel.getY() + 3, 22, 18);

    filterPanel.setBounds (bottom.removeFromLeft (filterWidth));
    bottom.removeFromLeft (gap);
    ampPanel.setBounds (bottom.removeFromLeft (ampWidth));
    bottom.removeFromLeft (gap);
    lfoPanel.setBounds (bottom.removeFromLeft (lfoWidth));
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
        waveFxA.setBounds (comboRow.removeFromLeft (120).reduced (0, 2));

        auto tableButtons = comboRow.removeFromRight (140);
        resetWavButton.setBounds (tableButtons.removeFromRight (48).reduced (2));
        tableButtons.removeFromRight (4);
        loadWavButton.setBounds (tableButtons.removeFromRight (84).reduced (2));

        placeKnobRow (knobZone, 0, 6, 48);
    }

    {
        auto content = oscBPanel.getBounds().withTrimmedTop (26).reduced (10);
        auto knobZone = content.removeFromBottom (86);
        auto comboRow = content.removeFromBottom (24);

        waveB.setBounds (content.reduced (0, 2));
        waveFxLabelB.setBounds (comboRow.removeFromLeft (56).reduced (0, 4));
        waveFxB.setBounds (comboRow.removeFromLeft (120).reduced (0, 2));
        placeKnobRow (knobZone, 6, 6, 48);
    }

    {
        auto content = oscCPanel.getBounds().withTrimmedTop (26).reduced (10);
        auto knobZone = content.removeFromBottom (86);
        auto comboRow = content.removeFromBottom (24);

        waveC.setBounds (content.reduced (0, 2));
        waveFxLabelC.setBounds (comboRow.removeFromLeft (56).reduced (0, 4));
        waveFxC.setBounds (comboRow.removeFromLeft (120).reduced (0, 2));
        placeKnobRow (knobZone, 12, 5, 48);
    }

    {
        voiceFilterOn.setBounds (filterPanel.getX() + filterPanel.getWidth() - 118,
                                 filterPanel.getY() + 3, 18, 18);
        filterTypeBox.setBounds (filterPanel.getX() + filterPanel.getWidth() - 96,
                                  filterPanel.getY() + 3, 90, 18);

        auto content = filterPanel.contentBounds().translated (filterPanel.getX(), filterPanel.getY());
        auto knobZone = content.removeFromBottom (86);

        filterDisplay.setBounds (content.reduced (2, 2));
        placeKnobRow (knobZone, 17, 5, 38);
    }

    {
        auto content = ampPanel.contentBounds().translated (ampPanel.getX(), ampPanel.getY());
        placeKnobRow (content, 22, 4, 40);
    }

    {
        lfoModeBox.setBounds (lfoPanel.getX() + lfoPanel.getWidth() - 126,
                              lfoPanel.getY() + 3, 118, 18);

        auto content = lfoPanel.contentBounds().translated (lfoPanel.getX(), lfoPanel.getY());
        auto controls = content.removeFromBottom (66);

        lfoDisplay.setBounds (content.reduced (2, 2));

        auto left = controls.removeFromLeft (92);
        controls.removeFromLeft (6);

        lfoDivBox.setBounds (left.withSizeKeepingCentre (left.getWidth(), 22));
        placeKnobRow (left, 26, 1, 40);

        lfoSyncButton.setBounds (controls.removeFromTop (32).reduced (0, 4));
        lfoFeelBox.setBounds (controls.removeFromTop (22));
    }

    {
        auto content = unisonPanel.contentBounds().translated (unisonPanel.getX(), unisonPanel.getY());
        placeKnobRow (content, 27, 3, 32);
    }

    {
        auto content = outPanel.contentBounds().translated (outPanel.getX(), outPanel.getY());
        placeKnobRow (content, 30, 4, 42);
    }

    updateLfoControls();
}

void WispEditor::updateLfoControls()
{
    const bool sync = processor.apvts.getRawParameterValue ("lfo_sync")->load() > 0.5f;

    knobs[26].slider.setVisible (! sync);
    knobs[26].label.setVisible (! sync);
    lfoDivBox.setVisible (sync);
    lfoFeelBox.setEnabled (sync);
}

void WispEditor::layoutArpPage (juce::Rectangle<int> area)
{
    if (area.isEmpty())
        return;

    arpPanel.setBounds (area.reduced (6));
    arpOn.setBounds (arpPanel.getX() + arpPanel.getWidth() - 32,
                     arpPanel.getY() + 3, 22, 18);

    auto content = arpPanel.contentBounds().translated (arpPanel.getX(), arpPanel.getY());
    auto topRow = content.removeFromTop (28);

    arpModeLabel.setBounds (topRow.removeFromLeft (46).reduced (0, 4));
    arpModeBox.setBounds (topRow.removeFromLeft (130).reduced (0, 2));
    topRow.removeFromLeft (18);
    arpRateLabel.setBounds (topRow.removeFromLeft (40).reduced (0, 4));
    arpRateBox.setBounds (topRow.removeFromLeft (100).reduced (0, 2));

    content.removeFromTop (8);
    auto knobZone = content.removeFromBottom (104);
    arpDisplay.setBounds (content.reduced (2, 2));
    placeKnobRow (knobZone.withSizeKeepingCentre (
                      juce::jmin (knobZone.getWidth(), 320), knobZone.getHeight()),
                  firstArpKnob, 3, 54);
}

void WispEditor::layoutFxPage (juce::Rectangle<int> area)
{
    if (area.isEmpty())
        return;

    fxChrome.setBounds (area);

    const int gap = 12;
    const int listWidth = juce::jlimit (200, 270,
                                        juce::roundToInt ((float) area.getWidth() * 0.23f));

    fxListFrame = area.removeFromLeft (listWidth);
    area.removeFromLeft (gap);
    fxDetailFrame = area;

    fxChrome.setFrames (fxListFrame, fxDetailFrame);

    addEffectButton.setBounds (fxListFrame.getX() + 8, fxListFrame.getY() + 4,
                               fxListFrame.getWidth() - 16,
                               FxChrome::rackHeaderHeight - 8);

    layoutRows();
    updateDetail();
}

void WispEditor::layoutRows()
{
    constexpr int gap = 3;
    int y = fxListFrame.getY() + FxChrome::rackHeaderHeight + 6;

    for (int i = 0; i < chainLength; ++i)
    {
        if (rows[(size_t) i] == nullptr)
            continue;

        rows[(size_t) i]->setRowIndex (i);
        rows[(size_t) i]->setBounds (fxListFrame.getX() + 8, y,
                                     fxListFrame.getWidth() - 16,
                                     EffectRow::rowHeight);
        y += EffectRow::rowHeight + gap;
    }

    dropMarker.toFront (false);
}

void WispEditor::readChainFromParams()
{
    chainLength = 0;

    for (int i = 0; i < maxRack; ++i)
    {
        const auto* value = processor.apvts.getRawParameterValue ("fx_slot" + juce::String (i));
        const int type = value != nullptr ? (int) value->load() - 1 : -1;

        if (type >= 0 && type < FxRack::numTypes && ! chainContains (type))
            chain[chainLength++] = type;
    }
}

void WispEditor::writeChainToParams()
{
    for (int i = 0; i < maxRack; ++i)
    {
        if (auto* param = processor.apvts.getParameter ("fx_slot" + juce::String (i)))
        {
            const float value = i < chainLength ? (float) (chain[i] + 1) : 0.0f;
            param->setValueNotifyingHost (param->convertTo0to1 (value));
        }
    }
}

bool WispEditor::chainContains (int type) const
{
    for (int i = 0; i < chainLength; ++i)
        if (chain[i] == type)
            return true;

    return false;
}

void WispEditor::rebuildRows()
{
    // The attachments must go first: they hold pointers to the row buttons.
    for (auto& attachment : rowBypassAttach)
        attachment.reset();

    for (auto& row : rows)
        row.reset();

    dragFrom = dropTarget = -1;
    dropMarker.setVisible (false);

    for (int i = 0; i < chainLength; ++i)
    {
        auto row = std::make_unique<EffectRow> (i, chain[i],
                                                juce::String (FxRack::name (chain[i])));
        row->setTheme (currentTheme);

        row->onSelect = [this] (int index)
        {
            if (index >= 0 && index < chainLength)
                selectEffect (chain[index]);
        };

        row->onDragTo = [this] (int index, float screenY) { dragOver (index, screenY); };
        row->onDrop = [this] (int index) { finishDrag (index); };
        row->onRemove = [this] (int index) { removeEffect (index); };

        fxPage.addAndMakeVisible (*row);
        rows[(size_t) i] = std::move (row);

        rowBypassAttach[(size_t) i] = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
            processor.apvts, FxRack::bypassParameter (chain[i]),
            rows[(size_t) i]->bypassButton);
    }

    // The selected effect can only stay selected while it is in the rack.
    if (! chainContains (selectedType))
        selectedType = chainLength > 0 ? chain[0] : -1;

    layoutRows();
    selectEffect (selectedType);
    dropMarker.toFront (false);
}

void WispEditor::scheduleRebuild()
{
    if (rebuildPending)
        return;

    rebuildPending = true;
    juce::Component::SafePointer<WispEditor> safe (this);

    juce::MessageManager::callAsync ([safe]
    {
        if (safe != nullptr)
        {
            safe->rebuildPending = false;
            safe->rebuildRows();
        }
    });
}

void WispEditor::selectEffect (int type)
{
    selectedType = type;

    for (int i = 0; i < chainLength; ++i)
        if (rows[(size_t) i] != nullptr)
            rows[(size_t) i]->setSelected (chain[i] == type);

    updateDetail();
    repaint();
}

void WispEditor::updateDetail()
{
    for (int i = firstFxKnob; i < numKnobs; ++i)
    {
        knobs[i].slider.setVisible (false);
        knobs[i].label.setVisible (false);
    }

    filterModeBox.setVisible (false);
    distModeBox.setVisible (false);
    multiBandButton.setVisible (false);

    const bool valid = selectedType >= 0 && selectedType < FxRack::numTypes
                         && chainContains (selectedType);

    fxChrome.setTitle (valid ? juce::String (FxRack::name (selectedType)) : juce::String());

    if (! valid || fxDetailFrame.isEmpty())
    {
        repaint();
        return;
    }

    const int first = firstFxKnob + selectedType * 3;

    for (int i = 0; i < 3; ++i)
    {
        knobs[first + i].slider.setVisible (true);
        knobs[first + i].label.setVisible (true);
    }

    auto content = fxDetailFrame.withTrimmedTop (FxChrome::detailHeaderHeight + 8)
                                  .withTrimmedBottom (10).reduced (12, 0);
    placeKnobRow (content, first, 3, 58);

    const auto header = fxDetailFrame.withHeight (FxChrome::detailHeaderHeight);

    if (selectedType == FxRack::filter)
    {
        filterModeBox.setVisible (true);
        filterModeBox.setBounds (header.getRight() - 176, header.getY() + 7, 160, 20);
    }
    else if (selectedType == FxRack::distortion)
    {
        distModeBox.setVisible (true);
        distModeBox.setBounds (header.getRight() - 176, header.getY() + 7, 160, 20);
    }
    else if (selectedType == FxRack::compressor)
    {
        multiBandButton.setVisible (true);
        multiBandButton.setBounds (header.getRight() - 140, header.getY() + 7, 124, 20);
    }

    repaint();
}

void WispEditor::showAddMenu()
{
    juce::PopupMenu menu;
    menu.setLookAndFeel (&lookAndFeel);

    for (int type = 0; type < FxRack::numTypes; ++type)
        menu.addItem (type + 1, FxRack::name (type), ! chainContains (type));

    juce::Component::SafePointer<WispEditor> safe (this);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&addEffectButton),
                        [safe] (int result)
                        {
                            if (safe != nullptr && result > 0)
                                safe->addEffect (result - 1);
                        });
}

void WispEditor::addEffect (int type)
{
    if (type < 0 || type >= FxRack::numTypes
        || chainContains (type) || chainLength >= maxRack)
        return;

    // The new effect goes on top. The effects that were there move down.
    for (int i = chainLength; i > 0; --i)
        chain[i] = chain[i - 1];

    chain[0] = type;
    ++chainLength;
    selectedType = type;

    writeChainToParams();
    scheduleRebuild();
}

void WispEditor::removeEffect (int index)
{
    if (index < 0 || index >= chainLength)
        return;

    const int removed = chain[index];

    for (int i = index; i < chainLength - 1; ++i)
        chain[i] = chain[i + 1];

    --chainLength;

    if (selectedType == removed)
        selectedType = chainLength > 0 ? chain[juce::jlimit (0, chainLength - 1, index)] : -1;

    writeChainToParams();
    scheduleRebuild();
}

void WispEditor::moveChain (int from, int to)
{
    if (from < 0 || from >= chainLength || to < 0 || to >= chainLength || from == to)
        return;

    const int type = chain[from];

    if (from < to)
        for (int i = from; i < to; ++i)
            chain[i] = chain[i + 1];
    else
        for (int i = from; i > to; --i)
            chain[i] = chain[i - 1];

    chain[to] = type;

    writeChainToParams();
    scheduleRebuild();
}

void WispEditor::dragOver (int from, float screenY)
{
    dragFrom = from;

    if (chainLength <= 0 || fxListFrame.isEmpty())
        return;

    const auto point = fxPage.getLocalPoint (nullptr, juce::Point<float> (0.0f, screenY));
    const int top = fxListFrame.getY() + FxChrome::rackHeaderHeight + 6;
    const int stride = EffectRow::rowHeight + 3;

    int target = (int) std::floor ((point.y - (float) top) / (float) stride);
    target = juce::jlimit (0, chainLength - 1, target);
    dropTarget = target;

    const int y = top + target * stride;
    dropMarker.setBounds (fxListFrame.getX() + 8, y - 3,
                          fxListFrame.getWidth() - 16, 3);
    dropMarker.setVisible (true);
    dropMarker.toFront (false);
}

void WispEditor::finishDrag (int from)
{
    dropMarker.setVisible (false);

    if (from >= 0 && from < chainLength && rows[(size_t) from] != nullptr)
        rows[(size_t) from]->setDragging (false);

    const int to = dropTarget;
    dragFrom = dropTarget = -1;

    if (from >= 0 && to >= 0)
        moveChain (from, to);

    repaint();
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
    arpTab.setBounds (332, 16, 80, 28);
    fxTab.setBounds (418, 16, 76, 28);

    presetLabel.setBounds (508, 18, 48, 24);
    prevPreset.setBounds (558, 18, 24, 24);
    presetBox.setBounds (586, 18, 148, 24);
    nextPreset.setBounds (740, 18, 24, 24);

    area.reduce (12, 12);

    const int keyboardHeight = juce::jlimit (64, 90, juce::roundToInt ((float) getHeight() * 0.105f));
    auto keys = area.removeFromBottom (keyboardHeight);
    keyboardFrame = keys;
    keyboard.setBounds (keys.reduced (4));
    keyboard.setKeyWidth (juce::jmax (9.0f, (float) (keys.getWidth() - 10) / 51.0f));
    area.removeFromBottom (10);

    hillsArea = area;
    oscPage.setBounds (area);
    arpPage.setBounds (area);
    fxPage.setBounds (area);

    const auto pageArea = juce::Rectangle<int> (0, 0, area.getWidth(), area.getHeight());
    layoutOscPage (pageArea);
    layoutArpPage (pageArea);
    layoutFxPage (pageArea);
}

//==============================================================================
void WispEditor::showPage (Page page)
{
    currentPage = page;
    oscPage.setVisible (page == Page::osc);
    arpPage.setVisible (page == Page::arp);
    fxPage.setVisible (page == Page::fx);
    oscTab.setToggleState (page == Page::osc, juce::dontSendNotification);
    arpTab.setToggleState (page == Page::arp, juce::dontSendNotification);
    fxTab.setToggleState (page == Page::fx, juce::dontSendNotification);
    repaint();
}

void WispEditor::selectProgram (int index)
{
    const int count = processor.getNumPrograms();

    if (count <= 0)
        return;

    index = (index % count + count) % count;
    processor.setCurrentProgram (index);
    presetBox.setSelectedId (index + 1, juce::dontSendNotification);
}

void WispEditor::savePresetFile()
{
    const auto suggestion = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                                .getChildFile (processor.getProgramName (processor.getCurrentProgram())
                                                 + ".wisp");

    presetChooser = std::make_unique<juce::FileChooser> ("Save a Wisp preset", suggestion, "*.wisp");
    juce::Component::SafePointer<WispEditor> safe (this);

    presetChooser->launchAsync (juce::FileBrowserComponent::saveMode
                                  | juce::FileBrowserComponent::canSelectFiles
                                  | juce::FileBrowserComponent::warnAboutOverwriting,
                                [safe] (const juce::FileChooser& chooser)
                                {
                                    if (safe == nullptr)
                                        return;

                                    auto file = chooser.getResult();

                                    if (file == juce::File())
                                        return;

                                    if (! file.hasFileExtension ("wisp"))
                                        file = file.withFileExtension ("wisp");

                                    juce::MemoryBlock state;
                                    safe->processor.getStateInformation (state);

                                    if (! file.replaceWithData (state.getData(), state.getSize()))
                                        juce::AlertWindow::showMessageBoxAsync (
                                            juce::MessageBoxIconType::WarningIcon, "Preset",
                                            "Cannot write this file.");
                                });
}

void WispEditor::loadPresetFile()
{
    presetChooser = std::make_unique<juce::FileChooser> ("Load a Wisp preset",
                                                        juce::File(), "*.wisp");
    juce::Component::SafePointer<WispEditor> safe (this);

    presetChooser->launchAsync (juce::FileBrowserComponent::openMode
                                  | juce::FileBrowserComponent::canSelectFiles,
                                [safe] (const juce::FileChooser& chooser)
                                {
                                    if (safe == nullptr)
                                        return;

                                    const auto file = chooser.getResult();

                                    if (! file.existsAsFile())
                                        return;

                                    juce::MemoryBlock state;

                                    if (! file.loadFileAsData (state) || state.getSize() == 0)
                                    {
                                        juce::AlertWindow::showMessageBoxAsync (
                                            juce::MessageBoxIconType::WarningIcon, "Preset",
                                            "Cannot read this file.");
                                        return;
                                    }

                                    safe->processor.setStateInformation (state.getData(),
                                                                          (int) state.getSize());
                                    safe->presetBox.setSelectedId (
                                        safe->processor.getCurrentProgram() + 1,
                                        juce::dontSendNotification);
                                });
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

    for (auto* panel : { &oscAPanel, &oscBPanel, &oscCPanel, &filterPanel, &ampPanel,
                         &lfoPanel, &unisonPanel, &outPanel, &arpPanel })
        panel->setTheme (theme);

    fxChrome.setTheme (theme);
    addEffectButton.setTheme (theme);
    dropMarker.setTheme (theme);

    for (auto& row : rows)
        if (row != nullptr)
            row->setTheme (theme);

    waveA.setTheme (theme);
    waveB.setTheme (theme);
    waveC.setTheme (theme);
    filterDisplay.setTheme (theme);
    lfoDisplay.setTheme (theme);
    arpDisplay.setTheme (theme);

    oscAOn.setTheme (theme);
    oscBOn.setTheme (theme);
    oscCOn.setTheme (theme);
    voiceFilterOn.setTheme (theme);
    arpOn.setTheme (theme);

    oscTab.setTheme (theme);
    arpTab.setTheme (theme);
    fxTab.setTheme (theme);

    brand.setColour (juce::Label::textColourId, theme.text);
    seasonLabel.setColour (juce::Label::textColourId, theme.dimText);
    presetLabel.setColour (juce::Label::textColourId, theme.dimText);

    for (auto* button : { &prevPreset, &nextPreset })
    {
        button->setColour (juce::TextButton::buttonColourId, theme.panelHeader);
        button->setColour (juce::TextButton::textColourOffId, theme.dimText);
        button->setColour (juce::TextButton::textColourOnId, theme.text);
        button->repaint();
    }
    waveFxLabelA.setColour (juce::Label::textColourId, theme.dimText);
    waveFxLabelB.setColour (juce::Label::textColourId, theme.dimText);
    waveFxLabelC.setColour (juce::Label::textColourId, theme.dimText);
    arpModeLabel.setColour (juce::Label::textColourId, theme.dimText);
    arpRateLabel.setColour (juce::Label::textColourId, theme.dimText);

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
    styleCombo (presetBox);
    styleCombo (waveFxA);
    styleCombo (waveFxB);
    styleCombo (waveFxC);
    styleCombo (arpModeBox);
    styleCombo (arpRateBox);
    styleCombo (filterModeBox);
    styleCombo (distModeBox);
    styleCombo (filterTypeBox);
    styleCombo (lfoModeBox);
    styleCombo (lfoDivBox);
    styleCombo (lfoFeelBox);

    for (auto* button : { &loadWavButton, &resetWavButton })
    {
        button->setColour (juce::TextButton::buttonColourId, theme.panelHeader);
        button->setColour (juce::TextButton::buttonOnColourId, theme.accent.withAlpha (0.3f));
        button->setColour (juce::TextButton::textColourOffId, theme.dimText);
        button->setColour (juce::TextButton::textColourOnId, theme.text);
        button->repaint();
    }

    lfoSyncButton.setColour (juce::ToggleButton::textColourId, theme.dimText);
    lfoSyncButton.setColour (juce::ToggleButton::tickColourId, theme.accent);
    lfoSyncButton.setColour (juce::ToggleButton::tickDisabledColourId, theme.border);
    lfoSyncButton.repaint();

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
