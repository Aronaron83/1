#pragma once
#include "PluginProcessor.h"

namespace earo
{
    const juce::Colour bg     { 0xff02060c };
    const juce::Colour card   { 0xff08131e };
    const juce::Colour panel  { 0xff0a1624 };
    const juce::Colour inset  { 0xff020710 };
    const juce::Colour border { 0xff0e3a5c };
    const juce::Colour cyan   { 0xff00e5ff };
    const juce::Colour text   { 0xffe6f7ff };
    const juce::Colour dim    { 0xff6f8d9c };
    const juce::Colour highlight { 0xff8af3ff };
    const juce::Colour recordingAccent { 0xffff6b8a };

    // letter-spaced UI font, like the wide labels in the design
    inline juce::Font ui (float h, bool bold = true, float kern = 0.08f)
    {
        juce::Font f (h, bold ? juce::Font::bold : juce::Font::plain);
        f.setExtraKerningFactor (kern);
        return f;
    }
    inline float textWidth (const juce::Font& f, const juce::String& s)
    {
        juce::GlyphArrangement ga;
        ga.addLineOfText (f, s, 0.f, 0.f);
        return ga.getBoundingBox (0, -1, true).getWidth();
    }
}

class EaroLook : public juce::LookAndFeel_V4
{
public:
    EaroLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return earo::ui (12.f, true, 0.04f); }
    juce::Font getLabelFont (juce::Label& l) override { return l.getFont(); }
};

// Segmented switch bound to a choice parameter (used for BACKVERB: CLASSIC | BUILD | +WORD)
class SegSwitch : public juce::Component, public juce::SettableTooltipClient
{
public:
    SegSwitch (juce::RangedAudioParameter& prm, juce::StringArray labelsIn)
        : labels (std::move (labelsIn)),
          attach (prm, [this] (float v) { index = juce::roundToInt (v); repaint(); })
    { attach.sendInitialUpdate(); }
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    juce::StringArray labels;
    int index = 0;
private:
    juce::ParameterAttachment attach;
};

// BACKVERB mode switch: CLASSIC | BUILD (two-state toggle, used for CURRENT | ORIGINAL)
class ModeSwitch : public juce::ToggleButton
{
public:
    ModeSwitch (juce::String leftText = "CLASSIC", juce::String rightText = "BUILD")
        : juce::ToggleButton ("Mode switch"), left (leftText), right (rightText) { setClickingTogglesState (false); }
    juce::String left, right;
    void paintButton (juce::Graphics&, bool over, bool down) override;
    void clicked() override {}
    void mouseUp (const juce::MouseEvent& e) override;
};

// Small gear icon button (settings menu)
class GearButton : public juce::Button
{
public:
    GearButton() : juce::Button ("Settings") {}
    void paintButton (juce::Graphics&, bool over, bool down) override;
};

// "DRAG TO DAW": drag the rendered WAV straight into the FL Studio playlist
class DragButton : public juce::TextButton
{
public:
    explicit DragButton (StutterVoxProcessor& p) : juce::TextButton ("DRAG TO DAW"), proc (p) {}
    void mouseDown (const juce::MouseEvent& e) override { wasDragged = false; juce::TextButton::mouseDown (e); }
    void mouseDrag (const juce::MouseEvent&) override;
    bool takeDragged() { const bool d = wasDragged; wasDragged = false; return d; }
private:
    StutterVoxProcessor& proc;
    bool dragging = false, wasDragged = false;
};

class StutterVoxEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit StutterVoxEditor (StutterVoxProcessor&);
    ~StutterVoxEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    // selecting a range in the display
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { setMouseCursor (juce::MouseCursor::NormalCursor); }
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    // drop an audio file into the plugin instead of recording
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropHover = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dropHover = false; repaint(); }
    void filesDropped (const juce::StringArray& files, int x, int y) override;

private:
    bool dropHover = false;
    enum class DragMode { none, create, left, right, move };
    juce::Rectangle<float> waveInner() const { return waveArea.withTrimmedTop (26).withTrimmedBottom (10).reduced (14, 0).toFloat(); }
    double fracAt (float x) const;
    float  xOf (double frac) const;
    DragMode hitTest (juce::Point<int> pos) const;

    void timerCallback() override;
    struct Knob { juce::Slider s; juce::Label l; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> a; };
    void setupKnob (Knob&, const char* id, const char* label);

    StutterVoxProcessor& proc;
    EaroLook look;
    juce::TextButton capture { "CAPTURE" }, playWord { "PLAY WORD" }, preview { "PREVIEW" };
    DragButton drag { proc };
    GearButton gear;
    juce::ToggleButton fxOn[3];
    std::unique_ptr<SegSwitch> verbMode;      // BACKVERB: CLASSIC | BUILD | +WORD
    ModeSwitch soundMode { "CURRENT", "ORIGINAL" };      // CURRENT = this plugin's sound, ORIGINAL = matches the reference tool
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> soundModeA;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> fxOnA[3];
    juce::Rectangle<int> sourceArea;
    juce::ComboBox repeats, rate;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> repA, rateA;
    Knob fadeIn, pan, output, chorus, chorusMix, phone, phoneMix, verb, verbMix;
    juce::Rectangle<int> waveArea, fxCards[3];
    std::vector<float> scope, wavePeaks, wetPeaks;
    juce::String wetKey, pendingKey; int wetCols = 0; juce::uint32 keyChangedAt = 0;
    bool showingWet = false;
    bool resultView = false;      // after PREVIEW: the display shows only the edited result until you click into it
    int peaksVersion = -1, peaksCols = 0;
    double view0 = 0.0, view1 = 1.0, peaksV0 = -1.0, peaksV1 = -1.0;     // visible part of the word (zoom)
    DragMode dragMode = DragMode::none;
    bool dragMoved = false;
    double dragAnchor = 0.0, dragSelA = 0.0, dragSelB = 1.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StutterVoxEditor)
};
