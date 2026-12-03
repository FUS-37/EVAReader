#include "ZipDocument.h"

#include <webp/decode.h>

#include <algorithm>

namespace fus::reader
{

//==============================================================================
namespace
{
    /** 用 libwebp 解码内存中的 WebP 数据；失败返回空图像。
        返回的 RGBA（非预乘）需转换为 JUCE 的预乘 ARGB。
    */
    juce::Image decodeWebpData (const void* data, size_t dataSize)
    {
        if (data == nullptr || dataSize == 0)
            return {};

        int width = 0, height = 0;
        auto* bytes = static_cast<const uint8_t*> (data);

        if (WebPGetInfo (bytes, dataSize, &width, &height) == 0 || width <= 0 || height <= 0)
            return {};

        uint8_t* rgba = WebPDecodeRGBA (bytes, dataSize, &width, &height);
        if (rgba == nullptr || width <= 0 || height <= 0)
        {
            WebPFree (rgba);
            return {};
        }

        juce::Image image (juce::Image::ARGB, width, height, true);
        {
            const juce::Image::BitmapData dest (image, juce::Image::BitmapData::writeOnly);

            for (int y = 0; y < height; ++y)
            {
                const uint8_t* src = rgba + (size_t) y * (size_t) width * 4u;
                auto* dst = reinterpret_cast<juce::PixelARGB*> (dest.getLinePointer (y));

                for (int x = 0; x < width; ++x, src += 4)
                {
                    juce::PixelARGB pixel (src[3], src[0], src[1], src[2]);
                    pixel.premultiply();
                    dst[x] = pixel;
                }
            }
        }

        WebPFree (rgba);
        return image;
    }

    bool isWebpEntry (const juce::String& filename)
    {
        return filename.fromLastOccurrenceOf (".", false, false).toLowerCase() == "webp";
    }

    /** 数字段按数值比较的自然顺序，避免 page10 排在 page2 之前。 */
    int naturalCompare (const juce::String& a, const juce::String& b)
    {
        const int la = a.length();
        const int lb = b.length();
        int i = 0, j = 0;

        while (i < la && j < lb)
        {
            const juce::juce_wchar ca = a[i];
            const juce::juce_wchar cb = b[j];

            if (juce::CharacterFunctions::isDigit (ca) && juce::CharacterFunctions::isDigit (cb))
            {
                const int si = i, sj = j;
                while (i < la && juce::CharacterFunctions::isDigit (a[i])) ++i;
                while (j < lb && juce::CharacterFunctions::isDigit (b[j])) ++j;

                const auto va = a.substring (si, i).getLargeIntValue();
                const auto vb = b.substring (sj, j).getLargeIntValue();
                if (va != vb)
                    return va < vb ? -1 : 1;
            }
            else
            {
                const auto xa = juce::CharacterFunctions::toLowerCase (ca);
                const auto xb = juce::CharacterFunctions::toLowerCase (cb);
                if (xa != xb)
                    return xa < xb ? -1 : 1;
                ++i;
                ++j;
            }
        }

        if (i < la) return 1;
        if (j < lb) return -1;
        return 0;
    }
}

//==============================================================================
bool ZipDocument::isImageEntry (const juce::String& filename)
{
    // 忽略以 '.' 或 '_' 开头的隐藏条目（macOS 归档常见）。
    const auto base = juce::File::createFileWithoutCheckingPath (filename).getFileName();
    if (base.startsWithChar ('.') || base.startsWithChar ('_'))
        return false;

    const auto ext = filename.fromLastOccurrenceOf (".", false, false).toLowerCase();
    return ext == "png" || ext == "jpg" || ext == "jpeg" || ext == "gif" || ext == "webp";
}

bool ZipDocument::isSupportedArchiveExtension (const juce::String& ext)
{
    const auto e = ext.toLowerCase().trimCharactersAtStart (".");
    return e == "zip" || e == "cbz";
}

std::vector<int> ZipDocument::collectImageEntryIndices (juce::ZipFile& zip)
{
    struct Item { juce::String name; int index; };
    std::vector<Item> items;

    const int numEntries = zip.getNumEntries();
    for (int i = 0; i < numEntries; ++i)
    {
        const auto* entry = zip.getEntry (i);
        if (entry == nullptr || entry->isSymbolicLink)
            continue;
        if (! isImageEntry (entry->filename))
            continue;

        items.push_back ({ entry->filename, i });
    }

    std::sort (items.begin(), items.end(),
               [] (const Item& x, const Item& y)
               {
                   const int c = naturalCompare (x.name, y.name);
                   return c != 0 ? c < 0 : x.index < y.index;
               });

    std::vector<int> indices;
    indices.reserve (items.size());
    for (const auto& item : items)
        indices.push_back (item.index);

    return indices;
}

//==============================================================================
juce::Image ZipDocument::decodeImageEntry (juce::ZipFile& zip, const juce::ZipFile::ZipEntry& entry)
{
    std::unique_ptr<juce::InputStream> stream (zip.createStreamForEntry (entry));
    if (stream == nullptr)
        return {};

    if (! isWebpEntry (entry.filename))
        return juce::ImageFileFormat::loadFrom (*stream);

    juce::MemoryBlock block;
    stream->readIntoMemoryBlock (block);
    return decodeWebpData (block.getData(), block.getSize());
}

//==============================================================================
ZipDocument::ZipDocument (const juce::File& archive)
    : file_ (archive)
{
    if (! file_.existsAsFile())
    {
        lastError_ = juce::String::fromUTF8 ("压缩包不存在");
        return;
    }

    zip_ = std::make_unique<juce::ZipFile> (file_);
    pageEntries_ = collectImageEntryIndices (*zip_);

    isValid_ = ! pageEntries_.empty();
    if (! isValid_)
        lastError_ = juce::String::fromUTF8 ("压缩包内未找到可解码的图片");
}

juce::String ZipDocument::getTitle() const
{
    return file_.getFileNameWithoutExtension();
}

int ZipDocument::getNumPages() const
{
    return (int) pageEntries_.size();
}

juce::Image ZipDocument::decodePage (int pageIndex)
{
    if (zip_ == nullptr || pageIndex < 0 || pageIndex >= (int) pageEntries_.size())
        return {};

    const auto* entry = zip_->getEntry (pageEntries_[(size_t) pageIndex]);
    if (entry == nullptr)
        return {};

    return decodeImageEntry (*zip_, *entry);
}

juce::String ZipDocument::getPageDescription (int pageIndex) const
{
    if (zip_ == nullptr || pageIndex < 0 || pageIndex >= (int) pageEntries_.size())
        return {};

    if (const auto* entry = zip_->getEntry (pageEntries_[(size_t) pageIndex]))
        return entry->filename;

    return {};
}

} // namespace fus::reader
