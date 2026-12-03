#pragma once

#include "ComicDocument.h"

namespace fus::reader
{

/** 根据文件扩展名分派到具体文档实现。 */
class DocumentLoader
{
public:
    /** 文件对话框使用的通配符，例如 "*.zip;*.cbz;*.pdf;*.epub"。 */
    static juce::String getOpenWildcard();

    /** 打开文档；失败返回 nullptr 并把原因写入 errorOut。 */
    static std::unique_ptr<ComicDocument> open (const juce::File& file, juce::String& errorOut);

    /** 是否属于本插件支持的扩展名。 */
    static bool isSupportedExtension (const juce::String& ext);
};

} // namespace fus::reader
