#include "EvaLookAndFeel.h"

#include "reader/EvaColours.h"

namespace fus::reader
{

//==============================================================================
juce::Font EvaLookAndFeel::evaFont (float height, bool bold)
{
    // JUCE 9：不再用 Font(float, styleFlags)（已弃用），改为 FontOptions 描述字高与字重。
    return juce::Font (juce::FontOptions (height)
                          .withStyleFlags (bold ? juce::Font::bold : juce::Font::plain));
}

//==============================================================================
EvaLookAndFeel::EvaLookAndFeel()
{
    applyTheme (colours::themeFor (ColourTheme::unitOne));
}

void EvaLookAndFeel::applyTheme (const colours::Theme& theme)
{
    theme_ = theme;
    setColours();
}

void EvaLookAndFeel::setColours()
{
    setColour (juce::ResizableWindow::backgroundColourId,   theme_.windowBackground);
    setColour (juce::DocumentWindow::textColourId,          theme_.textPrimary);

    setColour (juce::Label::textColourId,                   theme_.textPrimary);
    setColour (juce::Label::backgroundColourId,             juce::Colours::transparentBlack);
    setColour (juce::Label::outlineColourId,                juce::Colours::transparentBlack);

    setColour (juce::TextButton::buttonColourId,            theme_.panel);
    setColour (juce::TextButton::buttonOnColourId,          theme_.accent);
    setColour (juce::TextButton::textColourOffId,           theme_.textPrimary);
    setColour (juce::TextButton::textColourOnId,            theme_.textPrimary);

    setColour (juce::ComboBox::backgroundColourId,          theme_.panel);
    setColour (juce::ComboBox::textColourId,                theme_.textPrimary);
    setColour (juce::ComboBox::outlineColourId,             theme_.outline);
    setColour (juce::ComboBox::arrowColourId,               theme_.accentSecondary);

    setColour (juce::PopupMenu::backgroundColourId,         theme_.panel);
    setColour (juce::PopupMenu::textColourId,               theme_.textPrimary);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, theme_.accent);
    setColour (juce::PopupMenu::highlightedTextColourId,    juce::Colours::white);

    setColour (juce::Slider::backgroundColourId,            theme_.windowBackground);
    setColour (juce::Slider::trackColourId,                 theme_.accent);
    setColour (juce::Slider::thumbColourId,                 theme_.accentSecondary);
    setColour (juce::Slider::textBoxTextColourId,           theme_.textPrimary);
    setColour (juce::Slider::textBoxBackgroundColourId,     theme_.windowBackground);
    setColour (juce::Slider::textBoxOutlineColourId,        theme_.outline);

    setColour (juce::ToggleButton::textColourId,            theme_.textPrimary);
    setColour (juce::ToggleButton::tickColourId,            theme_.accentSecondary);
    setColour (juce::ToggleButton::tickDisabledColourId,    theme_.outline);
}

//==============================================================================
juce::Font EvaLookAndFeel::getTextButtonFont (juce::TextButton&, int buttonHeight)
{
    return evaFont (juce::jmin (15.0f, (float) buttonHeight * 0.55f));
}

juce::Font EvaLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return evaFont (14.0f);
}

juce::Font EvaLookAndFeel::getLabelFont (juce::Label&)
{
    return evaFont (14.0f);
}

//==============================================================================
void EvaLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button,
                                           const juce::Colour& backgroundColour,
                                           bool shouldDrawButtonAsHighlighted,
                                           bool shouldDrawButtonAsDown)
{
    auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
    const float corner = 4.0f;

    auto base = button.getToggleState() ? button.findColour (juce::TextButton::buttonOnColourId)
                                        : backgroundColour;
    if (shouldDrawButtonAsDown)         base = base.brighter (0.28f);
    else if (shouldDrawButtonAsHighlighted) base = base.brighter (0.12f);
    if (! button.isEnabled())           base = base.withSaturation (0.2f).darker (0.3f);

    g.setColour (base);
    g.fillRoundedRectangle (bounds, corner);

    // 顶部一条荧光绿高光，呼应 EVA 机体纹理。
    g.setColour (theme_.accentSecondary.withAlpha (button.isEnabled() ? 0.35f : 0.10f));
    g.fillRect (bounds.getX() + 3.0f, bounds.getY() + 1.5f, bounds.getWidth() - 6.0f, 1.5f);

    g.setColour (theme_.outline);
    g.drawRoundedRectangle (bounds, corner, 1.0f);
}

//==============================================================================
void EvaLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool /*isButtonDown*/,
                                   int buttonX, int buttonY, int buttonW, int buttonH,
                                   juce::ComboBox& box)
{
    auto bounds = juce::Rectangle<int> (0, 0, width, height).toFloat().reduced (0.5f);

    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (bounds, 4.0f);

    g.setColour (box.findColour (juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle (bounds, 4.0f, 1.0f);

    // 右侧向下箭头（描边路径，随控件缩放自适应）。
    juce::Path p;
    const float cx = (float) buttonX + (float) buttonW * 0.5f;
    const float cy = (float) buttonY + (float) buttonH * 0.5f;
    const float s  = 3.5f;
    p.startNewSubPath (cx - s, cy - s * 0.4f);
    p.lineTo (cx, cy + s * 0.6f);
    p.lineTo (cx + s, cy - s * 0.4f);

    g.setColour (box.findColour (juce::ComboBox::arrowColourId)
                    .withAlpha (box.isEnabled() ? 1.0f : 0.4f));
    g.strokePath (p, juce::PathStrokeType (1.6f));
}

void EvaLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (7, 1, box.getWidth() - 26, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
}

//==============================================================================
int EvaLookAndFeel::getSliderThumbRadius (juce::Slider&)
{
    return 6;
}

void EvaLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                                       float sliderPos, float /*minSliderPos*/, float /*maxSliderPos*/,
                                       juce::Slider::SliderStyle, juce::Slider& slider)
{
    const float trackThickness = 4.0f;
    const float thumbR = (float) getSliderThumbRadius (slider);

    auto trackColour = slider.findColour (juce::Slider::backgroundColourId);
    auto fillColour  = slider.findColour (juce::Slider::trackColourId);
    auto thumbColour = slider.findColour (juce::Slider::thumbColourId);

    if (! slider.isEnabled())
    {
        trackColour = trackColour.withSaturation (0.2f).darker (0.3f);
        fillColour  = fillColour.withSaturation (0.2f).darker (0.3f);
        thumbColour = thumbColour.withSaturation (0.2f).darker (0.3f);
    }

    if (slider.isVertical())
    {
        const float cx = (float) x + (float) width * 0.5f;
        juce::Rectangle<float> track (cx - trackThickness * 0.5f, (float) y,
                                      trackThickness, (float) height);
        g.setColour (trackColour);
        g.fillRoundedRectangle (track, trackThickness * 0.5f);

        g.setColour (fillColour);
        g.fillRoundedRectangle (track.withTop (sliderPos), trackThickness * 0.5f);

        g.setColour (thumbColour);
        g.fillEllipse (cx - thumbR, sliderPos - thumbR, thumbR * 2.0f, thumbR * 2.0f);
    }
    else
    {
        const float cy = (float) y + (float) height * 0.5f;
        juce::Rectangle<float> track ((float) x, cy - trackThickness * 0.5f,
                                      (float) width, trackThickness);
        g.setColour (trackColour);
        g.fillRoundedRectangle (track, trackThickness * 0.5f);

        g.setColour (fillColour);
        g.fillRoundedRectangle (track.withRight (sliderPos), trackThickness * 0.5f);

        g.setColour (thumbColour);
        g.fillEllipse (sliderPos - thumbR, cy - thumbR, thumbR * 2.0f, thumbR * 2.0f);
    }
}

//==============================================================================
void EvaLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                                       bool /*shouldDrawButtonAsHighlighted*/,
                                       bool /*shouldDrawButtonAsDown*/)
{
    auto bounds = button.getLocalBounds();
    const int boxSize = juce::jmin (14, juce::jmax (0, bounds.getHeight() - 2));
    juce::Rectangle<int> box (bounds.getX() + 1, bounds.getCentreY() - boxSize / 2, boxSize, boxSize);

    g.setColour (theme_.windowBackground);
    g.fillRoundedRectangle (box.toFloat(), 3.0f);

    g.setColour (button.getToggleState() ? theme_.accentSecondary : theme_.outline);
    g.drawRoundedRectangle (box.toFloat().reduced (0.5f), 3.0f, 1.0f);

    if (button.getToggleState())
    {
        g.setColour (theme_.accentSecondary);
        g.fillRoundedRectangle (box.toFloat().reduced (3.0f), 2.0f);
    }

    juce::Rectangle<int> textArea (box.getRight() + 6, bounds.getY(),
                                   juce::jmax (0, bounds.getWidth() - boxSize - 7), bounds.getHeight());
    g.setColour (button.isEnabled() ? theme_.textPrimary : theme_.textDim);
    g.setFont (evaFont (13.0f));
    g.drawText (button.getButtonText(), textArea, juce::Justification::centredLeft, true);
}

} // namespace fus::reader
