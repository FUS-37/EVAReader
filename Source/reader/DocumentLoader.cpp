#include "DocumentLoader.h"
#include "ZipDocument.h"
#include "PdfDocument.h"
#include "EpubDocument.h"

namespace fus::reader
{

juce::String DocumentLoader::getOpenWildcard()
{
    return "*.zip;*.cbz;*.pdf;*.epub";
}

bool DocumentLoader::isSupportedExtension (const juce::String& ext)
{
    return ZipDocument::isSupportedArchiveExtension (ext)
        || PdfDocument::isPdfExtension (ext)
        || EpubDocument::isEpubExtension (ext);
}

std::unique_ptr<ComicDocument> DocumentLoader::open (const juce::File& file, juce::String& errorOut)
{
    errorOut.clear();

    if (! file.existsAsFile())
    {
        errorOut = juce::String::fromUTF8 ("文件不存在：") + file.getFullPathName();
        return {};
    }

    const auto ext = file.getFileExtension();

    if (PdfDocument::isPdfExtension (ext))
    {
        auto doc = std::make_unique<PdfDocument> (file);
        if (! doc->isValid())
        {
            errorOut = doc->getLastError();
            return {};
        }
        return doc;
    }

    if (ZipDocument::isSupportedArchiveExtension (ext))
    {
        auto doc = std::make_unique<ZipDocument> (file);
        if (! doc->isValid())
        {
            errorOut = doc->getLastError();
            return {};
        }
        return doc;
    }

    if (EpubDocument::isEpubExtension (ext))
    {
        auto doc = std::make_unique<EpubDocument> (file);
        if (! doc->isValid())
        {
            errorOut = doc->getLastError();
            return {};
        }
        return doc;
    }

    errorOut = juce::String::fromUTF8 ("不支持的文件类型：") + ext;
    return {};
}

} // namespace fus::reader
