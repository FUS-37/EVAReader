#include "FullscreenWindow.h"

#include "ReaderCanvas.h"
#include "reader/EvaColours.h"

namespace fus::reader
{

//==============================================================================
FullscreenWindow::FullscreenWindow (ReaderController& controller, const juce::String& title)
    : DocumentWindow (title.isNotEmpty() ? title : juce::String::fromUTF8 ("EVA Reader"),
                      colours::themeFor (controller.getSettings().theme).windowBackground,
                      DocumentWindow::allButtons,
                      true)   // 加入桌面：全屏窗口需要真实顶层窗口
{
    setUsingNativeTitleBar (true);

    auto* canvas = new ReaderCanvas (controller);
    canvas_ = canvas;

    canvas->onRequestFullscreen = [this]
    {
        // 直接关闭：销毁窗口时 JUCE 会调用 [window close]，同步退出原生全屏；
        // 若先 setFullScreen(false) 再销毁，会在退出过渡动画中途销毁，留下幽灵/预览窗口。
        if (onClose) onClose();
    };
    canvas->onRequestOpenFile = [this]
    {
        if (onRequestOpenFile) onRequestOpenFile();
    };

    setContentOwned (canvas, true);   // true = 随窗口一起缩放
    setResizable (true, true);
    setResizeLimits (480, 360, 100000, 100000);
    centreWithSize (1180, 820);
    setVisible (true);     // 先显示再全屏：macOS 的 toggleFullScreen 要求窗口已上屏，否则会产生幽灵/预览窗口
    setFullScreen (true);
    canvas_->grabKeyboardFocus();   // 让 ESC/F11 等按键由画布消费，避免触发 macOS 系统级退出全屏后残留窗口
}

FullscreenWindow::~FullscreenWindow()
{
    canvas_ = nullptr;   // 所有权在 DocumentWindow 基类，无需手动释放
}

void FullscreenWindow::closeButtonPressed()
{
    if (onClose)
        onClose();
}

} // namespace fus::reader
