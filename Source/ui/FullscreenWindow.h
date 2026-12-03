#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

#include "reader/ReaderController.h"

namespace fus::reader
{

class ReaderCanvas;

/** 独立的全屏阅读窗口。

    VST3 编辑器的尺寸由宿主掌管，无法真正占满屏幕；因此全屏阅读使用一个
    独立的顶层 DocumentWindow（内部仅放 ReaderCanvas）。ESC / F11 退出。
*/
class FullscreenWindow final : public juce::DocumentWindow
{
public:
    FullscreenWindow (ReaderController& controller, const juce::String& title);
    ~FullscreenWindow() override;

    void closeButtonPressed() override;

    /** 窗口请求关闭时回调（由 PluginEditor 负责销毁本窗口）。 */
    std::function<void()> onClose;
    /** 全屏窗口内请求打开文件（转交 PluginEditor）。 */
    std::function<void()> onRequestOpenFile;

private:
    ReaderCanvas* canvas_ = nullptr;   // 由 DocumentWindow 持有所有权

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FullscreenWindow)
};

} // namespace fus::reader
