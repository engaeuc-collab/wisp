#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include "MixEffects.h"
#include "SynthEngine.h"

#include <array>
#include <functional>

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
/** Flat page tab for the OSC / FX pages. */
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
/** Small themed on/off switch. */
class PowerButton final : public juce::Button
{
public:
    PowerButton();

    void paintButton (juce::Graphics&, bool isMouseOver, bool isMouseDown) override;

    void setTheme (const Theme& newTheme) { theme = newTheme; repaint(); }

private:
    Theme theme;
};

/** Small X button that removes an effect. */
class CloseButton final : public juce::Button
{
public:
    CloseButton();

    void paintButton (juce::Graphics&, bool isMouseOver, bool isMouseDown) override;

    void setTheme (const Theme& newTheme) { theme = newTheme; repaint(); }

private:
    Theme theme;
};

/** The wide "+ ADD FX" bar at the top of the rack. A click opens the menu. */
class AddEffectButton final : public juce::Button
{
public:
    AddEffectButton();

    void paintButton (juce::Graphics&, bool isMouseOver, bool isMouseDown) override;

    void setTheme (const Theme& newTheme) { theme = newTheme; repaint(); }

private:
    Theme theme;
};

//==============================================================================
/** One row of the FX rack: effect name, bypass and remove.

    A click selects the effect. A drag moves the row up or down; the editor
    shows a line where the row will land.
*/
class EffectRow final : public juce::Component
{
public:
    EffectRow (int rowIndex, int effectType, const juce::String& effectName);

    void paint (juce::Graphics&) override;
    void resized() override;

    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    void setTheme (const Theme&);
    void setSelected (bool isSelected);
    void setDragging (bool isDragging);
    void setRowIndex (int newIndex) { index = newIndex; }

    int getEffectType() const noexcept { return type; }

    static constexpr int rowHeight = 30;

    PowerButton bypassButton;
    CloseButton removeButton;

    std::function<void(int)> onSelect;
    std::function<void(int, float)> onDragTo;
    std::function<void(int)> onDrop;
    std::function<void(int)> onRemove;

private:
    int index = 0, type = 0;
    juce::String effectName;
    Theme theme;
    bool selected = false, dragging = false;
    float dragStartY = 0.0f;
    bool dragMoved = false;
};

//==============================================================================
/** Thin line that shows where a dragged effect will land. */
class DropMarker final : public juce::Component
{
public:
    void paint (juce::Graphics&) override;

    void setTheme (const Theme& newTheme) { colour = newTheme.accent; repaint(); }

private:
    juce::Colour colour { 0xffa8d08d };
};

//==============================================================================
/** Background of the FX page: the rack panel and the effect detail panel. */
class FxChrome final : public juce::Component
{
public:
    void paint (juce::Graphics&) override;

    void setTheme (const Theme& newTheme);
    void setFrames (juce::Rectangle<int> rackFrame, juce::Rectangle<int> detailFrame);
    void setTitle (juce::String newTitle);

    static constexpr int rackHeaderHeight = 30;
    static constexpr int detailHeaderHeight = 34;

private:
    Theme theme;
    juce::Rectangle<int> rack, detail;
    juce::String title;
};

//==============================================================================
/** Wavetable picture with a display-only wave effect.

    The picture moves all the time: the wave flows, the glow pulses, the depth
    frames breathe and light rings turn behind the wave.
*/
class WaveDisplay final : public juce::Component,
                          private juce::Timer
{
public:
    WaveDisplay (WispProcessor&, const char* shapeParamId, const char* waveFxParamId,
                 const char* onParamId);

    void paint (juce::Graphics&) override;

    void setTheme (const Theme& newTheme) { theme = newTheme; repaint(); }

private:
    void timerCallback() override;

    WispProcessor& processor;
    const char* shapeId;
    const char* fxId;
    const char* onId;
    Theme theme;
    double animation = 0.0;
};

//==============================================================================
/** Curve of the voice filter. Click it to pick another filter shape. */
class FilterDisplay final : public juce::Component,
                            private juce::Timer
{
public:
    explicit FilterDisplay (WispProcessor&);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

    void setTheme (const Theme& newTheme) { theme = newTheme; repaint(); }

    /** Called when the user clicks the curve. */
    std::function<void()> onSelectMode;

private:
    void timerCallback() override;

    WispProcessor& processor;
    Theme theme;
    float lastCutoff = -1.0f, lastResonance = -1.0f;
    int lastMode = -1, lastOn = -1;
};

//==============================================================================
/** The LFO curve. Double click to add a point, double click a point to remove
    it. Drag a point to move it. */
class LfoDisplay final : public juce::Component,
                         private juce::Timer
{
public:
    explicit LfoDisplay (WispProcessor&);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    void setTheme (const Theme& newTheme) { theme = newTheme; repaint(); }

private:
    void timerCallback() override;
    juce::Rectangle<float> curveArea() const;
    juce::Point<float> pointPosition (const LfoPoint&) const;
    int findPoint (juce::Point<float>) const;
    void storeShape();

    WispProcessor& processor;
    Theme theme;
    LfoShape shape;
    int dragIndex = -1;
    int lastVersion = -1;
    float lastPhase = -1.0f;
};

//==============================================================================
/** Shows the arp clock and the held pattern. */
class ArpDisplay final : public juce::Component,
                         private juce::Timer
{
public:
    explicit ArpDisplay (WispProcessor&);

    void paint (juce::Graphics&) override;

    void setTheme (const Theme& newTheme) { theme = newTheme; repaint(); }

private:
    void timerCallback() override;

    WispProcessor& processor;
    Theme theme;
    int lastStep = -1;
};

//==============================================================================
class WispEditor final : public juce::AudioProcessorEditor,
                         private juce::Timer,
                         public juce::FileDragAndDropTarget
{
public:
    explicit WispEditor (WispProcessor&);
    ~WispEditor() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

private:
    enum class Page { osc, arp, fx };

    void setupKnob (int index, juce::Component& parent);
    void placeKnobRow (juce::Rectangle<int> area, int firstKnob, int count, int knobSize);

    // Wavetable loading.
    void chooseWavetable();
    void loadWavetable (const juce::File&);
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray& files, int, int) override;

    void showPage (Page page);
    void layoutOscPage (juce::Rectangle<int> area);
    void layoutArpPage (juce::Rectangle<int> area);
    void layoutFxPage (juce::Rectangle<int> area);
    void updateLfoControls();

    // The FX rack.
    void readChainFromParams();
    void writeChainToParams();
    bool chainContains (int type) const;
    void rebuildRows();
    void layoutRows();
    void scheduleRebuild();
    void selectEffect (int type);
    void updateDetail();
    void showAddMenu();
    void addEffect (int type);
    void removeEffect (int index);
    void moveChain (int from, int to);
    void dragOver (int from, float screenY);
    void finishDrag (int from);

    void setThemeIndex (int index, bool animate);
    void applyTheme (const Theme& theme);
    void selectProgram (int index);
    void savePresetFile();
    void loadPresetFile();
    void timerCallback() override;

    static constexpr int numKnobs = 73;
    static constexpr int firstArpKnob = 34;  // arp knobs follow the OSC page ones
    static constexpr int firstFxKnob = 37;   // FX knobs follow the arp ones
    static constexpr int numThemes = 4;
    static constexpr int maxRack = FxRack::numTypes;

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
    TabButton arpTab { "ARP" };
    TabButton fxTab { "FX" };
    juce::ComboBox themeBox;

    juce::Label presetLabel;
    juce::ComboBox presetBox;
    juce::TextButton prevPreset { "<" }, nextPreset { ">" };
    std::unique_ptr<juce::FileChooser> presetChooser;

    juce::Component oscPage, arpPage, fxPage;

    WaveDisplay waveA, waveB, waveC;
    FilterDisplay filterDisplay;
    ArpDisplay arpDisplay;
    juce::MidiKeyboardComponent keyboard;

    juce::Rectangle<int> keyboardFrame, hillsArea;

    SectionPanel oscAPanel { "OSC A", "B > A FM" };
    SectionPanel oscBPanel { "OSC B", "A > B FM" };
    SectionPanel oscCPanel { "OSC C", "AUX" };
    SectionPanel filterPanel { "FILTER", "" };
    SectionPanel ampPanel { "AMP ENV", "ADSR" };
    SectionPanel lfoPanel { "LFO", "" };
    SectionPanel unisonPanel { "UNISON", "VOICES" };
    SectionPanel outPanel { "OUTPUT", "MASTER" };
    SectionPanel arpPanel { "ARPEGGIATOR", "TEMPO SYNC" };

    // FX page.
    FxChrome fxChrome;
    AddEffectButton addEffectButton;
    DropMarker dropMarker;
    std::array<std::unique_ptr<EffectRow>, maxRack> rows;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>,
               maxRack> rowBypassAttach;

    int chain[maxRack] {};
    int chainLength = 0;
    int selectedType = -1;
    int dragFrom = -1, dropTarget = -1;
    bool rebuildPending = false;

    juce::Rectangle<int> fxListFrame, fxDetailFrame;

    juce::ComboBox waveFxA, waveFxB, waveFxC, filterModeBox, distModeBox, filterTypeBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>
        waveFxAAttach, waveFxBAttach, waveFxCAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>
        filterModeAttach, distModeAttach, filterTypeAttach;

    juce::ComboBox arpModeBox, arpRateBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>
        arpModeAttach, arpRateAttach;
    juce::Label arpModeLabel, arpRateLabel;

    juce::TextButton loadWavButton { "LOAD WAV" };
    juce::TextButton resetWavButton { "RESET" };
    std::unique_ptr<juce::FileChooser> wavChooser;
    bool fileDragActive = false;

    LfoDisplay lfoDisplay;
    juce::ComboBox lfoModeBox, lfoDivBox, lfoFeelBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>
        lfoModeAttach, lfoDivAttach, lfoFeelAttach;
    juce::ToggleButton lfoSyncButton { "BPM SYNC" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> lfoSyncAttach;

    juce::ToggleButton multiBandButton { "MULTI-BAND" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> multiBandAttach;

    PowerButton oscAOn, oscBOn, oscCOn, voiceFilterOn, arpOn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        oscAOnAttach, oscBOnAttach, oscCOnAttach, voiceFilterOnAttach, arpOnAttach;

    juce::Label waveFxLabelA, waveFxLabelB, waveFxLabelC;
    KnobWithLabel knobs[numKnobs];

    Page currentPage = Page::osc;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WispEditor)
};
