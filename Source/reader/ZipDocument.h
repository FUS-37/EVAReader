#pragma once

#include "ComicDocument.h"
#include <juce_core/juce_core.h>
#include <vector>

namespace fus::reader
{

/** 以 ZIP/CBZ 压缩包为数据源的文档。

    打开时枚举全部图片条目并按“自然顺序”排序（page2 < page10）。
    ZipFile 基于文件创建，其 createStreamForEntry() 可跨线程并发调用。
*/
class ZipDocument final : public ComicDocument
{
public:
    explicit ZipDocument (const juce::File& archive);

    bool isValid() const noexcept { return isValid_; }
    juce::String getLastError() const { return lastError_; }

    juce::String getTitle() const override;
    int getNumPages() const override;
    juce::Image decodePage (int pageIndex) override;
    juce::String getPageDescription (int pageIndex) const override;

    /** 可解码的图片扩展名（png/jpg/jpeg/gif 由 JUCE 解码，webp 由 libwebp 解码）。 */
    static bool isImageEntry (const juce::String& filename);
    static bool isSupportedArchiveExtension (const juce::String& ext);

    /** 按自然顺序收集压缩包内全部可解码图片条目的索引。 */
    static std::vector<int> collectImageEntryIndices (juce::ZipFile& zip);

    /** 解码压缩包内某个图片条目：JUCE 内置格式走 ImageFileFormat，webp 走 libwebp。 */
    static juce::Image decodeImageEntry (juce::ZipFile& zip, const juce::ZipFile::ZipEntry& entry);

private:
    juce::File file_;
    std::unique_ptr<juce::ZipFile> zip_;
    std::vector<int> pageEntries_;    // zip 条目索引，已按自然顺序排序
    bool isValid_ = false;
    juce::String lastError_;

    JUCE_DECLARE_NON_COPYABLE (ZipDocument)
};

} // namespace fus::reader
