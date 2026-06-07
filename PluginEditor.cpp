#include "PluginProcessor.h"
#include "PluginEditor.h"

// ============================================================
// Colours & helpers
// ============================================================
namespace RMXColour
{
    const juce::Colour chassis      { 0xff1a1a1a };   // matte black panel
    const juce::Colour rackEar      { 0xff2e2e2e };   // dark gunmetal rack ear
    const juce::Colour rackEarLight { 0xff404040 };   // brushed highlight
    const juce::Colour vfdGlass     { 0xff0a0f0a };   // near-black tinted glass
    const juce::Colour vfdGlow      { 0xff1affb2 };   // VFD blue-green phosphor
    const juce::Colour vfdDim       { 0xff0d7a55 };   // unlit segment
    const juce::Colour ledGreen     { 0xff00ff44 };
    const juce::Colour ledYellow    { 0xffffcc00 };
    const juce::Colour ledAmber     { 0xffff8800 };
    const juce::Colour ledRed       { 0xffff2200 };
    const juce::Colour ledOff       { 0xff1a1a1a };
    const juce::Colour btnFace      { 0xff2a2a2a };
    const juce::Colour btnActive    { 0xff1a3a2a };
    const juce::Colour btnText      { 0xffaaffcc };
    const juce::Colour btnBorder    { 0xff3a5a3a };
    const juce::Colour knobRim      { 0xff555555 };
    const juce::Colour knobBody     { 0xff333333 };
    const juce::Colour knobHighlight{ 0xff707070 };
    const juce::Colour labelText    { 0xff88ccaa };
    const juce::Colour screwMetal   { 0xff4a4a4a };
}

static juce::Font vfdFont(float size)
{
    // DS-Digital or fallback monospace — gives the 7-segment VFD feel
    return juce::Font(juce::FontOptions()
        .withName("Courier New")
        .withStyle("Bold")
        .withHeight(size));
}

static juce::Font panelFont(float size)
{
    return juce::Font(juce::FontOptions()
        .withName("Courier New")
        .withStyle("Bold")
        .withHeight(size));
}

// ============================================================
// RMX16LookAndFeel
// ============================================================
RMX16LookAndFeel::RMX16LookAndFeel()
{
    setColour(juce::Slider::rotarySliderFillColourId,  RMXColour::vfdGlow);
    setColour(juce::Slider::rotarySliderOutlineColourId, RMXColour::knobRim);
    setColour(juce::Slider::thumbColourId,             RMXColour::vfdGlow);
    setColour(juce::Label::textColourId,               RMXColour::labelText);
    setColour(juce::ComboBox::backgroundColourId,      RMXColour::btnFace);
    setColour(juce::ComboBox::textColourId,            RMXColour::vfdGlow);
    setColour(juce::ComboBox::outlineColourId,         RMXColour::btnBorder);
    setColour(juce::ComboBox::arrowColourId,           RMXColour::vfdGlow);
    setColour(juce::PopupMenu::backgroundColourId,     RMXColour::chassis.brighter(0.1f));
    setColour(juce::PopupMenu::textColourId,           RMXColour::vfdGlow);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, RMXColour::btnActive);
    setColour(juce::PopupMenu::highlightedTextColourId, RMXColour::vfdGlow.brighter(0.3f));
    setColour(juce::ToggleButton::textColourId,        RMXColour::labelText);
    setColour(juce::ToggleButton::tickColourId,        RMXColour::vfdGlow);
    setColour(juce::ToggleButton::tickDisabledColourId,RMXColour::vfdDim);
}

void RMX16LookAndFeel::drawRotarySlider(juce::Graphics& g,
    int x, int y, int width, int height,
    float sliderPos, float startAngle, float endAngle, juce::Slider& /*slider*/)
{
    const float cx = x + width  * 0.5f;
    const float cy = y + height * 0.5f;
    const float outerR = juce::jmin(width, height) * 0.5f - 3.0f;
    const float innerR = outerR * 0.68f;

    // Outer detent ring
    g.setColour(RMXColour::chassis.brighter(0.05f));
    g.fillEllipse(cx - outerR - 2, cy - outerR - 2, (outerR + 2) * 2, (outerR + 2) * 2);

    // Tick marks
    int numTicks = 11;
    g.setColour(juce::Colour(0xff3a3a3a));
    for (int i = 0; i <= numTicks; ++i)
    {
        float frac = (float)i / numTicks;
        float a = startAngle + frac * (endAngle - startAngle);
        float r1 = outerR - 1.0f, r2 = outerR + 2.0f;
        g.drawLine(cx + std::sin(a) * r1, cy - std::cos(a) * r1,
                   cx + std::sin(a) * r2, cy - std::cos(a) * r2, 1.2f);
    }

    // Knob body — metallic gradient
    juce::ColourGradient bodyGrad(
        RMXColour::knobHighlight, cx - innerR * 0.4f, cy - innerR * 0.4f,
        RMXColour::knobBody.darker(0.4f), cx + innerR * 0.4f, cy + innerR * 0.4f,
        true);
    g.setGradientFill(bodyGrad);
    g.fillEllipse(cx - innerR, cy - innerR, innerR * 2, innerR * 2);

    // Rim highlight
    g.setColour(RMXColour::knobRim);
    g.drawEllipse(cx - innerR, cy - innerR, innerR * 2, innerR * 2, 1.5f);

    // Indicator line (white, glowing)
    float angle = startAngle + sliderPos * (endAngle - startAngle);
    float lineInner = innerR * 0.35f;
    float lineOuter = innerR * 0.85f;
    // Glow layer
    g.setColour(RMXColour::vfdGlow.withAlpha(0.3f));
    g.drawLine(cx + std::sin(angle) * lineInner, cy - std::cos(angle) * lineInner,
               cx + std::sin(angle) * lineOuter, cy - std::cos(angle) * lineOuter, 3.5f);
    // Core line
    g.setColour(juce::Colours::white);
    g.drawLine(cx + std::sin(angle) * lineInner, cy - std::cos(angle) * lineInner,
               cx + std::sin(angle) * lineOuter, cy - std::cos(angle) * lineOuter, 1.5f);

    // Center dot
    g.setColour(RMXColour::knobHighlight);
    g.fillEllipse(cx - 2.5f, cy - 2.5f, 5.f, 5.f);
}

void RMX16LookAndFeel::drawLinearSlider(juce::Graphics& g, int x, int y, int w, int h,
    float pos, float /*minPos*/, float /*maxPos*/,
    const juce::Slider::SliderStyle style, juce::Slider& s)
{
    LookAndFeel_V4::drawLinearSlider(g, x, y, w, h, pos, 0, 0, style, s);
}

juce::Font RMX16LookAndFeel::getLabelFont(juce::Label&)
{
    return panelFont(11.0f);
}

juce::Font RMX16LookAndFeel::getTextButtonFont(juce::TextButton&, int /*height*/)
{
    return panelFont(10.5f);
}

void RMX16LookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& btn,
    const juce::Colour& /*bg*/, bool highlighted, bool down)
{
    auto b = btn.getLocalBounds().toFloat().reduced(1.f);
    bool active = btn.getToggleState();

    juce::Colour face = active ? RMXColour::btnActive : RMXColour::btnFace;
    if (highlighted) face = face.brighter(0.12f);
    if (down)        face = face.darker(0.2f);

    g.setColour(face);
    g.fillRoundedRectangle(b, 3.f);
    g.setColour(active ? RMXColour::vfdGlow.withAlpha(0.8f) : RMXColour::btnBorder);
    g.drawRoundedRectangle(b, 3.f, 1.f);

    if (active)
    {
        // Subtle inner glow
        g.setColour(RMXColour::vfdGlow.withAlpha(0.08f));
        g.fillRoundedRectangle(b.reduced(2.f), 2.f);
    }
}

void RMX16LookAndFeel::drawComboBox(juce::Graphics& g, int w, int h,
    bool /*isDown*/, int bx, int by, int bw, int bh, juce::ComboBox& box)
{
    g.setColour(RMXColour::btnFace);
    g.fillRoundedRectangle(0, 0, (float)w, (float)h, 3.f);
    g.setColour(RMXColour::btnBorder);
    g.drawRoundedRectangle(0.5f, 0.5f, w - 1.f, h - 1.f, 3.f, 1.f);

    // Arrow
    juce::Path arrow;
    float ax = bx + bw * 0.5f, ay = by + bh * 0.5f;
    arrow.addTriangle(ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
    g.setColour(RMXColour::vfdGlow);
    g.fillPath(arrow);
    juce::ignoreUnused(box);
}

void RMX16LookAndFeel::drawPopupMenuBackground(juce::Graphics& g, int w, int h)
{
    g.setColour(RMXColour::chassis.brighter(0.08f));
    g.fillRect(0, 0, w, h);
    g.setColour(RMXColour::btnBorder);
    g.drawRect(0, 0, w, h, 1);
}

void RMX16LookAndFeel::drawPopupMenuItem(juce::Graphics& g,
    const juce::Rectangle<int>& area,
    bool /*isSeparator*/, bool /*isActive*/, bool isHighlighted,
    bool isTicked, bool /*hasSubMenu*/,
    const juce::String& text, const juce::String& /*shortcut*/,
    const juce::Drawable* /*icon*/, const juce::Colour* /*textColour*/)
{
    if (isHighlighted)
    {
        g.setColour(RMXColour::btnActive);
        g.fillRect(area);
    }
    g.setColour(isHighlighted ? RMXColour::vfdGlow.brighter(0.2f) : RMXColour::vfdGlow.withAlpha(0.85f));
    g.setFont(panelFont(11.f));
    g.drawText(text, area.reduced(8, 0), juce::Justification::centredLeft);
    if (isTicked)
    {
        g.setColour(RMXColour::vfdGlow);
        g.fillEllipse((float)area.getRight() - 14.f, area.getCentreY() - 3.f, 6.f, 6.f);
    }
}

// ============================================================
// VFDDisplay
// ============================================================
void VFDDisplay::setProgram(int index, const juce::String& name)
{
    programIndex = index;
    programName  = name.toUpperCase();
    showParam = false;
    repaint();
}

void VFDDisplay::setParamLabel(const juce::String& label, float value)
{
    paramLabel = label;
    paramValue = value;
    showParam  = true;
    repaint();
}

void VFDDisplay::paint(juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();

    // Glass background with subtle grain
    g.setColour(RMXColour::vfdGlass);
    g.fillRoundedRectangle(b, 4.f);

    // Subtle scanline effect
    for (float yy = 2.f; yy < b.getHeight(); yy += 3.f)
    {
        g.setColour(juce::Colour(0xff000000).withAlpha(0.08f));
        g.fillRect(b.getX(), b.getY() + yy, b.getWidth(), 1.f);
    }

    // Border glow
    g.setColour(RMXColour::vfdGlow.withAlpha(0.25f));
    g.drawRoundedRectangle(b.reduced(0.5f), 4.f, 1.f);

    // Program number — large
    g.setFont(vfdFont(22.f));
    juce::String numStr = juce::String::formatted("%02d", programIndex + 1);
    // Dim unlit segments look
    g.setColour(RMXColour::vfdDim);
    g.drawText("88", (int)b.getX() + 6, (int)b.getY() + 4, 34, 30,
               juce::Justification::centredLeft);
    g.setColour(RMXColour::vfdGlow);
    g.drawText(numStr, (int)b.getX() + 6, (int)b.getY() + 4, 34, 30,
               juce::Justification::centredLeft);

    // Program name
    g.setFont(vfdFont(13.f));
    g.setColour(RMXColour::vfdDim.brighter(0.1f));
    // Ghost of widest text
    g.drawText("NONLIN 2", (int)b.getX() + 44, (int)b.getY() + 7, 100, 20,
               juce::Justification::centredLeft);
    g.setColour(RMXColour::vfdGlow);
    g.drawText(programName, (int)b.getX() + 44, (int)b.getY() + 7, 100, 20,
               juce::Justification::centredLeft);

    // Param readout (lower half)
    if (showParam)
    {
        g.setFont(vfdFont(10.f));
        g.setColour(RMXColour::vfdGlow.withAlpha(0.6f));
        juce::String valStr = juce::String(paramValue, 2);
        g.drawText(paramLabel + ": " + valStr,
                   (int)b.getX() + 6, (int)b.getBottom() - 16,
                   (int)b.getWidth() - 12, 14,
                   juce::Justification::centredLeft);
    }
}

// ============================================================
// LEDMeter
// ============================================================
LEDMeter::LEDMeter(RMX16AudioProcessor& p) : processor(p)
{
    startTimerHz(30);
}
LEDMeter::~LEDMeter() { stopTimer(); }

void LEDMeter::timerCallback()
{
    float target = processor.outputLevel.load(std::memory_order_relaxed);
    currentLevel = currentLevel * 0.75f + target * 0.25f;
    repaint();
}

void LEDMeter::paint(juce::Graphics& g)
{
    const int numLEDs = 8;
    const float diameter = juce::jmin(getWidth() / (float)numLEDs - 3.f, (float)getHeight() - 4.f);
    const float totalW   = numLEDs * (diameter + 3.f) - 3.f;
    float startX = (getWidth() - totalW) * 0.5f;
    float cy     = getHeight() * 0.5f;

    // LED threshold colours: green(4), yellow(2), amber(1), red(1)
    juce::Colour colours[8] = {
        RMXColour::ledGreen, RMXColour::ledGreen,
        RMXColour::ledGreen, RMXColour::ledGreen,
        RMXColour::ledYellow, RMXColour::ledYellow,
        RMXColour::ledAmber,
        RMXColour::ledRed
    };
    // Thresholds (normalised 0..1)
    float thresholds[8] = { 0.04f, 0.10f, 0.18f, 0.28f, 0.42f, 0.58f, 0.75f, 0.90f };

    for (int i = 0; i < numLEDs; ++i)
    {
        float lx = startX + i * (diameter + 3.f);
        float ly = cy - diameter * 0.5f;
        bool  lit = currentLevel >= thresholds[i];

        // Off background
        g.setColour(RMXColour::ledOff);
        g.fillEllipse(lx, ly, diameter, diameter);

        if (lit)
        {
            // Glow halo
            g.setColour(colours[i].withAlpha(0.25f));
            g.fillEllipse(lx - 2, ly - 2, diameter + 4, diameter + 4);
            // Core
            juce::ColourGradient cg(colours[i].brighter(0.4f),
                lx + diameter * 0.35f, ly + diameter * 0.35f,
                colours[i].darker(0.3f), lx + diameter, ly + diameter, true);
            g.setGradientFill(cg);
            g.fillEllipse(lx, ly, diameter, diameter);
        }

        // Rim
        g.setColour(lit ? colours[i].withAlpha(0.6f) : juce::Colour(0xff2a2a2a));
        g.drawEllipse(lx, ly, diameter, diameter, 0.8f);
    }
}

// ============================================================
// NumpadComponent
// ============================================================
void NumpadComponent::paint(juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour(RMXColour::chassis.brighter(0.04f));
    g.fillRoundedRectangle(b, 4.f);
    g.setColour(juce::Colour(0xff2a2a2a));
    g.drawRoundedRectangle(b.reduced(0.5f), 4.f, 1.f);

    // Label
    g.setFont(panelFont(8.f));
    g.setColour(RMXColour::labelText.withAlpha(0.5f));
    g.drawText("PROG SELECT", b.removeFromTop(12).toNearestInt(),
               juce::Justification::centred);

    // 8 buttons in 4x2 grid
    int bw = (getWidth() - 10) / 4;
    int bh = (getHeight() - 22) / 2;
    for (int i = 0; i < 8; ++i)
    {
        int col = i % 4, row = i / 4;
        juce::Rectangle<int> br(5 + col * bw, 14 + row * bh, bw - 2, bh - 2);
        bool pressed = (pressedButton == i);

        g.setColour(pressed ? RMXColour::btnActive.brighter(0.1f) : RMXColour::btnFace);
        g.fillRoundedRectangle(br.toFloat(), 2.f);
        g.setColour(pressed ? RMXColour::vfdGlow : RMXColour::btnBorder);
        g.drawRoundedRectangle(br.toFloat().reduced(0.5f), 2.f, 0.8f);

        g.setFont(panelFont(10.f));
        g.setColour(pressed ? RMXColour::vfdGlow : RMXColour::btnText.withAlpha(0.7f));
        g.drawText(juce::String(i + 1), br, juce::Justification::centred);
    }
}

int NumpadComponent::getButtonAt(juce::Point<int> pt) const
{
    int bw = (getWidth() - 10) / 4;
    int bh = (getHeight() - 22) / 2;
    for (int i = 0; i < 8; ++i)
    {
        int col = i % 4, row = i / 4;
        juce::Rectangle<int> br(5 + col * bw, 14 + row * bh, bw - 2, bh - 2);
        if (br.contains(pt)) return i;
    }
    return -1;
}

void NumpadComponent::mouseDown(const juce::MouseEvent& e)
{
    pressedButton = getButtonAt(e.getPosition());
    repaint();
}

void NumpadComponent::mouseUp(const juce::MouseEvent& e)
{
    int hit = getButtonAt(e.getPosition());
    if (hit >= 0 && hit == pressedButton && onProgramSelected)
        onProgramSelected(hit);
    pressedButton = -1;
    repaint();
}

// ============================================================
// ParamSelectBar
// ============================================================
ParamSelectBar::ParamSelectBar() { buildLayout(); }

void ParamSelectBar::buildLayout()
{
    buttons.clear();
    const char* labels[] = { "PROGRAM", "DECAY", "PRE", "LO", "HI", "MIX", "IN" };
    // Layout is done in paint/resized
    for (auto* l : labels)
        buttons.push_back({ l, {} });
}

void ParamSelectBar::paint(juce::Graphics& g)
{
    auto b = getLocalBounds();
    int numParams = (int)Param::Count;
    int btnW = (b.getWidth() - 44) / numParams;  // leave space for up/down
    int btnH = b.getHeight();

    // Draw param buttons
    for (int i = 0; i < numParams; ++i)
    {
        buttons[i].bounds = juce::Rectangle<int>(i * btnW, 0, btnW - 2, btnH);
        auto& br = buttons[i].bounds;
        bool active = ((int)activeParam == i);
        bool pressed = (pressedBtn == i);

        g.setColour(active ? RMXColour::btnActive : (pressed ? RMXColour::btnFace.brighter(0.1f) : RMXColour::btnFace));
        g.fillRoundedRectangle(br.toFloat(), 3.f);

        if (active)
        {
            // Green LED dot above active button
            g.setColour(RMXColour::ledGreen);
            g.fillEllipse((float)br.getCentreX() - 2.5f, 2.f, 5.f, 5.f);
            g.setColour(RMXColour::vfdGlow.withAlpha(0.6f));
            g.drawRoundedRectangle(br.toFloat().reduced(0.5f), 3.f, 1.f);
        }
        else
        {
            g.setColour(RMXColour::btnBorder);
            g.drawRoundedRectangle(br.toFloat().reduced(0.5f), 3.f, 0.8f);
        }

        g.setFont(panelFont(8.5f));
        g.setColour(active ? RMXColour::vfdGlow : RMXColour::btnText.withAlpha(0.65f));
        g.drawText(buttons[i].label, br.reduced(1), juce::Justification::centred);
    }

    // Up/Down arrow buttons
    int arrowX = numParams * btnW + 4;
    int arrowH = (btnH - 4) / 2;
    upBtn   = juce::Rectangle<int>(arrowX, 0,       38, arrowH);
    downBtn = juce::Rectangle<int>(arrowX, arrowH+2, 38, arrowH);

    for (bool isUp : { true, false })
    {
        auto& ar = isUp ? upBtn : downBtn;
        bool press = (pressedBtn == (isUp ? 100 : 101));
        g.setColour(press ? RMXColour::btnFace.brighter(0.15f) : RMXColour::btnFace);
        g.fillRoundedRectangle(ar.toFloat(), 2.f);
        g.setColour(RMXColour::btnBorder);
        g.drawRoundedRectangle(ar.toFloat().reduced(0.5f), 2.f, 0.8f);

        // Arrow symbol
        juce::Path arrow;
        float ax = ar.getCentreX(), ay = ar.getCentreY();
        if (isUp) arrow.addTriangle(ax - 5, ay + 3, ax + 5, ay + 3, ax, ay - 3);
        else       arrow.addTriangle(ax - 5, ay - 3, ax + 5, ay - 3, ax, ay + 3);
        g.setColour(RMXColour::btnText);
        g.fillPath(arrow);
    }
}

void ParamSelectBar::mouseDown(const juce::MouseEvent& e)
{
    auto pt = e.getPosition();
    int numParams = (int)Param::Count;
    int btnW = (getWidth() - 44) / numParams;

    for (int i = 0; i < numParams; ++i)
        if (buttons[i].bounds.contains(pt)) { pressedBtn = i; repaint(); return; }

    if (upBtn.contains(pt))   { pressedBtn = 100; repaint(); }
    if (downBtn.contains(pt)) { pressedBtn = 101; repaint(); }
}

void ParamSelectBar::mouseUp(const juce::MouseEvent& e)
{
    auto pt = e.getPosition();
    int numParams = (int)Param::Count;
    int btnW = (getWidth() - 44) / numParams;

    for (int i = 0; i < numParams; ++i)
        if (buttons[i].bounds.contains(pt) && pressedBtn == i)
        {
            activeParam = static_cast<Param>(i);
            if (onParamSelected) onParamSelected(activeParam);
            pressedBtn = -1; repaint(); return;
        }

    if (upBtn.contains(pt)   && pressedBtn == 100 && onUpDown) onUpDown(true);
    if (downBtn.contains(pt) && pressedBtn == 101 && onUpDown) onUpDown(false);
    pressedBtn = -1;
    repaint();
}

// ============================================================
// RackScrew
// ============================================================
void RackScrew::paint(juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    float cx = b.getCentreX(), cy = b.getCentreY();
    float r  = juce::jmin(b.getWidth(), b.getHeight()) * 0.5f - 1.f;

    // Body
    juce::ColourGradient cg(
        RMXColour::screwMetal.brighter(0.4f), cx - r*0.3f, cy - r*0.3f,
        RMXColour::screwMetal.darker(0.3f),   cx + r*0.3f, cy + r*0.3f, true);
    g.setGradientFill(cg);
    g.fillEllipse(cx - r, cy - r, r*2, r*2);

    g.setColour(juce::Colour(0xff222222));
    g.drawEllipse(cx - r, cy - r, r*2, r*2, 1.0f);

    // Phillips screwdriver slot
    g.setColour(juce::Colour(0xff1a1a1a));
    float sa = juce::MathConstants<float>::pi * angle / 180.f;
    float slotLen = r * 0.65f;
    g.drawLine(cx + std::cos(sa) * slotLen, cy + std::sin(sa) * slotLen,
               cx - std::cos(sa) * slotLen, cy - std::sin(sa) * slotLen, 1.5f);
    g.drawLine(cx + std::cos(sa + juce::MathConstants<float>::halfPi) * slotLen,
               cy + std::sin(sa + juce::MathConstants<float>::halfPi) * slotLen,
               cx - std::cos(sa + juce::MathConstants<float>::halfPi) * slotLen,
               cy - std::sin(sa + juce::MathConstants<float>::halfPi) * slotLen, 1.5f);
}

// ============================================================
// Editor — setup
// ============================================================
RMX16AudioProcessorEditor::RMX16AudioProcessorEditor(RMX16AudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p),
      ledMeter(p),
      screwTL(22.f), screwTR(67.f), screwBL(130.f), screwBR(315.f)
{
    setLookAndFeel(&rmxLF);

    // VFD + LED meter
    addAndMakeVisible(vfdDisplay);
    addAndMakeVisible(ledMeter);

    // Hidden combo — driven by numpad
    addChildComponent(programSelector);
    programSelector.addItemList(
        {"Ambience","Room","Hall 1","Hall 2","Plate","NonLin 1","NonLin 2","Reverse"}, 1);
    programAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        audioProcessor.apvts, "program", programSelector);

    // Knobs
    auto setupKnob_ = [this](juce::Slider& k, juce::Label& lbl, const juce::String& text)
    { setupKnob(k, lbl, text); };

    setupKnob_(preDelayKnob, preDelayLabel, "PRE DELAY");
    setupKnob_(decayKnob,    decayLabel,    "DECAY");
    setupKnob_(dampingKnob,  dampingLabel,  "DAMPING");
    setupKnob_(gateTimeKnob, gateTimeLabel, "GATE TIME");
    setupKnob_(dryWetKnob,   dryWetLabel,   "MIX");
    setupKnob_(lofiKnob,     lofiLabel,     "LO-FI");
    setupKnob_(widthKnob,    widthLabel,    "WIDTH");

    preDelayAtt = std::make_unique<Att>(audioProcessor.apvts, "preDelay",  preDelayKnob);
    decayAtt    = std::make_unique<Att>(audioProcessor.apvts, "decay",     decayKnob);
    dampingAtt  = std::make_unique<Att>(audioProcessor.apvts, "damping",   dampingKnob);
    gateTimeAtt = std::make_unique<Att>(audioProcessor.apvts, "gateTime",  gateTimeKnob);
    dryWetAtt   = std::make_unique<Att>(audioProcessor.apvts, "dryWet",    dryWetKnob);
    lofiAtt     = std::make_unique<Att>(audioProcessor.apvts, "lofi",      lofiKnob);
    widthAtt    = std::make_unique<Att>(audioProcessor.apvts, "width",     widthKnob);

    // Clean mode toggle
    addAndMakeVisible(cleanModeToggle);
    cleanModeToggle.setButtonText("CLEAN");
    cleanModeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        audioProcessor.apvts, "cleanMode", cleanModeToggle);

    // Numpad
    addAndMakeVisible(numpad);
    numpad.onProgramSelected = [this](int idx) { selectProgram(idx); };

    // Param select bar
    addAndMakeVisible(paramBar);
    paramBar.setActiveParam(ParamSelectBar::Param::Decay);
    paramBar.onParamSelected = [this](ParamSelectBar::Param p) {
        activeParam = p;
        // Update VFD to show current value of selected param
        updateVFD();
    };
    paramBar.onUpDown = [this](bool up) { nudgeActiveParam(up); };

    // Rack screws
    for (auto* s : { &screwTL, &screwTR, &screwBL, &screwBR })
        addAndMakeVisible(s);

    updateVFD();
    startTimerHz(10);

    setSize(720, 280);
}

RMX16AudioProcessorEditor::~RMX16AudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void RMX16AudioProcessorEditor::setupKnob(juce::Slider& k, juce::Label& lbl,
                                           const juce::String& text)
{
    addAndMakeVisible(k);
    k.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    k.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);

    addAndMakeVisible(lbl);
    lbl.setText(text, juce::dontSendNotification);
    lbl.setJustificationType(juce::Justification::centred);
    lbl.setFont(panelFont(9.0f));
    lbl.setColour(juce::Label::textColourId, RMXColour::labelText);

    // Show value in VFD when knob is touched
    k.onValueChange = [this, &k, text]()
    {
        vfdDisplay.setParamLabel(text, (float)k.getValue());
    };
}

void RMX16AudioProcessorEditor::timerCallback()
{
    // Keep VFD program name in sync
    int prog = audioProcessor.getCurrentProgram();
    vfdDisplay.setProgram(prog, audioProcessor.getProgramName(prog));
}

void RMX16AudioProcessorEditor::updateVFD()
{
    int prog = audioProcessor.getCurrentProgram();
    vfdDisplay.setProgram(prog, audioProcessor.getProgramName(prog));
}

void RMX16AudioProcessorEditor::selectProgram(int index)
{
    audioProcessor.setCurrentProgram(index);
    updateVFD();
}

void RMX16AudioProcessorEditor::nudgeActiveParam(bool up)
{
    auto nudge = [&](juce::Slider& s, float step) {
        double v = s.getValue();
        s.setValue(juce::jlimit(s.getMinimum(), s.getMaximum(),
                                v + (up ? step : -step)), juce::sendNotification);
    };

    switch (activeParam)
    {
        case ParamSelectBar::Param::Program:
        {
            int cur = audioProcessor.getCurrentProgram();
            int next = juce::jlimit(0, audioProcessor.getNumPrograms() - 1, cur + (up ? 1 : -1));
            selectProgram(next);
            break;
        }
        case ParamSelectBar::Param::Decay:    nudge(decayKnob,    0.1f); break;
        case ParamSelectBar::Param::Pre:      nudge(preDelayKnob, 1.0f); break;
        case ParamSelectBar::Param::Lo:       nudge(lofiKnob,     0.05f); break;
        case ParamSelectBar::Param::Hi:       nudge(dampingKnob,  0.05f); break;
        case ParamSelectBar::Param::Mix:      nudge(dryWetKnob,   0.05f); break;
        case ParamSelectBar::Param::In:       nudge(widthKnob,    0.05f); break;
        default: break;
    }
    updateVFD();
}

// ============================================================
// Paint — rack surround, brushed panel, branding
// ============================================================
void RMX16AudioProcessorEditor::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    const float earW = 36.f;

    // ---- Outer rack frame ----
    g.setColour(RMXColour::rackEar);
    g.fillRoundedRectangle(bounds, 6.f);

    // Rack ear highlight stripe
    juce::ColourGradient earGrad(
        RMXColour::rackEarLight, 0, 0,
        RMXColour::rackEar, earW, 0, false);
    g.setGradientFill(earGrad);
    g.fillRoundedRectangle(0, 0, earW, bounds.getHeight(), 6.f);
    g.setColour(RMXColour::rackEarLight.withAlpha(0.5f));
    g.fillRect(bounds.getWidth() - earW, 0.f, earW, bounds.getHeight());

    // Rack rail screw holes (top & bottom strips)
    g.setColour(juce::Colour(0xff151515));
    g.fillRect(earW, 0.f, bounds.getWidth() - 2.f * earW, 8.f);
    g.fillRect(earW, bounds.getHeight() - 8.f, bounds.getWidth() - 2.f * earW, 8.f);

    // ---- Centre matte black panel ----
    juce::Rectangle<float> panel(earW, 8.f,
                                  bounds.getWidth() - 2.f * earW,
                                  bounds.getHeight() - 16.f);

    // Subtle noise texture via layered rects
    g.setColour(RMXColour::chassis);
    g.fillRect(panel);

    // Very subtle grain — done with thin horizontal lines
    for (float yy = panel.getY() + 1.f; yy < panel.getBottom(); yy += 2.f)
    {
        float alpha = (std::fmod(yy * 7.3f + 1.f, 5.f) < 2.f) ? 0.018f : 0.008f;
        g.setColour(juce::Colours::white.withAlpha(alpha));
        g.fillRect(panel.getX(), yy, panel.getWidth(), 1.f);
    }

    // Panel border
    g.setColour(juce::Colour(0xff0a0a0a));
    g.drawRect(panel, 1.f);

    // ---- Branding ----
    g.setFont(panelFont(11.f));
    g.setColour(RMXColour::labelText.withAlpha(0.4f));
    g.drawText("AMS", (int)earW + 4, 12, 36, 14, juce::Justification::centredLeft);

    g.setFont(panelFont(16.f));
    g.setColour(RMXColour::vfdGlow.withAlpha(0.7f));
    g.drawText("ReMiX65Verb", (int)earW + 4, 24, 60, 18, juce::Justification::centredLeft);

    g.setFont(panelFont(7.5f));
    g.setColour(RMXColour::labelText.withAlpha(0.3f));
    g.drawText("DIGITAL REVERBERATION SYSTEM", (int)earW + 4, 43, 140, 10,
               juce::Justification::centredLeft);

    // Rack unit markers on ears
    g.setFont(panelFont(7.f));
    g.setColour(RMXColour::rackEarLight.withAlpha(0.6f));
    g.drawText("1U", 4, (int)(bounds.getHeight() * 0.5f) - 6, 28, 12,
               juce::Justification::centred);

    // Divider lines between sections
    g.setColour(juce::Colour(0xff2a2a2a));
    // Between VFD/numpad and knobs
    float divX = earW + 210.f;
    g.drawLine(divX, panel.getY() + 6, divX, panel.getBottom() - 6, 0.8f);
}

// ============================================================
// Resized — panel layout
// ============================================================
void RMX16AudioProcessorEditor::resized()
{
    const int W = getWidth(), H = getHeight();
    const int earW = 36;
    const int railH = 8;

    // Rack screws
    screwTL.setBounds(earW - 22, railH + 4,       16, 16);
    screwTR.setBounds(W - earW + 6, railH + 4,    16, 16);
    screwBL.setBounds(earW - 22, H - railH - 20,  16, 16);
    screwBR.setBounds(W - earW + 6, H - railH - 20, 16, 16);

    // Panel working area
    juce::Rectangle<int> panel(earW, railH, W - 2 * earW, H - 2 * railH);
    panel.reduce(6, 6);

    // --- Left column: VFD + LED meter + numpad + param bar ---
    auto left = panel.removeFromLeft(200);

    // Branding takes top 58px (drawn in paint)
    left.removeFromTop(58);

    // VFD display
    vfdDisplay.setBounds(left.removeFromTop(50));
    left.removeFromTop(4);

    // LED meter
    ledMeter.setBounds(left.removeFromTop(20));
    left.removeFromTop(6);

    // Numpad (4x2)
    numpad.setBounds(left.removeFromTop(62));
    left.removeFromTop(4);

    // Param select bar — spans bottom of left column
    paramBar.setBounds(left.removeFromTop(30));

    // --- Right: knobs in two rows ---
    panel.removeFromLeft(10); // gap

    const int knobSize  = 62;
    const int labelH    = 14;
    const int knobTotal = knobSize + labelH + 4;
    const int spacing   = (panel.getWidth() - 4 * knobSize) / 5;

    auto placeKnobCol = [&](juce::Slider& k, juce::Label& lbl,
                            juce::Rectangle<int>& area)
    {
        area.removeFromLeft(spacing);
        auto col = area.removeFromLeft(knobSize);
        lbl.setBounds(col.removeFromBottom(labelH));
        k.setBounds(col.withSizeKeepingCentre(knobSize, knobSize));
    };

    // Row 1 — pre delay, decay, damping, gate time
    auto row1 = panel.removeFromTop(knobTotal);
    placeKnobCol(preDelayKnob, preDelayLabel, row1);
    placeKnobCol(decayKnob,    decayLabel,    row1);
    placeKnobCol(dampingKnob,  dampingLabel,  row1);
    placeKnobCol(gateTimeKnob, gateTimeLabel, row1);

    panel.removeFromTop(8);

    // Row 2 — dry/wet, lofi, width + clean mode
    auto row2 = panel.removeFromTop(knobTotal);
    placeKnobCol(dryWetKnob, dryWetLabel, row2);
    placeKnobCol(lofiKnob,   lofiLabel,   row2);
    placeKnobCol(widthKnob,  widthLabel,  row2);

    row2.removeFromLeft(spacing);
    cleanModeToggle.setBounds(row2.removeFromLeft(knobSize + 10)
        .withSizeKeepingCentre(knobSize + 10, 20));
}
