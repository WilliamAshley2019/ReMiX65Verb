#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

// ==================== Custom LookAndFeel ====================
class RMX16LookAndFeel : public juce::LookAndFeel_V4
{
public:
    RMX16LookAndFeel();

    // Machined metal rotary knob
    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h,
        float sliderPos, float startAngle, float endAngle, juce::Slider&) override;

    // Hardware-style linear slider (for internal use if needed)
    void drawLinearSlider(juce::Graphics&, int x, int y, int w, int h,
        float sliderPos, float minSliderPos, float maxSliderPos,
        const juce::Slider::SliderStyle, juce::Slider&) override;

    juce::Font getLabelFont(juce::Label&) override;
    juce::Font getTextButtonFont(juce::TextButton&, int) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&,
        const juce::Colour& bg, bool highlighted, bool down) override;
    void drawComboBox(juce::Graphics&, int w, int h, bool down,
        int bx, int by, int bw, int bh, juce::ComboBox&) override;
    void drawPopupMenuBackground(juce::Graphics&, int w, int h) override;
    void drawPopupMenuItem(juce::Graphics&, const juce::Rectangle<int>&,
        bool isSeparator, bool isActive, bool isHighlighted,
        bool isTicked, bool hasSubMenu,
        const juce::String& text, const juce::String& shortcut,
        const juce::Drawable* icon, const juce::Colour* textColour) override;
};

// ==================== VFD Display ====================
// Vacuum Fluorescent Display — blue-green phosphor glow on dark glass
class VFDDisplay : public juce::Component
{
public:
    void setProgram(int index, const juce::String& name);
    void setParamLabel(const juce::String& label, float value);
    void paint(juce::Graphics&) override;

private:
    int    programIndex = 0;
    juce::String programName = "AMBIENCE";
    juce::String paramLabel;
    float  paramValue = 0.0f;
    bool   showParam  = false;
    int    blinkCount = 0;
};

// ==================== LED Strip Meter ====================
// Circular LEDs: green (x4) → yellow (x2) → amber (x1) → red (x1)
class LEDMeter : public juce::Component, public juce::Timer
{
public:
    LEDMeter(RMX16AudioProcessor& p);
    ~LEDMeter() override;
    void paint(juce::Graphics&) override;
    void timerCallback() override;

private:
    RMX16AudioProcessor& processor;
    float currentLevel = 0.0f;
};

// ==================== Numpad ====================
// Direct program entry 1-8 (matching original hardware numeric recall)
class NumpadComponent : public juce::Component
{
public:
    std::function<void(int)> onProgramSelected;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    int  getButtonAt(juce::Point<int> pt) const;

private:
    int pressedButton = -1;
};

// ==================== Hardware Button Row ====================
// The original parameter-select buttons: PROGRAM, DECAY, PRE, LO, HI, MIX, IN
// plus UP / DOWN arrows — clicking selects the active parameter for the knob
class ParamSelectBar : public juce::Component
{
public:
    enum class Param { Program, Decay, Pre, Lo, Hi, Mix, In, Count };
    std::function<void(Param)>    onParamSelected;
    std::function<void(bool)>     onUpDown;  // true=up, false=down

    ParamSelectBar();
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseUp  (const juce::MouseEvent&) override;

    void setActiveParam(Param p) { activeParam=p; repaint(); }

private:
    Param activeParam = Param::Program;
    int   pressedBtn  = -1;

    struct Btn { juce::String label; juce::Rectangle<int> bounds; };
    std::vector<Btn> buttons;
    juce::Rectangle<int> upBtn, downBtn;
    void buildLayout();
};

// ==================== Rack Screw ====================
class RackScrew : public juce::Component
{
public:
    RackScrew(float angleDeg = 0.f) : angle(angleDeg) {}
    void paint(juce::Graphics&) override;
private:
    float angle;
};

// ==================== Main Editor ====================
class RMX16AudioProcessorEditor : public juce::AudioProcessorEditor,
                                   public juce::Timer
{
public:
    RMX16AudioProcessorEditor(RMX16AudioProcessor&);
    ~RMX16AudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;

    // Called by NumpadComponent
    void selectProgram(int index);
    // Called by ParamSelectBar arrows
    void nudgeActiveParam(bool up);

private:
    RMX16AudioProcessor& audioProcessor;
    RMX16LookAndFeel rmxLF;

    // ---- Display & meters ----
    VFDDisplay  vfdDisplay;
    LEDMeter    ledMeter;

    // ---- Program selector (hidden ComboBox — driven by Numpad & buttons) ----
    juce::ComboBox programSelector;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> programAtt;

    // ---- Knobs ----
    juce::Slider preDelayKnob, decayKnob, dampingKnob,
                 gateTimeKnob, dryWetKnob, lofiKnob, widthKnob;
    juce::Label  preDelayLabel, decayLabel, dampingLabel,
                 gateTimeLabel, dryWetLabel, lofiLabel, widthLabel;

    using Att = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<Att> preDelayAtt, decayAtt, dampingAtt,
                         gateTimeAtt, dryWetAtt, lofiAtt, widthAtt;

    // ---- Numpad & param bar ----
    NumpadComponent  numpad;
    ParamSelectBar   paramBar;

    // ---- Rack screws (decorative) ----
    RackScrew screwTL, screwTR, screwBL, screwBR;

    // ---- Toggle ----
    juce::ToggleButton cleanModeToggle;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> cleanModeAtt;

    // Currently active parameter for Up/Down nudge
    ParamSelectBar::Param activeParam = ParamSelectBar::Param::Decay;

    void setupKnob(juce::Slider& k, juce::Label& lbl, const juce::String& text);
    void updateVFD();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RMX16AudioProcessorEditor)
};
