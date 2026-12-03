#pragma once

#include "ComicDocument.h"
#include <juce_core/juce_core.h>
#include <vector>

namespace fus::reader
{

/** 以 EPUB 电子书为数据源的文档，同时支持图片与纯文本（小说）章节。

    EPUB 本质是 ZIP 容器：读取 META-INF/container.xml 定位 OPF 包文档，
    再按 OPF 的 <spine> 阅读顺序解析各章引用。引用为图片时作为页面；
    为 XHTML 时提取其纯文本，按 TextStyle 分页渲染成位图页面。若无法解析
    出版式内容，则回退为按自然顺序枚举压缩包内全部图片。
*/
class EpubDocument final : public ComicDocument
{
public:
    explicit EpubDocument (const juce::File& file);

    bool isValid() const noexcept { return isValid_; }
    juce::String getLastError() const { return lastError_; }

    juce::String getTitle() const override;
    int getNumPages() const override;
    juce::Image decodePage (int pageIndex) override;
    juce::String getPageDescription (int pageIndex) const override;
    void setTextStyle (const TextStyle&) override;
    bool isTextPage (int pageIndex) const override;
    juce::String getTextContent (int pageIndex) const override;

    static bool isEpubExtension (const juce::String& ext);

private:
    struct SpineItem
    {
        bool isText = false;
        int entryIndex = -1;    // 图片页：zip 条目索引
        int chapterIndex = -1;  // 文本页：指向 textChapters_
    };

    struct Page
    {
        bool isText = false;
        int entryIndex = -1;      // 图片页
        int chapterIndex = -1;    // 文本页
        int startOffset = 0;      // 文本页起始偏移
        int endOffset = 0;        // 文本页结束偏移
    };

    void rebuildPages();

    juce::File file_;
    std::unique_ptr<juce::ZipFile> zip_;
    std::vector<SpineItem> spine_;
    std::vector<juce::String> textChapters_;
    std::vector<Page> pages_;
    TextStyle textStyle_;
    bool isValid_ = false;
    juce::String lastError_;

    JUCE_DECLARE_NON_COPYABLE (EpubDocument)
};

} // namespace fus::reader
