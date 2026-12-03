#pragma once

#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>

namespace fus::reader
{

/** 翻页模式。 */
enum class PageTurnMode
{
    singlePage = 0,   // 单页
    doublePage,       // 双页（对开）
    verticalScroll    // 连续滚动（条漫）
};

/** 阅读方向。

    单页 / 双页：leftToRight / rightToLeft 决定翻页顺序；
    连续滚动：三者决定滚动轴与方向（topToBottom 为纵向，其余为横向）。
*/
enum class ReadingDirection
{
    leftToRight = 0,
    rightToLeft,
    topToBottom
};

/** 连续滚动方向的可选枚举值，顺序与 scrollDirectionNames() 一一对应。 */
inline constexpr ReadingDirection kScrollDirectionOrder[] =
{
    ReadingDirection::topToBottom,
    ReadingDirection::leftToRight,
    ReadingDirection::rightToLeft
};

inline constexpr int kScrollDirectionCount =
    (int) (sizeof (kScrollDirectionOrder) / sizeof (kScrollDirectionOrder[0]));

/** 适配方式：决定页面在视口内的基准缩放。 */
enum class FitMode
{
    fitPage = 0,   // 整页适配（宽高取小）
    fitWidth,      // 适配宽度
    fitHeight,     // 适配高度
    actualSize     // 原始尺寸
};

/** 全局配色主题（EVA 机体配色）。 */
enum class ColourTheme
{
    unitZero = 0,   // 零号机：橙
    unitOne,        // 初号机：紫 + 荧光绿
    unitTwo         // 二号机：红
};

/** 文本（小说）渲染样式，仅对 EPUB 纯文本章节生效。 */
struct TextStyle
{
    float fontSize = 36.0f;      // 字号（逻辑像素）
    float lineSpacing = 1.5f;    // 行距倍数

    bool operator== (const TextStyle& o) const
    {
        return fontSize == o.fontSize && lineSpacing == o.lineSpacing;
    }
    bool operator!= (const TextStyle& o) const { return ! (*this == o); }
};

/** 视图设置：全部为纯数据，可整块序列化。 */
struct ViewSettings
{
    PageTurnMode      mode      = PageTurnMode::singlePage;
    ReadingDirection  direction = ReadingDirection::leftToRight;   // 默认左→右
    FitMode           fit       = FitMode::fitHeight;
    ColourTheme       theme     = ColourTheme::unitOne;

    float brightness = 1.0f;   // 0.2 .. 1.8，1.0 为原始亮度
    float zoom       = 1.0f;   // 0.25 .. 4.0，在 fit 基准缩放上再乘

    TextStyle textStyle;

    bool doublePageCoverAlone = true;   // 双页模式下首页单独显示
    bool showPageNumbers      = true;
    bool showScrollbar        = true;   // 是否显示右侧滚动条
};

inline constexpr float kMinBrightness = 0.2f;
inline constexpr float kMaxBrightness = 1.8f;
inline constexpr float kMinZoom       = 0.25f;
inline constexpr float kMaxZoom       = 4.0f;

inline constexpr float kMinTextFontSize    = 12.0f;
inline constexpr float kMaxTextFontSize    = 56.0f;
inline constexpr float kMinTextLineSpacing = 0.5f;
inline constexpr float kMaxTextLineSpacing = 2.0f;
inline constexpr int   kTextPageMargin     = 72;   // 文本页固定边距（逻辑像素）

// 文本页的逻辑排版尺寸（高/宽比用于布局，实际绘制按视口缩放实时渲染）。
inline constexpr float kTextPageWidth  = 900.0f;
inline constexpr float kTextPageHeight = 1200.0f;
inline constexpr float kTextPageAspect = kTextPageHeight / kTextPageWidth;   // 高 / 宽

inline juce::StringArray pageTurnModeNames()
{
    return { juce::String::fromUTF8 ("单页"),
             juce::String::fromUTF8 ("双页"),
             juce::String::fromUTF8 ("连续滚动") };
}

inline juce::StringArray fitModeNames()
{
    return { juce::String::fromUTF8 ("整页"),
             juce::String::fromUTF8 ("适配宽度"),
             juce::String::fromUTF8 ("适配高度"),
             juce::String::fromUTF8 ("原始尺寸") };
}

inline juce::StringArray colourThemeNames()
{
    return { juce::String::fromUTF8 ("零号机"),
             juce::String::fromUTF8 ("初号机"),
             juce::String::fromUTF8 ("二号机") };
}

inline juce::StringArray readingDirectionNames()
{
    return { juce::String::fromUTF8 ("左→右"),
             juce::String::fromUTF8 ("右→左") };
}

/** 连续滚动模式下“方向”下拉的名称，顺序与 kScrollDirectionOrder 一一对应。 */
inline juce::StringArray scrollDirectionNames()
{
    return { juce::String::fromUTF8 ("上→下"),
             juce::String::fromUTF8 ("左→右"),
             juce::String::fromUTF8 ("右→左") };
}

/** 将设置写入 ValueTree，字段名与结构在此集中定义，避免读写不一致。 */
inline juce::ValueTree settingsToValueTree (const ViewSettings& s)
{
    juce::ValueTree v ("EVAREADER_STATE");
    v.setProperty ("mode",                 (int) s.mode,              nullptr);
    v.setProperty ("direction",            (int) s.direction,         nullptr);
    v.setProperty ("fit",                  (int) s.fit,               nullptr);
    v.setProperty ("theme",                (int) s.theme,             nullptr);
    v.setProperty ("brightness",           (double) s.brightness,     nullptr);
    v.setProperty ("zoom",                 (double) s.zoom,           nullptr);
    v.setProperty ("textFontSize",         (double) s.textStyle.fontSize,    nullptr);
    v.setProperty ("textLineSpacing",      (double) s.textStyle.lineSpacing, nullptr);
    v.setProperty ("doublePageCoverAlone", s.doublePageCoverAlone,    nullptr);
    v.setProperty ("showPageNumbers",      s.showPageNumbers,         nullptr);
    v.setProperty ("showScrollbar",        s.showScrollbar,           nullptr);
    return v;
}

/** 从 ValueTree 还原设置；越界值用默认值兜底。 */
inline ViewSettings settingsFromValueTree (const juce::ValueTree& v)
{
    ViewSettings s;

    auto clampInt = [] (int value, int lo, int hi, int fallback)
    {
        return (value < lo || value > hi) ? fallback : value;
    };

    s.mode      = (PageTurnMode)     clampInt ((int) v.getProperty ("mode",       (int) s.mode),      0, 2, (int) PageTurnMode::singlePage);
    s.direction = (ReadingDirection) clampInt ((int) v.getProperty ("direction",  (int) s.direction), 0, 2, (int) ReadingDirection::leftToRight);
    s.fit       = (FitMode)          clampInt ((int) v.getProperty ("fit",        (int) s.fit),       0, 3, (int) FitMode::fitHeight);
    s.theme     = (ColourTheme)      clampInt ((int) v.getProperty ("theme",      (int) s.theme),     0, 2, (int) ColourTheme::unitOne);

    s.brightness = juce::jlimit (kMinBrightness, kMaxBrightness, (float) (double) v.getProperty ("brightness", (double) s.brightness));
    s.zoom       = juce::jlimit (kMinZoom,       kMaxZoom,       (float) (double) v.getProperty ("zoom",       (double) s.zoom));

    s.textStyle.fontSize     = juce::jlimit (kMinTextFontSize,    kMaxTextFontSize,
                                             (float) (double) v.getProperty ("textFontSize",    (double) s.textStyle.fontSize));
    s.textStyle.lineSpacing  = juce::jlimit (kMinTextLineSpacing, kMaxTextLineSpacing,
                                             (float) (double) v.getProperty ("textLineSpacing", (double) s.textStyle.lineSpacing));

    s.doublePageCoverAlone = (bool) v.getProperty ("doublePageCoverAlone", s.doublePageCoverAlone);
    s.showPageNumbers      = (bool) v.getProperty ("showPageNumbers",      s.showPageNumbers);
    s.showScrollbar        = (bool) v.getProperty ("showScrollbar",        s.showScrollbar);
    return s;
}

} // namespace fus::reader
