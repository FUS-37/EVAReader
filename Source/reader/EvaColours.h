#pragma once

#include <juce_graphics/juce_graphics.h>

#include "ReaderTypes.h"

namespace fus::reader::colours
{

/** 一套全局配色主题（影响窗口、工具栏、画布、控件等所有 UI）。 */
struct Theme
{
    juce::Colour windowBackground;   // 顶层窗口背景
    juce::Colour canvasBackdrop;     // 页面纸背
    juce::Colour panel;              // 工具栏 / 面板背景
    juce::Colour panelLit;           // 面板高亮
    juce::Colour accent;             // 主强调色
    juce::Colour accentLit;          // 主强调高亮
    juce::Colour accentSecondary;    // 次强调色（初号机=荧光绿）
    juce::Colour textPrimary;
    juce::Colour textDim;
    juce::Colour outline;
    juce::Colour canvasBackground;   // 画布底色
    juce::Colour canvasForeground;   // 画布前景（页码 / 边框）
};

/** 按主题返回一套全局配色。 */
inline Theme themeFor (ColourTheme t)
{
    switch (t)
    {
        case ColourTheme::unitZero:   // 零号机：橙 + 荧光白
            return { juce::Colour (0xff181210),
                     juce::Colour (0xff0f0a08),
                     juce::Colour (0xff332014),
                     juce::Colour (0xff4d2f1a),
                     juce::Colour (0xffff7a1a),
                     juce::Colour (0xffffa04d),
                     juce::Colour (0xffffffff),
                     juce::Colour (0xfff5ece2),
                     juce::Colour (0xffb59a7f),
                     juce::Colour (0xff63503a),
                     juce::Colour (0xff1a120c),
                     juce::Colour (0xffb59a7f) };

        case ColourTheme::unitTwo:   // 二号机：红 + 荧光黄
            return { juce::Colour (0xff180f12),
                     juce::Colour (0xff0f090b),
                     juce::Colour (0xff33161d),
                     juce::Colour (0xff4d2030),
                     juce::Colour (0xffff0000),
                     juce::Colour (0xffff4d4d),
                     juce::Colour (0xfffff200),
                     juce::Colour (0xfff5e8ea),
                     juce::Colour (0xffb58a90),
                     juce::Colour (0xff633a42),
                     juce::Colour (0xff1a0f12),
                     juce::Colour (0xffb58a90) };

        case ColourTheme::unitOne:   // 初号机：紫 + 荧光绿
        default:
            return { juce::Colour (0xff121018),
                     juce::Colour (0xff0a0910),
                     juce::Colour (0xff241733),
                     juce::Colour (0xff35204d),
                     juce::Colour (0xff7b2d8e),
                     juce::Colour (0xffa95fd0),
                     juce::Colour (0xff5cf25c),
                     juce::Colour (0xffeae6f5),
                     juce::Colour (0xff9a92b5),
                     juce::Colour (0xff4a3a63),
                     juce::Colour (0xff141220),
                     juce::Colour (0xff9a92b5) };
    }
}

} // namespace fus::reader::colours
