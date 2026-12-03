#include "ReaderCanvas.h"

#include <cmath>
#include <memory>
#include <utility>

#include "EvaLookAndFeel.h"
#include "reader/EvaColours.h"

namespace fus::reader
{

//==============================================================================
ReaderCanvas::ReaderCanvas (ReaderController& controller)
    : ctrl_ (controller)
{
    setWantsKeyboardFocus (true);
    setOpaque (true);
    ctrl_.addChangeListener (this);
    lastCurrentPage_ = ctrl_.getCurrentPage();
    lastMode_        = ctrl_.getSettings().mode;
    lastDirection_   = ctrl_.getSettings().direction;
}

ReaderCanvas::~ReaderCanvas()
{
    ctrl_.removeChangeListener (this);
}

void ReaderCanvas::resetView()
{
    panX_    = 0.0f;
    panY_    = 0.0f;
    scrollY_ = 0;
    scrollX_ = 0;
    repaint();
}

void ReaderCanvas::resized()
{
    clampScroll();

    // 首次拿到有效尺寸时，若为连续滚动模式，把滚动位置对齐到当前页：
    // 全屏会新建一个画布，其 scrollY_/scrollX_ 默认归零，若不恢复会显示回封面（第 0 页）。
    if (! firstLayoutDone_ && getWidth() > 0 && getHeight() > 0)
    {
        firstLayoutDone_ = true;
        if (ctrl_.getSettings().mode == PageTurnMode::verticalScroll && ctrl_.hasDocument())
            scrollToPage (ctrl_.getCurrentPage());
    }

    repaint();
}

//==============================================================================
float ReaderCanvas::cachedAspect (int pageIndex) const
{
    if (ctrl_.isTextPage (pageIndex))
        return kTextPageAspect;

    const auto it = aspectCache_.find (pageIndex);
    return it != aspectCache_.end() ? it->second : kDefaultAspect;
}

bool ReaderCanvas::scrollIsVertical() const
{
    return ctrl_.getSettings().direction == ReadingDirection::topToBottom;
}

float ReaderCanvas::computeScrollLayout (int viewportWidth, int viewportHeight,
                                         std::vector<float>& offsets,
                                         std::vector<float>& extents) const
{
    const int n = ctrl_.getNumPages();
    offsets.assign ((size_t) juce::jmax (0, n), 0.0f);
    extents.assign ((size_t) juce::jmax (0, n), 0.0f);
    if (n <= 0)
        return 0.0f;

    const bool vertical = scrollIsVertical();
    const float scale   = ctrl_.getSettings().zoom;

    // 交叉轴尺寸（竖滚=页宽，横滚=页高）固定为视口尺寸 * zoom。
    const float cross = juce::jmax (1.0f,
                                    (float) juce::jmax (1, vertical ? viewportWidth : viewportHeight) * scale);

    float cursor = 0.0f;
    for (int p = 0; p < n; ++p)
    {
        const float raw  = cachedAspect (p);   // 高/宽
        const float disp = raw;

        // 读向长度：竖滚=页高=cross*disp；横滚=页宽=cross/disp。
        const float extent = juce::jmax (1.0f,
                                         vertical ? cross * disp
                                                  : cross / juce::jmax (0.0001f, disp));

        offsets[(size_t) p] = cursor;
        extents[(size_t) p] = extent;
        cursor += extent + (float) kPageGap;
    }

    return cursor;
}

int ReaderCanvas::scrollStartPage() const
{
    std::vector<float> offsets, extents;
    computeScrollLayout (getWidth(), getHeight(), offsets, extents);
    if (offsets.empty())
        return 0;

    const float scroll = scrollIsVertical() ? (float) scrollY_ : (float) scrollX_;

    // 起始边所在页：最后一个读向起始偏移不超过滚动位置的页。
    int result = 0;
    for (int p = 0; p < (int) offsets.size(); ++p)
    {
        if (scroll + 0.5f >= offsets[(size_t) p])
            result = p;
        else
            break;
    }
    return result;
}

void ReaderCanvas::scrollToPage (int pageIndex)
{
    std::vector<float> offsets, extents;
    computeScrollLayout (getWidth(), getHeight(), offsets, extents);
    if (offsets.empty())
        return;

    const int p = juce::jlimit (0, (int) offsets.size() - 1, pageIndex);
    const int offset = (int) std::round (offsets[(size_t) p]);

    if (scrollIsVertical()) scrollY_ = offset;
    else                    scrollX_ = offset;

    clampScroll();
}

void ReaderCanvas::syncCurrentPageToScroll()
{
    if (ctrl_.getSettings().mode != PageTurnMode::verticalScroll)
        return;

    const int p = scrollStartPage();
    if (p >= 0 && p != ctrl_.getCurrentPage())
    {
        lastCurrentPage_ = p;   // 先记录：change 回调据此判定已对齐，不再重定位
        ctrl_.goToPage (p);
    }
}

//==============================================================================
std::vector<ReaderCanvas::PlacedPage> ReaderCanvas::layoutStraight (juce::Rectangle<int> viewport)
{
    std::vector<PlacedPage> out;

    const auto& s = ctrl_.getSettings();
    const auto visible = ctrl_.getVisiblePages();
    if (visible.empty())
        return out;

    struct Item
    {
        int index = -1;
        bool isText = false;
        juce::String text;
        juce::Image image;
        float w = 0.0f, h = 0.0f;
        bool ready = false;
    };

    std::vector<Item> items;
    items.reserve (visible.size());
    for (int p : visible)
    {
        Item it;
        it.index = p;
        it.isText = ctrl_.isTextPage (p);
        if (it.isText)
        {
            it.text  = ctrl_.getTextContent (p);
            it.w     = kTextPageWidth;
            it.h     = kTextPageHeight;
            it.ready = true;
        }
        else
        {
            it.image = ctrl_.getPageForDisplay (p);   // 未命中会排入后台解码
            it.ready = it.image.isValid();
            if (it.ready)
            {
                it.w = (float) it.image.getWidth();
                it.h = (float) it.image.getHeight();
            }
        }
        items.push_back (std::move (it));
    }

    const float vw = (float) viewport.getWidth();
    const float vh = (float) viewport.getHeight();

    bool anyReady = false;
    for (const auto& it : items)
        if (it.ready) { anyReady = true; break; }

    // 全部未就绪：整块加载占位，并预留视口范围用于平移钳制。
    if (! anyReady)
    {
        PlacedPage pp;
        pp.index = visible.front();
        pp.rect = viewport.withSizeKeepingCentre (juce::jmax (1, juce::jmin (viewport.getWidth() - 40, (int) (vh * 0.7f))),
                                                  juce::jmax (1, juce::jmin (viewport.getHeight() - 40, (int) vh)));
        out.push_back (pp);
        lastContentBounds_ = juce::Rectangle<int> (0, 0, viewport.getWidth(), viewport.getHeight());
        return out;
    }

    // 共同基准缩放：两页并排需按宽度之和与最大高度一起约束。
    float sumW = 0.0f, maxH = 0.0f;
    for (const auto& it : items)
        if (it.ready)
        {
            sumW += it.w;
            maxH  = juce::jmax (maxH, it.h);
        }

    float base = 1.0f;
    switch (s.fit)
    {
        case FitMode::fitPage:   base = juce::jmin (vw / sumW, vh / maxH); break;
        case FitMode::fitWidth:  base = vw / sumW;                        break;
        case FitMode::fitHeight: base = vh / maxH;                        break;
        case FitMode::actualSize: base = 1.0f;                            break;
    }

    const float scale = base * s.zoom;

    float totalW  = 0.0f;
    float tallest = 0.0f;
    for (const auto& it : items)
        if (it.ready)
        {
            totalW  += it.w * scale;
            tallest  = juce::jmax (tallest, it.h * scale);
        }

    const float placeholderW = juce::jmax (40.0f, tallest * 0.72f);
    float contentW = totalW;
    for (const auto& it : items)
        if (! it.ready)
            contentW += placeholderW;

    const float tallestSafe = juce::jmax (tallest, 1.0f);
    const float startX = (vw - contentW) * 0.5f + panX_;
    const float startY = (vh - tallestSafe) * 0.5f + panY_;

    // 排列顺序：双页 RTL 时索引较小的页置于右侧（先放右页到左位）。
    if (items.size() == 2 && s.direction == ReadingDirection::rightToLeft)
        std::swap (items[0], items[1]);

    float cursor = startX;
    for (const auto& it : items)
    {
        PlacedPage pp;
        pp.index  = it.index;
        pp.image  = it.image;
        pp.isText = it.isText;
        pp.text   = it.text;

        const float w = it.ready ? it.w * scale : placeholderW;
        const float h = it.ready ? it.h * scale : tallestSafe;

        pp.rect = juce::Rectangle<int> ((int) std::round (cursor), (int) std::round (startY),
                                        (int) std::ceil (w), (int) std::ceil (h));
        cursor += w;

        out.push_back (std::move (pp));
    }

    lastContentBounds_ = juce::Rectangle<int> (0, 0,
                                               (int) std::ceil (contentW),
                                               (int) std::ceil (tallestSafe));
    return out;
}

//==============================================================================
std::vector<ReaderCanvas::PlacedPage> ReaderCanvas::layoutScroll (juce::Rectangle<int> viewport)
{
    std::vector<PlacedPage> out;

    const int n = ctrl_.getNumPages();
    if (n <= 0)
        return out;

    const auto& s = ctrl_.getSettings();
    const bool vertical = scrollIsVertical();
    const bool rtl      = (s.direction == ReadingDirection::rightToLeft);

    std::vector<float> offsets, extents;
    const float contentLength = computeScrollLayout (viewport.getWidth(), viewport.getHeight(),
                                                     offsets, extents);

    const float vw = (float) juce::jmax (1, viewport.getWidth());
    const float vh = (float) juce::jmax (1, viewport.getHeight());
    const float scale = s.zoom;

    // 交叉轴尺寸与读向偏移。
    const float cross  = juce::jmax (1.0f, (vertical ? vw : vh) * scale);
    const float scroll = vertical ? (float) scrollY_ : (float) scrollX_;
    // 横向 RTL：内容以右端为读向起点，用 maxL 把条带平移进视口。
    const float axisMaxL = juce::jmax (0.0f, contentLength - (vertical ? vh : vw));

    bool aspectChanged = false;

    for (int p = 0; p < n; ++p)
    {
        const float r      = offsets[(size_t) p];
        const float extent = extents[(size_t) p];

        const float crossStart = vertical
            ? (vw - cross) * 0.5f + panX_
            : (vh - cross) * 0.5f + panY_;

        juce::Rectangle<int> rect;
        if (vertical)
        {
            rect = juce::Rectangle<int> ((int) std::round (crossStart),
                                         (int) std::round (r - scroll),
                                         (int) std::ceil (cross),
                                         (int) std::ceil (extent));
        }
        else
        {
            const float x = rtl ? (contentLength - r - extent - axisMaxL + scroll)
                                : (r - scroll);
            rect = juce::Rectangle<int> ((int) std::round (x),
                                         (int) std::round (crossStart),
                                         (int) std::ceil (extent),
                                         (int) std::ceil (cross));
        }

        // 仅对进入视口的页请求解码。
        const bool visible = vertical
            ? (rect.getBottom() >= 0 && rect.getY() <= viewport.getHeight())
            : (rect.getRight() >= 0 && rect.getX() <= viewport.getWidth());

        if (visible)
        {
            PlacedPage pp;
            pp.index  = p;
            pp.rect   = rect;
            pp.isText = ctrl_.isTextPage (p);

            if (pp.isText)
            {
                pp.text = ctrl_.getTextContent (p);
            }
            else
            {
                pp.image = ctrl_.getPageForDisplay (p);

                if (pp.image.isValid())
                {
                    const float a = (float) pp.image.getHeight()
                                      / (float) juce::jmax (1, pp.image.getWidth());
                    if (std::abs (a - cachedAspect (p)) > 0.001f)
                    {
                        aspectCache_[p] = a;      // 更新比例后下一帧布局会更精确
                        aspectChanged   = true;
                    }
                }
            }

            out.push_back (std::move (pp));
        }
    }

    if (aspectChanged)
        repaint();   // 布局依赖比例；比例变化时触发重排

    return out;
}

//==============================================================================
void ReaderCanvas::paint (juce::Graphics& g)
{
    const auto& s = ctrl_.getSettings();
    g.fillAll (colours::themeFor (s.theme).canvasBackground);

    const auto viewport = getLocalBounds();

    if (! ctrl_.hasDocument())
    {
        drawCentredMessage (g, viewport,
                            juce::String::fromUTF8 ("未打开文档\n点击“打开”选择 ZIP / CBZ / PDF 文件"));
        return;
    }

    if (ctrl_.getNumPages() <= 0)
    {
        drawCentredMessage (g, viewport, juce::String::fromUTF8 ("文档中没有可用页面"));
        return;
    }

    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);

    const auto pages = (s.mode == PageTurnMode::verticalScroll)
                           ? layoutScroll (viewport)
                           : layoutStraight (viewport);

    for (const auto& p : pages)
        if (p.rect.intersects (viewport))
            drawPage (g, p);

    drawHud (g);
    drawScrollbar (g);
}

//==============================================================================
void ReaderCanvas::drawPage (juce::Graphics& g, const PlacedPage& pp)
{
    const auto& theme = colours::themeFor (ctrl_.getSettings().theme);

    if (pp.isText)
    {
        drawTextPage (g, pp, theme);
        return;
    }

    if (! pp.image.isValid())
    {
        g.setColour (theme.panel.withAlpha (0.4f));
        g.fillRoundedRectangle (pp.rect.toFloat(), 4.0f);
        g.setColour (theme.textDim);
        g.setFont (EvaLookAndFeel::evaFont (14.0f));
        g.drawFittedText (juce::String::fromUTF8 ("载入中…"), pp.rect, juce::Justification::centred, 1);
        return;
    }

    // 先铺纸背，避免图像含透明通道时露出背景。
    g.setColour (theme.canvasBackdrop);
    g.fillRect (pp.rect);

    g.drawImage (pp.image, pp.rect.toFloat(), juce::RectanglePlacement::stretchToFit);

    // 亮度覆盖：暗→叠黑，亮→叠白。
    const float b = ctrl_.getSettings().brightness;
    if (b < 1.0f)
    {
        g.setColour (juce::Colours::black.withAlpha (juce::jlimit (0.0f, 0.85f, 1.0f - b)));
        g.fillRect (pp.rect);
    }
    else if (b > 1.0f)
    {
        g.setColour (juce::Colours::white.withAlpha (juce::jlimit (0.0f, 0.60f, b - 1.0f)));
        g.fillRect (pp.rect);
    }

    g.setColour (theme.outline.withAlpha (0.8f));
    g.drawRect (pp.rect, 1);
}

void ReaderCanvas::drawTextPage (juce::Graphics& g, const PlacedPage& pp, const colours::Theme& theme)
{
    // 文本页用主题预设底色 + 白色文字，实时排版（矢量，随缩放保持清晰）。
    g.setColour (theme.canvasBackdrop);
    g.fillRect (pp.rect);

    const auto& style = ctrl_.getSettings().textStyle;

    // 字号与边距按页面实际宽度相对逻辑页宽缩放，保持相对排版一致。
    const float scale    = (float) pp.rect.getWidth() / kTextPageWidth;
    const float margin   = kTextPageMargin * scale;
    const float fontSize = style.fontSize * scale;
    const float textWidth = (float) pp.rect.getWidth() - margin * 2.0f;

    auto& cache = textLayoutCache_[pp.index];

    // 文本排版（shaping）开销大：仅当样式或缩放变化时才重新排版，其余帧直接复用缓存。
    if (cache.scale != scale || ! (cache.style == style))
    {
        cache.style = style;
        cache.scale = scale;

        juce::Font font { juce::FontOptions (fontSize) };
        auto attributed = buildTextAttributedString (pp.text, font, juce::Colours::white,
                                                     style.lineSpacing, juce::Justification::topLeft);

        cache.layout.createLayout (attributed, juce::jmax (1.0f, textWidth));
    }

    cache.layout.draw (g, juce::Rectangle<float> ((float) pp.rect.getX() + margin,
                                                  (float) pp.rect.getY() + margin,
                                                  juce::jmax (1.0f, textWidth),
                                                  (float) pp.rect.getHeight() - margin * 2.0f));

    g.setColour (theme.outline.withAlpha (0.8f));
    g.drawRect (pp.rect, 1);
}

void ReaderCanvas::drawCentredMessage (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& text)
{
    g.setColour (colours::themeFor (ctrl_.getSettings().theme).textDim);
    g.setFont (EvaLookAndFeel::evaFont (17.0f));
    g.drawFittedText (text, area.reduced (24), juce::Justification::centred, 3);
}

void ReaderCanvas::drawHud (juce::Graphics& g)
{
    const auto& s = ctrl_.getSettings();
    hudPageBox_ = {};

    if (! s.showPageNumbers || ! ctrl_.hasDocument())
        return;

    const int total = ctrl_.getNumPages();
    if (total <= 0)
        return;

    const auto& theme = colours::themeFor (s.theme);
    auto area = getLocalBounds().reduced (10);
    auto box  = area.removeFromBottom (24).removeFromRight (120);
    hudPageBox_ = box;

    // 编辑中：输入框已覆盖该区域，不再绘制文字。
    if (pageEditor_ != nullptr && pageEditor_->isVisible())
        return;

    const juce::String text = juce::String (ctrl_.getCurrentPage() + 1) + " / " + juce::String (total);

    g.setColour (theme.canvasBackdrop.withAlpha (0.65f));
    g.fillRoundedRectangle (box.toFloat(), 6.0f);

    g.setColour (theme.canvasForeground);
    g.setFont (EvaLookAndFeel::evaFont (13.0f));
    g.drawText (text, box, juce::Justification::centred, false);
}

bool ReaderCanvas::scrollbarIsHorizontal() const
{
    const auto& s = ctrl_.getSettings();
    return s.mode == PageTurnMode::verticalScroll
        && s.direction != ReadingDirection::topToBottom;
}

void ReaderCanvas::drawScrollbar (juce::Graphics& g)
{
    const auto& s = ctrl_.getSettings();
    if (! s.showScrollbar || ! ctrl_.hasDocument())
        return;

    const int total = ctrl_.getNumPages();
    if (total <= 1)
        return;

    const auto area = getLocalBounds();
    const bool horizontal = scrollbarIsHorizontal();
    const int thick = 8;

    if (horizontal)
        scrollbarBounds_ = juce::Rectangle<int> (area.getX() + 6, area.getBottom() - thick - 6,
                                                 area.getWidth() - 12, thick);
    else
        scrollbarBounds_ = juce::Rectangle<int> (area.getRight() - thick - 6, area.getY() + 6,
                                                 thick, area.getHeight() - 12);

    const auto& theme = colours::themeFor (s.theme);

    g.setColour (theme.panel.withAlpha (0.55f));
    g.fillRoundedRectangle (scrollbarBounds_.toFloat(), 4.0f);

    const int cur = ctrl_.getCurrentPage();
    const float ratio = (float) cur / (float) juce::jmax (1, total - 1);

    g.setColour (theme.accentSecondary.withAlpha (0.85f));
    if (horizontal)
    {
        const float thumbW = juce::jmax (24.0f, (float) scrollbarBounds_.getWidth() / (float) total);
        const float thumbX = (float) scrollbarBounds_.getX()
                             + ratio * ((float) scrollbarBounds_.getWidth() - thumbW);
        g.fillRoundedRectangle (juce::Rectangle<float> (thumbX, (float) scrollbarBounds_.getY(),
                                                        thumbW, (float) scrollbarBounds_.getHeight()), 4.0f);
    }
    else
    {
        const float thumbH = juce::jmax (24.0f, (float) scrollbarBounds_.getHeight() / (float) total);
        const float thumbY = (float) scrollbarBounds_.getY()
                             + ratio * ((float) scrollbarBounds_.getHeight() - thumbH);
        g.fillRoundedRectangle (juce::Rectangle<float> ((float) scrollbarBounds_.getX(), thumbY,
                                                        (float) scrollbarBounds_.getWidth(), thumbH), 4.0f);
    }
}

void ReaderCanvas::scrollbarToPage (int coord)
{
    const int total = ctrl_.getNumPages();
    if (total <= 1)
        return;

    const auto b = scrollbarBounds_;
    const bool horizontal = scrollbarIsHorizontal();

    const float thumbLen = juce::jmax (24.0f,
                                       horizontal ? (float) b.getWidth() / (float) total
                                                  : (float) b.getHeight() / (float) total);

    const float ratio = horizontal
        ? juce::jlimit (0.0f, 1.0f,
                        ((float) coord - (float) b.getX() - thumbLen * 0.5f)
                            / (float) juce::jmax (1, b.getWidth() - (int) thumbLen))
        : juce::jlimit (0.0f, 1.0f,
                        ((float) coord - (float) b.getY() - thumbLen * 0.5f)
                            / (float) juce::jmax (1, b.getHeight() - (int) thumbLen));

    const int page = juce::jlimit (0, total - 1, (int) std::llround (ratio * (float) (total - 1)));
    ctrl_.goToPage (page);
}

void ReaderCanvas::beginPageEditing()
{
    const int total = ctrl_.getNumPages();
    if (total <= 0 || hudPageBox_.isEmpty())
        return;

    if (pageEditor_ == nullptr)
    {
        pageEditor_ = std::make_unique<juce::TextEditor> (juce::String::fromUTF8 ("pageEditor"));
        addAndMakeVisible (pageEditor_.get());

        pageEditor_->setInputRestrictions (5, "0123456789");
        pageEditor_->setJustification (juce::Justification::centred);
        pageEditor_->setSelectAllWhenFocused (true);
        pageEditor_->setFont (EvaLookAndFeel::evaFont (13.0f));

        const auto& theme = colours::themeFor (ctrl_.getSettings().theme);
        pageEditor_->setColour (juce::TextEditor::backgroundColourId, theme.canvasBackdrop);
        pageEditor_->setColour (juce::TextEditor::textColourId, theme.canvasForeground);
        pageEditor_->setColour (juce::TextEditor::outlineColourId, theme.accentSecondary);
        pageEditor_->setColour (juce::TextEditor::focusedOutlineColourId, theme.accentSecondary);

        pageEditor_->onReturnKey = [this] { commitPageEditing(); };
        pageEditor_->onEscapeKey = [this] { cancelPageEditing(); };
    }

    pageEditor_->setText (juce::String (ctrl_.getCurrentPage() + 1), juce::dontSendNotification);
    pageEditor_->setBounds (hudPageBox_);
    pageEditor_->setVisible (true);
    pageEditor_->grabKeyboardFocus();
    pageEditor_->selectAll();

    dragging_ = false;
    draggingScrollbar_ = false;
    repaint();
}

void ReaderCanvas::commitPageEditing()
{
    if (pageEditor_ == nullptr || ! pageEditor_->isVisible())
        return;

    const int total = ctrl_.getNumPages();
    const int page  = pageEditor_->getText().getIntValue() - 1;

    pageEditor_->setVisible (false);
    grabKeyboardFocus();

    if (total > 0)
        ctrl_.goToPage (juce::jlimit (0, total - 1, page));
}

void ReaderCanvas::cancelPageEditing()
{
    if (pageEditor_ == nullptr)
        return;

    pageEditor_->setVisible (false);
    grabKeyboardFocus();
    repaint();
}

//==============================================================================
void ReaderCanvas::changeListenerCallback (juce::ChangeBroadcaster*)
{
    const auto& s = ctrl_.getSettings();
    const int cur = ctrl_.getCurrentPage();

    if (s.mode == PageTurnMode::verticalScroll)
    {
        const bool wasVertical = (lastDirection_ == ReadingDirection::topToBottom);

        // 进入滚动模式或切换滚动轴：旧轴偏移作废。
        if (scrollIsVertical() != wasVertical || lastMode_ != PageTurnMode::verticalScroll)
        {
            scrollY_ = 0;
            scrollX_ = 0;
        }

        // 视口起始边未落在当前页 → 对齐（画布自身滚动导致的变更已提前对齐，幂等跳过）。
        if (cur >= 0 && scrollStartPage() != cur)
            scrollToPage (cur);

        lastCurrentPage_ = cur;
    }
    else
    {
        // 翻页时重置平移。
        if (cur != lastCurrentPage_)
        {
            panX_ = 0.0f;
            panY_ = 0.0f;
        }
        lastCurrentPage_ = cur;
    }

    lastMode_      = s.mode;
    lastDirection_ = s.direction;

    clampScroll();
    repaint();
}

//==============================================================================
void ReaderCanvas::handleNavigationClick (const juce::MouseEvent& e)
{
    const auto& s = ctrl_.getSettings();
    if (s.mode == PageTurnMode::verticalScroll)
        return;   // 滚动模式不靠点击翻页

    const bool rtl = (s.direction == ReadingDirection::rightToLeft);
    const bool clickedLeft = e.getPosition().x < getWidth() / 2;

    // 左半区：RTL→下一页、LTR→上一页；右半区反之。
    const bool goNext = clickedLeft ? rtl : (! rtl);
    if (goNext) ctrl_.nextPage();
    else        ctrl_.previousPage();
}

void ReaderCanvas::mouseDown (const juce::MouseEvent& e)
{
    // 页码编辑中：点击输入框外 → 取消编辑并吞掉本次点击，避免误翻页。
    if (pageEditor_ != nullptr && pageEditor_->isVisible())
    {
        if (! hudPageBox_.contains (e.getPosition()))
            cancelPageEditing();
        return;
    }

    grabKeyboardFocus();

    // 双击页码 HUD → 原位输入页码。
    if (e.getNumberOfClicks() == 2 && hudPageBox_.contains (e.getPosition()))
    {
        beginPageEditing();
        return;
    }

    if (ctrl_.getSettings().showScrollbar && scrollbarBounds_.contains (e.getPosition()))
    {
        draggingScrollbar_ = true;
        scrollbarToPage (scrollbarIsHorizontal() ? e.getPosition().getX() : e.getPosition().getY());
        return;
    }

    dragging_     = true;
    dragStart_    = e.getPosition();
    panStartX_    = panX_;
    panStartY_    = panY_;
    scrollStartY_ = scrollY_;
    scrollStartX_ = scrollX_;
}

void ReaderCanvas::mouseDrag (const juce::MouseEvent& e)
{
    if (draggingScrollbar_)
    {
        scrollbarToPage (scrollbarIsHorizontal() ? e.getPosition().getX() : e.getPosition().getY());
        return;
    }

    if (! dragging_)
        return;

    const auto d = e.getPosition() - dragStart_;

    if (ctrl_.getSettings().mode == PageTurnMode::verticalScroll)
    {
        if (scrollIsVertical())
            scrollY_ = scrollStartY_ - d.y;
        else
            scrollX_ = scrollStartX_ - d.x;

        clampScroll();
        syncCurrentPageToScroll();
    }
    else
    {
        panX_ = panStartX_ + (float) d.x;
        panY_ = panStartY_ + (float) d.y;
        clampPan();
    }

    repaint();
}

void ReaderCanvas::mouseUp (const juce::MouseEvent& e)
{
    if (draggingScrollbar_)
    {
        draggingScrollbar_ = false;
        return;
    }

    if (! dragging_)
        return;
    dragging_ = false;

    const auto d = e.getPosition() - dragStart_;
    if (d.x * d.x + d.y * d.y < 8 * 8)   // 位移很小 → 视为点击
    {
        // 点击页码 HUD 区域不翻页（留给双击跳转）。
        if (! hudPageBox_.contains (e.getPosition()))
            handleNavigationClick (e);
    }
}

void ReaderCanvas::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (! ctrl_.hasDocument())
        return;

    const auto& s = ctrl_.getSettings();

    // Ctrl / Command + 滚轮 = 缩放
    if (e.mods.isCommandDown() || e.mods.isCtrlDown())
    {
        ctrl_.setZoom (s.zoom * (wheel.deltaY > 0.0f ? 1.1f : 0.9f));
        return;
    }

    if (s.mode == PageTurnMode::verticalScroll)
    {
        const bool vertical = scrollIsVertical();
        // 横向滚动优先采用横向滚轮量，纵向滚动采用纵向滚轮量。
        const float delta = vertical
                                ? wheel.deltaY
                                : ((std::abs (wheel.deltaX) > std::abs (wheel.deltaY)) ? wheel.deltaX
                                                                                      : wheel.deltaY);

        // 三种方向均以“滚动量增大=沿读向前进”统一处理。
        const int step = (int) std::round (delta * 200.0f);
        if (vertical) scrollY_ -= step;
        else          scrollX_ -= step;

        clampScroll();
        syncCurrentPageToScroll();
        repaint();
        return;
    }

    // 单页 / 双页：普通滚轮或触控板手势翻页。
    const bool  horizontal = std::abs (wheel.deltaX) > std::abs (wheel.deltaY);
    const float delta      = horizontal ? wheel.deltaX : wheel.deltaY;
    if (std::abs (delta) < 1.0e-6f)
        return;

    // 纵向：向下滚动（deltaY<0）前进到下一页。
    // 横向：左→右阅读时向左滑（deltaX<0）前进；右→左阅读时相反。
    const bool forward = horizontal
                             ? (s.direction == ReadingDirection::leftToRight ? delta < 0.0f : delta > 0.0f)
                             : (delta < 0.0f);

    if (forward) ctrl_.nextPage();
    else         ctrl_.previousPage();
}

//==============================================================================
bool ReaderCanvas::keyPressed (const juce::KeyPress& key)
{
    const auto& s = ctrl_.getSettings();

    if (s.mode == PageTurnMode::verticalScroll)
    {
        const bool vertical = scrollIsVertical();
        const bool rtl      = (s.direction == ReadingDirection::rightToLeft);

        // 沿读向轴的方向键 / 翻页键：跳转到相邻页（滚动到该页起始边）。
        if (key == juce::KeyPress::pageDownKey || key == juce::KeyPress::spaceKey
             || (vertical && key == juce::KeyPress::downKey)
             || (! vertical && (rtl ? key == juce::KeyPress::leftKey : key == juce::KeyPress::rightKey)))
        {
            ctrl_.nextPage();
            return true;
        }
        if (key == juce::KeyPress::pageUpKey
             || (vertical && key == juce::KeyPress::upKey)
             || (! vertical && (rtl ? key == juce::KeyPress::rightKey : key == juce::KeyPress::leftKey)))
        {
            ctrl_.previousPage();
            return true;
        }
        if (key == juce::KeyPress::homeKey) { ctrl_.goToPage (0); return true; }
        if (key == juce::KeyPress::endKey)  { ctrl_.goToPage (ctrl_.getNumPages() - 1); return true; }
    }
    else
    {
        const bool rtl = (s.direction == ReadingDirection::rightToLeft);

        if (key == juce::KeyPress::leftKey)
        {
            if (rtl) ctrl_.nextPage(); else ctrl_.previousPage();
            return true;
        }
        if (key == juce::KeyPress::rightKey)
        {
            if (rtl) ctrl_.previousPage(); else ctrl_.nextPage();
            return true;
        }
        if (key == juce::KeyPress::pageDownKey || key == juce::KeyPress::spaceKey)
        {
            ctrl_.nextPage();
            return true;
        }
        if (key == juce::KeyPress::pageUpKey)
        {
            ctrl_.previousPage();
            return true;
        }
        if (key == juce::KeyPress::homeKey)
        {
            ctrl_.goToPage (0);
            return true;
        }
        if (key == juce::KeyPress::endKey)
        {
            ctrl_.goToPage (ctrl_.getNumPages() - 1);
            return true;
        }
    }

    const auto ch = key.getTextCharacter();
    if (ch == '+' || ch == '=') { ctrl_.setZoom (s.zoom * 1.1f); return true; }
    if (ch == '-')              { ctrl_.setZoom (s.zoom * 0.9f); return true; }
    if (ch == '0')              { ctrl_.setZoom (1.0f);          return true; }
    if (ch == 'b')              { cycleTheme();                  return true; }

    if (ch == 'f' || key == juce::KeyPress::F11Key || key == juce::KeyPress::escapeKey)
    {
        if (onRequestFullscreen) onRequestFullscreen();
        return true;
    }
    if (ch == 'o' && key.getModifiers().isCommandDown())
    {
        if (onRequestOpenFile) onRequestOpenFile();
        return true;
    }

    return false;
}

//==============================================================================
void ReaderCanvas::clampPan()
{
    const float vw = (float) juce::jmax (1, getWidth());
    const float vh = (float) juce::jmax (1, getHeight());
    const float cw = (float) lastContentBounds_.getWidth();
    const float ch = (float) lastContentBounds_.getHeight();

    const float maxX = juce::jmax (0.0f, (cw - vw) * 0.5f);
    const float maxY = juce::jmax (0.0f, (ch - vh) * 0.5f);

    panX_ = juce::jlimit (-maxX, maxX, panX_);
    panY_ = juce::jlimit (-maxY, maxY, panY_);
}

void ReaderCanvas::clampScroll()
{
    if (ctrl_.getSettings().mode != PageTurnMode::verticalScroll)
        return;

    std::vector<float> offsets, extents;
    const float content = computeScrollLayout (getWidth(), getHeight(), offsets, extents);

    const bool vertical = scrollIsVertical();
    const int viewportExtent = juce::jmax (1, vertical ? getHeight() : getWidth());
    const int maxScroll = juce::jmax (0, (int) std::ceil (content) - viewportExtent);

    if (vertical) scrollY_ = juce::jlimit (0, maxScroll, scrollY_);
    else          scrollX_ = juce::jlimit (0, maxScroll, scrollX_);
}

void ReaderCanvas::cycleTheme()
{
    const int count = 3;   // 与 ColourTheme 枚举数量一致
    const int next  = ((int) ctrl_.getSettings().theme + 1) % count;
    ctrl_.setTheme ((ColourTheme) next);
}

} // namespace fus::reader
