#pragma once

#include <juce_graphics/juce_graphics.h>

#include "ReaderTypes.h"

namespace fus::reader
{

/** 构建文本排版用的富文本：段落间空行用半高字体，使段落间距约为普通行高的一半。

    EPUB 纯文本以 "\n\n" 分隔段落；这里把第二个换行（空行）改用半高字体，
    从而压扁段落之间的空白行。分页与实时渲染共用此函数，保证边界一致。
*/
inline juce::AttributedString buildTextAttributedString (const juce::String& text,
                                                         const juce::Font& font,
                                                         juce::Colour colour,
                                                         float lineSpacing,
                                                         juce::Justification justification)
{
    juce::AttributedString a;
    a.setWordWrap (juce::AttributedString::byWord);
    a.setLineSpacing (lineSpacing);
    a.setJustification (justification);

    const juce::Font halfFont = font.withHeight (juce::jmax (1.0f, font.getHeight() * 0.5f));

    int pos = 0;
    while (pos < text.length())
    {
        const int nl  = text.indexOf (pos, "\n\n");
        const int end = (nl < 0) ? text.length() : nl;

        if (end > pos)
            a.append (text.substring (pos, end), font, colour);

        if (nl < 0)
            break;

        a.append ("\n", font, colour);      // 结束上一段
        a.append ("\n", halfFont, colour);  // 空行（半高）

        pos = nl + 2;
    }

    return a;
}

/** 漫画文档的抽象接口。

    decodePage() 可能被后台线程并发调用（ZIP 来自文件时是线程安全的），
    实现需保证自身线程安全或自行加锁。
*/
class ComicDocument
{
public:
    // JUCE_DECLARE_NON_COPYABLE 声明了被删除的拷贝构造，属于“用户声明的构造函数”，
    // 会抑制隐式默认构造的生成，故必须显式恢复默认构造。
    ComicDocument() = default;

    virtual ~ComicDocument() = default;

    /** 文档标题（通常是文件名）。 */
    virtual juce::String getTitle() const = 0;

    /** 页面总数，恒 >= 0。 */
    virtual int getNumPages() const = 0;

    /** 解码某页为图像；失败返回空 Image。pageIndex 必须在 [0, getNumPages()) 内。 */
    virtual juce::Image decodePage (int pageIndex) = 0;

    /** 该页的简短描述（压缩包内文件名 / PDF 页码），用于提示。 */
    virtual juce::String getPageDescription (int pageIndex) const = 0;

    /** 设置文本（小说）渲染样式；仅对支持文本渲染的文档有意义。 */
    virtual void setTextStyle (const TextStyle&) {}

    /** 该页是否为文本页（由 UI 实时排版渲染，而非 decodePage 返回位图）。 */
    virtual bool isTextPage (int /*pageIndex*/) const { return false; }

    /** 返回文本页的文本内容（仅 isTextPage 为 true 时有效）。 */
    virtual juce::String getTextContent (int /*pageIndex*/) const { return {}; }

    JUCE_DECLARE_NON_COPYABLE (ComicDocument)
};

} // namespace fus::reader
