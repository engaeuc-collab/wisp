#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

//==============================================================================
class WispProcessor;

/** All colours of one season theme. */
struct Theme
{
    juce::String name { "Spring" };

    juce::Colour background  { 0xff0f1410 };
    juce::Colour panel       { 0xff171f16 };
    juce::Colour panelHeader { 0xff1e281c };
    juce::Colour border      { 0xff2c3a28 };
    juce::Colour text        { 0xffe8efe2 };
    juce::Colour dimText     { 0xff8fa085 };
    juce::Colour accent      { 0xffa8d08d };
    juce::Colour accent2     { 0xffd8e9c0 };
    juce::Colour knobBody    { 0xff1c2419 };
    juce::Colour knobRim     { 0xff3a4a33 };
};

/** A knob with its name above and its value below. */
struct KnobWithLabel
{
    juce::Slider slider;
    juce::Label  label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

//==============================================================================
/** Draws knobs, combo boxes and menus in the colours of the current theme. */
class WispLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    WispLookAndFeel();

    void setTheme (const Theme& newTheme, int seasonIndex);

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider&) override;

    juce::Label* createSliderTextBox (juce::Slider&) override;

    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH,
                       juce::ComboBox&) override;

    juce::Font getComboBoxFont (juce::ComboBox&) override;

private:
    void drawSeasonMotif (juce::Graphics&, float centreX, float centreY, float radius) const;

    Theme theme;
    int season = 0;
};

//==============================================================================
/** Flat panel with a small header, like one section of a big synth. */
class SectionPanel final : public juce::Component
{
public:
    SectionPanel (juce::String titleText, juce::String tagText = {});

    void paint (juce::Graphics&) override;

    juce::Rectangle<int> contentBounds() const;

    void setTheme (const Theme& newTheme) { theme = newTheme; repaint(); }

private:
    juce::String title, tag;
    Theme theme;
    static constexpr int headerHeight = 24;
};

//==============================================================================
/** Flat page tab for the OSC / MIX pages. */
class TabButton final : public juce::Button
{
public:
    explicit TabButton (juce::String text);

    void paintButton (juce::Graphics&, bool isMouseOver, bool isMouseDown) override;

    void setTheme (const Theme& newTheme) { theme = newTheme; repaint(); }

private:
    Theme theme;
};

//==============================================================================
/** Wavetable picture with a display-only wave effect. */
class WaveDisplay final : public juce::Component,
                          private juce::Timer
{
public:
    WaveDisplay (WispProcessor&, const char* shapeParamId, const char* waveFxParamId);

    void paint (juce::Graphics&) override;

    void setTheme (const Theme& newTheme) { theme = newTheme; repaint(); }

private:
    void timerCallback() override;

    WispProcessor& processor;
    const char* shapeId;
    const char* fxId;
    Theme theme;
    float lastShape = -1.0f;
    int lastFx = -1;
};

//==============================================================================
/** Small low pass curve for the voice filter panel. */
class FilterDisplay final : public juce::Component,
                            private juce::Timer
{
public:
    explicit FilterDisplay (WispProcessor&);

    void paint (juce::Graphics&) override;

    void setTheme (const Theme& newTheme) { theme = newTheme; repaint(); }

private:
    void timerCallback() override;

    WispProcessor& processor;
    Theme theme;
    float lastCutoff = -1.0f, lastResonance = -1.0f;
};

//==============================================================================
class WispEditor final : public juce::AudioProcessorEditor,
                         private juce::Timer
{
public:
    explicit WispEditor (WispProcessor&);
    ~WispEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    enum class Page { osc, mix };

    void setupKnob (int index, juce::Component& parent);
    void placeKnobRow (juce::Rectangle<int> area, int firstKnob, int count, int knobSize);

    void showPage (Page page);
    void layoutOscPage (juce::Rectangle<int> area);
    void layoutMixPage (juce::Rectangle<int> area);

    void setThemeIndex (int index, bool animate);
    void applyTheme (const Theme& theme);
    void timerCallback() override;

    static constexpr int numKnobs = 52;
    static constexpr int numThemes = 4;

    WispProcessor& processor;
    WispLookAndFeel lookAndFeel;

    Theme themes[numThemes];
    Theme currentTheme;
    Theme fromTheme, toTheme;
    int themeIndex = 0;
    float themeProgress = 1.0f;
    bool themeAnimating = false;

    juce::Label brand, seasonLabel;
    TabButton oscTab { "OSC" };
    TabButton mixTab { "MIX" };
    juce::ComboBox themeBox;

    juce::Component oscPage, mixPage;

    WaveDisplay waveA, waveB;
    FilterDisplay filterDisplay;
    juce::MidiKeyboardComponent keyboard;

    juce::Rectangle<int> keyboardFrame, hillsArea;

    SectionPanel oscAPanel { "OSC A", "B > A FM" };
    SectionPanel oscBPanel { "OSC B", "A > B FM" };
    SectionPanel filterPanel { "VOICE FILTER", "LOW PASS" };
    SectionPanel ampPanel { "AMP ENV", "ADSR" };
    SectionPanel filterEnvPanel { "FILTER ENV", "ADSR" };
    SectionPanel unisonPanel { "UNISON", "VOICES" };
    SectionPanel outPanel { "OUTPUT", "MASTER" };

    SectionPanel gateCard { "SPECTRAL GATE" };
    SectionPanel filterCard { "FILTER" };
    SectionPanel phaserCard { "PHASER" };
    SectionPanel chorusCard { "CHORUS" };
    SectionPanel distCard { "DISTORTION" };
    SectionPanel eqCard { "EQ" };
    SectionPanel compCard { "COMPRESSOR" };
    SectionPanel delayCard { "DELAY" };
    SectionPanel reverbCard { "REVERB" };

    juce::ComboBox waveFxA, waveFxB, filterModeBox, distModeBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>
        waveFxAAttach, waveFxBAttach, filterModeAttach, distModeAttach;

    juce::ToggleButton multiBandButton { "MULTI-BAND" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> multiBandAttach;

    juce::Label waveFxLabelA, waveFxLabelB;
    KnobWithLabel knobs[numKnobs];

    Page currentPage = Page::osc;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WispEditor)
};
