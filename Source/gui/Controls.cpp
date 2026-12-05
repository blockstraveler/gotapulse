#include "Controls.h"

namespace gp
{
PanelLookAndFeel::PanelLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
    setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xee1a1a1a));
    setColour (juce::TooltipWindow::textColourId, juce::Colours::white);
    setColour (juce::TooltipWindow::outlineColourId, juce::Colours::white);
    setColourScheme ({ 0xff0a0a0a,   // window background
                       0xff1a1a1a,   // widget background
                       0xff111111,   // menu background
                       0xff4a4a4a,   // outline
                       0xffeeeeee,   // default text
                       0xff2e2e2e,   // default fill
                       0xff000000,   // highlighted text
                       0xffffffff,   // highlighted fill
                       0xffeeeeee }); // menu text
    setColour (juce::TextEditor::focusedOutlineColourId, juce::Colours::white);
    setColour (juce::TextButton::buttonColourId, juce::Colour (0xff1a1a1a));
    setColour (juce::TextButton::textColourOffId, juce::Colour (0xffeeeeee));
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff1a1a1a));
    setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff4a4a4a));
    setColour (juce::ComboBox::arrowColourId, juce::Colours::white);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colours::white);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::black);
    setColour (juce::BubbleComponent::backgroundColourId, juce::Colour (0xee111111));
    setColour (juce::BubbleComponent::outlineColourId, juce::Colours::white);
}

void PanelLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                         float startAngle, float endAngle, juce::Slider&)
{
    const auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (1.0f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();

    // skirt with tick marks
    g.setColour (juce::Colour (0xff2a2a2a));
    g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
    g.setColour (juce::Colours::white.withAlpha (0.55f));
    for (int i = 0; i <= 10; ++i)
    {
        const float a = startAngle + (endAngle - startAngle) * (float) i / 10.0f;
        const auto p1 = c.getPointOnCircumference (r * 0.86f, a);
        const auto p2 = c.getPointOnCircumference (r * 0.98f, a);
        g.drawLine ({ p1, p2 }, 1.0f);
    }
    // cap
    const float cr = r * 0.72f;
    juce::ColourGradient grad (juce::Colour (0xfff4f4f4), c.x - cr * 0.4f, c.y - cr * 0.5f,
                               juce::Colour (0xffbababa), c.x + cr * 0.6f, c.y + cr * 0.8f, true);
    g.setGradientFill (grad);
    g.fillEllipse (c.x - cr, c.y - cr, 2 * cr, 2 * cr);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawEllipse (c.x - cr, c.y - cr, 2 * cr, 2 * cr, 1.0f);
    // pointer
    const float a = startAngle + pos * (endAngle - startAngle);
    g.setColour (juce::Colour (0xff111111));
    g.drawLine ({ c.getPointOnCircumference (cr * 0.15f, a), c.getPointOnCircumference (cr * 0.95f, a) }, juce::jmax (2.0f, r * 0.12f));
}

Knob::Knob (juce::AudioProcessorValueTreeState& s, const juce::String& id)
    : attachment (s, id, *this)
{
    setSliderStyle (juce::Slider::RotaryVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    const float pi = juce::MathConstants<float>::pi;
    setRotaryParameters (7.0f * pi / 6.0f, 17.0f * pi / 6.0f, true); // 7 o'clock .. 5 o'clock
    setMouseDragSensitivity (220);
    setVelocityBasedMode (false);
    setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    setPopupDisplayEnabled (true, true, nullptr);
    if (auto* p = s.getParameter (id)) setTooltip (p->getName (64));
}

// ---------------------------------------------------------------------------
ToggleSwitch::ToggleSwitch (juce::RangedAudioParameter& p, juce::StringArray c, bool show)
    : param (p), captions (std::move (c)), showCaptions (show),
      attachment (p, [this] (float v) { index = juce::roundToInt (v); repaint(); })
{
    attachment.sendInitialUpdate();
    setTooltip (p.getName (64));
}

void ToggleSwitch::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    const int n = juce::jmax (2, captions.size());
    auto body = b.withSizeKeepingCentre (juce::jmin (b.getWidth(), 34.0f), 13.0f);
    if (showCaptions) body = body.withY (b.getY() + 1.0f);
    g.setColour (juce::Colour (0xff3a3a3a));
    g.fillRoundedRectangle (body, 6.0f);
    g.setColour (juce::Colours::white.withAlpha (0.8f));
    g.drawRoundedRectangle (body, 6.0f, 1.0f);
    const float t = (float) index / (float) (n - 1);
    const float lx = body.getX() + 6.0f + t * (body.getWidth() - 12.0f);
    g.setColour (juce::Colour (0xffe8e8e8));
    g.fillEllipse (lx - 5.0f, body.getCentreY() - 5.0f, 10.0f, 10.0f);
    g.setColour (juce::Colours::black);
    g.fillEllipse (lx - 2.0f, body.getCentreY() - 2.0f, 4.0f, 4.0f);

    if (showCaptions && captions.size() > 0)
    {
        g.setFont (juce::FontOptions (7.5f, juce::Font::bold));
        g.setColour (juce::Colours::white);
        auto cap = b.withTop (body.getBottom() + 1.0f);
        g.drawFittedText (captions[index], cap.toNearestInt(), juce::Justification::centredTop, 1);
    }
}

void ToggleSwitch::mouseDown (const juce::MouseEvent& e)
{
    const int n = juce::jmax (2, captions.size());
    int next;
    if (e.mods.isPopupMenu())
    {
        juce::PopupMenu m;
        for (int i = 0; i < n; ++i) m.addItem (i + 1, captions[i], true, i == index);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                         [this] (int r) { if (r > 0) attachment.setValueAsCompleteGesture ((float) (r - 1)); });
        return;
    }
    const float w = (float) getWidth();
    if (n <= 3) next = juce::jlimit (0, n - 1, (int) (e.position.x / w * n));
    else next = (index + 1) % n;
    if (next == index && n <= 3) next = (index + 1) % n;
    attachment.setValueAsCompleteGesture ((float) next);
}

// ---------------------------------------------------------------------------
SensorButton::SensorButton (Style s, juce::String l) : style (s), label (std::move (l)) {}

void SensorButton::setLatched (bool l)
{
    const bool before = pressed || latched;
    latched = l;
    if (before != (pressed || latched) && onChange) onChange (pressed || latched);
    repaint();
}

void SensorButton::mouseDown (const juce::MouseEvent& e)
{
    if (onClick) { onClick (e); return; }
    if (e.mods.isShiftDown() || e.mods.isPopupMenu()) { setLatched (! latched); return; }
    const bool before = pressed || latched;
    pressed = true;
    if (! before && onChange) onChange (true);
    repaint();
}

void SensorButton::mouseUp (const juce::MouseEvent&)
{
    if (onClick || ! pressed) return;
    pressed = false;
    if (! latched && onChange) onChange (false);
    repaint();
}

void SensorButton::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    const bool on = pressed || latched;
    const float glow = highlight ? highlight() : 0.0f;
    if (style == Plate)
    {
        juce::ColourGradient grad (juce::Colour (on ? 0xffb4b4b4 : 0xffdcdcdc), b.getX(), b.getY(),
                                   juce::Colour (on ? 0xff707070 : 0xff8e8e8e), b.getRight(), b.getBottom(), false);
        g.setGradientFill (grad);
        g.fillEllipse (b);
        g.setColour (latched ? juce::Colours::white : juce::Colours::black.withAlpha (0.7f));
        g.drawEllipse (b, latched ? 2.0f : 1.0f);
    }
    else
    {
        g.setColour (on ? juce::Colour (0xff555555) : juce::Colour (0xff050505));
        g.fillEllipse (b);
        g.setColour (glow > 0.0f ? juce::Colours::white.withAlpha (glow) : juce::Colours::white.withAlpha (0.8f));
        g.drawEllipse (b, glow > 0.0f ? 2.0f : 1.0f);
    }
}

// ---------------------------------------------------------------------------
void Led::refresh()
{
    const float l = getLevel ? juce::jlimit (0.0f, 1.0f, getLevel()) : 0.0f;
    if (std::abs (l - shown) > 0.02f) { shown = l; repaint(); }
}

void Led::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    const float l = juce::jmax (0.0f, shown);
    const auto col = colourFn ? colourFn() : colour;
    g.setColour (col.withMultipliedBrightness (0.25f + 0.75f * l).withAlpha (0.35f + 0.65f * l));
    g.fillEllipse (b);
    if (l > 0.05f)
    {
        g.setColour (col.withAlpha (0.35f * l));
        g.fillEllipse (b.expanded (2.0f));
    }
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawEllipse (b, 0.8f);
}

// ---------------------------------------------------------------------------
TouchPads::TouchPads (juce::RangedAudioParameter& p) : param (p)
{
    setTooltip ("Touch CV: press and drag up/down to set pressure");
}

void TouchPads::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    const float d = juce::jmin (b.getHeight(), b.getWidth() * 0.5f) - 2.0f;
    const float lvl = param.getValue();
    for (int i = 0; i < 2; ++i)
    {
        juce::Rectangle<float> r (b.getX() + (b.getWidth() * 0.5f) * (float) i + (b.getWidth() * 0.5f - d) * 0.5f,
                                  b.getCentreY() - d * 0.5f, d, d);
        g.setColour (juce::Colour (0xff050505));
        g.fillEllipse (r);
        g.setColour (juce::Colours::white.withAlpha (lvl));
        g.fillEllipse (r.reduced (3.0f));
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.drawEllipse (r, 1.2f);
    }
}

void TouchPads::setFrom (const juce::MouseEvent& e)
{
    const float v = juce::jlimit (0.05f, 1.0f, 1.0f - e.position.y / (float) juce::jmax (1, getHeight()) + 0.3f);
    param.setValueNotifyingHost (v);
    repaint();
}

void TouchPads::mouseDown (const juce::MouseEvent& e) { down = true; param.beginChangeGesture(); setFrom (e); }
void TouchPads::mouseDrag (const juce::MouseEvent& e) { if (down) setFrom (e); }
void TouchPads::mouseUp (const juce::MouseEvent&)
{
    down = false;
    param.setValueNotifyingHost (0.0f);
    param.endChangeGesture();
    repaint();
}
} // namespace gp
