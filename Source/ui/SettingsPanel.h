#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "reader/ReaderController.h"

namespace fus::reader
{

/** 设置弹窗面板：承载次要阅读设置（适配 / 配色 / 亮度 / 缩放 / 页码开关）。

    由 ReaderToolbar 的“设置”按钮弹出；监听 ReaderController 的变化，实时同步
    控件显示（如主题切换、外部缩放）。
*/
class SettingsPanel final : public juce::Component,
                            private juce::ChangeListener
{
public:
    explicit SettingsPanel (ReaderController& controller);
    ~SettingsPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void syncFromSettings();
    /** 依当前适配方式决定缩放滑块是否可用（适配宽/高时锁定为 1）。 */
    void updateZoomAvailability();

    ReaderController& ctrl_;

    juce::Label    fitLabel_, themeLabel_, brightnessLabel_, zoomLabel_;
    juce::Label    fontSizeLabel_, lineSpacingLabel_;
    juce::ComboBox fitBox_, themeBox_, fontSizeBox_, lineSpacingBox_;
    juce::Slider   brightnessSlider_, zoomSlider_;
    juce::ToggleButton numbersToggle_   { juce::String::fromUTF8 ("页码") };
    juce::ToggleButton scrollbarToggle_ { juce::String::fromUTF8 ("滚动条") };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SettingsPanel)
};

} // namespace fus::reader
