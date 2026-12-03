#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "reader/EvaColours.h"

namespace fus::reader
{

/** EVA 风格 LookAndFeel。

    仅覆写与插件外观相关的虚函数（按钮/下拉框/滑条/开关），
    其余观感继承 LookAndFeel_V4。所有颜色在构造时通过 setColour 映射，
    避免各处硬编码颜色 ID。
*/
class EvaLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    EvaLookAndFeel();
    ~EvaLookAndFeel() override = default;

    /** JUCE 9 中字高改由 FontOptions 表达；此处集中封装，避免全工程散落 FontOptions 构造。 */
    static juce::Font evaFont (float height, bool bold = false);

    /** 按主题重新设置全部颜色并触发全局重绘。 */
    void applyTheme (const colours::Theme& theme);

    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getLabelFont (juce::Label&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH,
                       juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;

    void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float minSliderPos, float maxSliderPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    int getSliderThumbRadius (juce::Slider&) override;

    void drawToggleButton (juce::Graphics&, juce::ToggleButton&,
                           bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

private:
    void setColours();   // 用 theme_ 更新所有 colourId

    colours::Theme theme_ = colours::themeFor (ColourTheme::unitOne);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EvaLookAndFeel)
};

} // namespace fus::reader
