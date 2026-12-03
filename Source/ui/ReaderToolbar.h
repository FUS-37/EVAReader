#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

#include "reader/ReaderController.h"

namespace fus::reader
{

class SettingsPanel;

/** 顶部工具条：打开 / 设置 / 页面 / 方向 / 全屏。

    次要阅读设置（适配 / 背景 / 亮度 / 缩放 / 页码开关）由“设置”按钮弹出
    SettingsPanel 承载。打开文件与全屏属于“宿主职责”，通过 std::function
    回调交由 PluginEditor 处理。所有同步写回都使用 dontSendNotification，
    避免回环触发 onChange。
*/
class ReaderToolbar final : public juce::Component,
                            private juce::ChangeListener
{
public:
    explicit ReaderToolbar (ReaderController& controller);
    ~ReaderToolbar() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    std::function<void()> onRequestOpenFile;
    std::function<void()> onRequestFullscreen;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void syncFromSettings();

    /** 当前是否连续滚动模式（决定“方向”下拉的内容）。 */
    bool isScrollMode() const;
    /** 当前方向设置对应的下拉 itemId（从 1 开始）。 */
    int  directionItemId() const;
    /** 按当前模式重建“方向”下拉的条目并选中当前值。 */
    void rebuildDirectionBox();

    /** 切换设置面板的显示状态（首次创建并挂到父组件）。 */
    void toggleSettingsPanel();
    /** 把设置面板定位到工具条左下方（x=0，向下展开）。 */
    void positionSettingsPanel();

    ReaderController& ctrl_;

    std::unique_ptr<SettingsPanel> settingsPanel_;

    juce::TextButton openButton_     { juce::String::fromUTF8 ("打开") };
    juce::TextButton settingsButton_ { juce::String::fromUTF8 ("设置") };
    juce::TextButton fullButton_     { juce::String::fromUTF8 ("全屏") };

    juce::ComboBox modeBox_, directionBox_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ReaderToolbar)
};

} // namespace fus::reader
