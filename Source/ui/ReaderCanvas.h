#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <unordered_map>
#include <vector>

#include "reader/ReaderController.h"

namespace fus::reader
{

namespace colours { struct Theme; }

/** 阅读画布：按翻页模式布局并绘制页面，处理滚轮 / 拖拽 / 键盘交互。

    布局模型（白盒推演）：
      - 单页 / 双页：以 FitMode 求“共同基准缩放”，再乘 zoom；双页在水平方向拼接，
        RTL 时索引较小的页位于右侧；内容整体居中后叠加 panX_/panY_ 平移。
      - 连续滚动：按方向决定滚动轴（上→下为纵向，左→右 / 右→左为横向），
        每页沿读向轴堆叠、交叉轴按视口等比放大（乘 zoom）；scrollX_/scrollY_ 为
        读向偏移，视口起始边所在页即“当前页”并回写控制器。
      - 亮度：以半透明黑/白覆盖在页面矩形上实现，不影响画布背景色。

    该组件只读 ReaderController 的设置并调用其导航/设置接口，
    不直接处理文件选择或窗口全屏（通过 std::function 回调交给宿主）。
*/
class ReaderCanvas final : public juce::Component,
                           private juce::ChangeListener
{
public:
    explicit ReaderCanvas (ReaderController& controller);
    ~ReaderCanvas() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;

    /** 宿主注入：请求切换全屏。 */
    std::function<void()> onRequestFullscreen;
    /** 宿主注入：请求打开文件。 */
    std::function<void()> onRequestOpenFile;

    /** 重置平移与滚动（切换文档时调用）。 */
    void resetView();

private:
    struct PlacedPage
    {
        int index = -1;
        juce::Rectangle<int> rect;
        juce::Image image;   // 图片页：未解码时为空
        bool isText = false; // 文本页：实时渲染
        juce::String text;   // 文本页内容
    };

    struct CachedTextLayout
    {
        TextStyle style;
        float scale = 0.0f;
        juce::TextLayout layout;
    };

    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    std::vector<PlacedPage> layoutStraight (juce::Rectangle<int> viewport);
    std::vector<PlacedPage> layoutScroll (juce::Rectangle<int> viewport);

    /** 页面“高/宽”比值：已解码则以真实图像更新缓存，否则回退默认比例。 */
    float cachedAspect (int pageIndex) const;

    /** 连续滚动是否为纵向（方向 == 上→下）。 */
    bool scrollIsVertical() const;

    /** 计算滚动布局：输出每页读向起始偏移、读向长度与内容总长（返回总长）。 */
    float computeScrollLayout (int viewportWidth, int viewportHeight,
                               std::vector<float>& offsets,
                               std::vector<float>& extents) const;

    /** 视口起始边所在页（依当前 scrollX_/scrollY_ 与布局推算）。 */
    int scrollStartPage() const;

    /** 把目标页的读向起始边对齐到视口起始边。 */
    void scrollToPage (int pageIndex);

    /** 依当前滚动位置回写“当前页”到控制器（不触发回环）。 */
    void syncCurrentPageToScroll();

    void drawPage (juce::Graphics&, const PlacedPage&);
    void drawTextPage (juce::Graphics&, const PlacedPage&, const colours::Theme&);
    void drawCentredMessage (juce::Graphics&, juce::Rectangle<int> area, const juce::String& text);
    void drawHud (juce::Graphics&);
    void drawScrollbar (juce::Graphics&);
    void scrollbarToPage (int coord);
    bool scrollbarIsHorizontal() const;
    void beginPageEditing();
    void commitPageEditing();
    void cancelPageEditing();

    void handleNavigationClick (const juce::MouseEvent&);
    void clampPan();
    void clampScroll();
    void cycleTheme();

    ReaderController& ctrl_;

    int   scrollY_     = 0;
    int   scrollX_     = 0;
    float panX_        = 0.0f;
    float panY_        = 0.0f;

    bool firstLayoutDone_ = false;

    bool dragging_ = false;
    bool draggingScrollbar_ = false;
    juce::Point<int> dragStart_;
    float panStartX_    = 0.0f;
    float panStartY_    = 0.0f;
    int   scrollStartY_ = 0;
    int   scrollStartX_ = 0;
    juce::Rectangle<int> scrollbarBounds_;
    juce::Rectangle<int> hudPageBox_;

    int lastCurrentPage_ = -1;
    PageTurnMode     lastMode_      = PageTurnMode::singlePage;
    ReadingDirection lastDirection_ = ReadingDirection::leftToRight;

    mutable std::unordered_map<int, float> aspectCache_;
    mutable std::unordered_map<int, CachedTextLayout> textLayoutCache_;
    juce::Rectangle<int> lastContentBounds_;

    std::unique_ptr<juce::TextEditor> pageEditor_;

    static constexpr float kDefaultAspect = 1.4f;   // 未解码页的临时高宽比
    static constexpr int   kPageGap       = 6;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ReaderCanvas)
};

} // namespace fus::reader
