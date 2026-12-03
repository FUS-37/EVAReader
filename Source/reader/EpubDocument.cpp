#include "EpubDocument.h"
#include "ZipDocument.h"
#include <cstring>
#include <functional>
#include <map>
#include <set>
#include <utility>

namespace fus::reader
{

//==============================================================================
namespace
{
    /** 读取压缩包内某条目的全部文本内容；失败返回空。 */
    juce::String readEntryText (juce::ZipFile& zip, const juce::ZipFile::ZipEntry& entry)
    {
        std::unique_ptr<juce::InputStream> stream (zip.createStreamForEntry (entry));
        if (stream == nullptr)
            return {};
        return stream->readEntireStreamAsString();
    }

    /** 按条目名（区分大小写）查找 zip 条目索引；未找到返回 -1。 */
    int findEntryIndex (juce::ZipFile& zip, const juce::String& name)
    {
        for (int i = 0; i < zip.getNumEntries(); ++i)
            if (const auto* e = zip.getEntry (i))
                if (e->filename == name)
                    return i;
        return -1;
    }

    /** 规范化路径：合并 “.” 与 “..”，统一用 '/' 分隔。 */
    juce::String normalisePath (const juce::String& path)
    {
        juce::StringArray parts;
        for (const auto& seg : juce::StringArray::fromTokens (path, "/", ""))
        {
            if (seg.isEmpty() || seg == ".")
                continue;
            if (seg == "..")
            {
                if (! parts.isEmpty())
                    parts.remove (parts.size() - 1);
                continue;
            }
            parts.add (seg);
        }
        return parts.joinIntoString ("/");
    }

    /** 把 href 相对 baseDir 解析为压缩包内的绝对路径（剥离锚点/查询串）。 */
    juce::String resolveHref (const juce::String& baseDir, const juce::String& href)
    {
        auto h = href.upToFirstOccurrenceOf ("#", false, false);
        h = h.upToFirstOccurrenceOf ("?", false, false);
        h = h.trim();

        if (h.isEmpty())
            return {};

        return baseDir.isEmpty() ? normalisePath (h) : normalisePath (baseDir + "/" + h);
    }

    /** 取路径的所在目录（不含末尾 '/'）。 */
    juce::String dirOf (const juce::String& path)
    {
        const int idx = path.lastIndexOfChar ('/');
        return idx >= 0 ? path.substring (0, idx) : juce::String();
    }

    /** 从 XHTML 文本中提取首个图片引用（xlink:href 或 src）。 */
    juce::String extractFirstImageRef (const juce::String& text)
    {
        static const char* const keys[] = { "xlink:href=\"", "src=\"" };

        int bestPos = -1;
        juce::String best;

        for (auto* key : keys)
        {
            const int p = text.indexOfIgnoreCase (key);
            if (p < 0)
                continue;

            const int start = p + (int) std::strlen (key);
            const int end   = text.indexOfChar (start, '"');
            if (end < 0)
                continue;

            if (bestPos < 0 || p < bestPos)
            {
                bestPos = p;
                best    = text.substring (start, end);
            }
        }

        return best;
    }

    bool isHtmlEntry (const juce::String& filename)
    {
        const auto ext = filename.fromLastOccurrenceOf (".", false, false).toLowerCase();
        return ext == "xhtml" || ext == "html" || ext == "htm";
    }

    /** 从 XHTML 提取纯文本段落（block 级元素各为一段，段间用空行分隔）。 */
    juce::String extractTextContent (const juce::String& html)
    {
        auto xml = juce::XmlDocument::parse (html);
        if (xml == nullptr)
            return {};

        juce::StringArray paragraphs;

        std::function<void (const juce::XmlElement*)> walk = [&] (const juce::XmlElement* el)
        {
            if (el == nullptr)
                return;

            const auto tag = el->getTagName().toLowerCase();
            if (tag == "script" || tag == "style" || tag == "head" || tag == "title")
                return;

            if (tag == "p" || tag == "h1" || tag == "h2" || tag == "h3"
                 || tag == "h4" || tag == "h5" || tag == "h6" || tag == "blockquote"
                 || tag == "div" || tag == "li")
            {
                const auto t = el->getAllSubText().trim();
                if (t.isNotEmpty())
                    paragraphs.add (t);
                return;
            }

            for (auto* child : el->getChildIterator())
                walk (child);
        };

        walk (xml.get());

        if (paragraphs.isEmpty())
            return xml->getAllSubText().trim();

        return paragraphs.joinIntoString ("\n\n");
    }

    /** 把全文按样式与页面尺寸切分为若干页的 [start, end) 字符区间。 */
    std::vector<std::pair<int, int>> paginateText (const juce::String& text, const TextStyle& style)
    {
        std::vector<std::pair<int, int>> pages;
        if (text.isEmpty())
            return pages;

        const int margin     = kTextPageMargin;
        const int textWidth  = juce::jmax (1, (int) kTextPageWidth  - margin * 2);
        const int textHeight = juce::jmax (1, (int) kTextPageHeight - margin * 2);

        juce::Font font { juce::FontOptions (style.fontSize) };
        auto attributed = buildTextAttributedString (text, font, juce::Colours::black,
                                                     style.lineSpacing, juce::Justification::topLeft);

        juce::TextLayout layout;
        layout.createLayout (attributed, (float) textWidth);

        int pageStart = 0;
        float y = 0.0f;

        for (int i = 0; i < layout.getNumLines(); ++i)
        {
            auto& line = layout.getLine (i);
            const float lineHeight = line.ascent + line.descent + line.leading;

            if (i > 0 && y + lineHeight > (float) textHeight)
            {
                pages.push_back ({ pageStart, line.stringRange.getStart() });
                pageStart = line.stringRange.getStart();
                y = lineHeight;
            }
            else
            {
                y += lineHeight;
            }
        }

        if (pageStart < text.length())
            pages.push_back ({ pageStart, text.length() });

        return pages;
    }
}

//==============================================================================
bool EpubDocument::isEpubExtension (const juce::String& ext)
{
    return ext.toLowerCase().trimCharactersAtStart (".") == "epub";
}

//==============================================================================
EpubDocument::EpubDocument (const juce::File& file)
    : file_ (file)
{
    if (! file_.existsAsFile())
    {
        lastError_ = juce::String::fromUTF8 ("文件不存在");
        return;
    }

    zip_ = std::make_unique<juce::ZipFile> (file_);
    if (zip_->getNumEntries() <= 0)
    {
        lastError_ = juce::String::fromUTF8 ("无法读取 EPUB 压缩包");
        return;
    }

    // 1) META-INF/container.xml -> OPF 包文档路径
    juce::String opfPath;
    if (const int ci = findEntryIndex (*zip_, "META-INF/container.xml"); ci >= 0)
    {
        if (auto xml = juce::XmlDocument::parse (readEntryText (*zip_, *zip_->getEntry (ci))))
        {
            if (auto* rootfiles = xml->getChildByName ("rootfiles"))
            {
                if (auto* rootfile = rootfiles->getChildByName ("rootfile"))
                    opfPath = rootfile->getStringAttribute ("full-path").trim();
            }
        }
    }

    // 2) OPF -> 依 spine 顺序解析各章引用（图片或文本）
    if (opfPath.isNotEmpty())
    {
        if (const int oi = findEntryIndex (*zip_, opfPath); oi >= 0)
        {
            const auto opfDir = dirOf (opfPath);

            if (auto opf = juce::XmlDocument::parse (readEntryText (*zip_, *zip_->getEntry (oi))))
            {
                std::map<juce::String, juce::String> idToHref;
                if (auto* manifest = opf->getChildByName ("manifest"))
                    for (auto* item : manifest->getChildWithTagNameIterator ("item"))
                    {
                        const auto id   = item->getStringAttribute ("id").trim();
                        const auto href = item->getStringAttribute ("href").trim();
                        if (id.isNotEmpty() && href.isNotEmpty())
                            idToHref[id] = href;
                    }

                if (auto* spine = opf->getChildByName ("spine"))
                {
                    for (auto* ref : spine->getChildWithTagNameIterator ("itemref"))
                    {
                        const auto idref = ref->getStringAttribute ("idref").trim();
                        const auto it    = idToHref.find (idref);
                        if (it == idToHref.end())
                            continue;

                        const auto resolved = resolveHref (opfDir, it->second);
                        if (resolved.isEmpty())
                            continue;

                        const int ei = findEntryIndex (*zip_, resolved);
                        if (ei < 0)
                            continue;

                        if (ZipDocument::isImageEntry (resolved))
                        {
                            spine_.push_back ({ false, ei, -1 });
                        }
                        else if (isHtmlEntry (resolved))
                        {
                            const auto html = readEntryText (*zip_, *zip_->getEntry (ei));

                            // 优先取 XHTML 内的图片引用（图漫型 EPUB）。
                            const auto imgRef = extractFirstImageRef (html);
                            if (imgRef.isNotEmpty())
                            {
                                const auto img = resolveHref (dirOf (resolved), imgRef);
                                if (img.isNotEmpty() && ZipDocument::isImageEntry (img))
                                    if (const int ii = findEntryIndex (*zip_, img); ii >= 0)
                                    {
                                        spine_.push_back ({ false, ii, -1 });
                                        continue;
                                    }
                            }

                            // 否则提取纯文本（小说型 EPUB）。
                            const auto text = extractTextContent (html);
                            if (text.isNotEmpty())
                            {
                                spine_.push_back ({ true, -1, (int) textChapters_.size() });
                                textChapters_.push_back (text);
                            }
                        }
                    }
                }
            }
        }
    }

    rebuildPages();

    // 3) 回退：按自然顺序枚举压缩包内全部图片
    if (pages_.empty())
    {
        spine_.clear();
        textChapters_.clear();
        for (int idx : ZipDocument::collectImageEntryIndices (*zip_))
            spine_.push_back ({ false, idx, -1 });
        rebuildPages();
    }

    isValid_ = ! pages_.empty();
    if (! isValid_)
        lastError_ = juce::String::fromUTF8 ("EPUB 内未找到可显示的内容");
}

void EpubDocument::rebuildPages()
{
    pages_.clear();

    for (const auto& item : spine_)
    {
        if (! item.isText)
        {
            pages_.push_back ({ false, item.entryIndex, -1, 0, 0 });
            continue;
        }

        const auto& text = textChapters_[(size_t) item.chapterIndex];
        for (const auto& range : paginateText (text, textStyle_))
            pages_.push_back ({ true, -1, item.chapterIndex, range.first, range.second });
    }
}

void EpubDocument::setTextStyle (const TextStyle& style)
{
    if (style == textStyle_)
        return;

    textStyle_ = style;
    rebuildPages();
}

juce::String EpubDocument::getTitle() const
{
    return file_.getFileNameWithoutExtension();
}

int EpubDocument::getNumPages() const
{
    return (int) pages_.size();
}

juce::Image EpubDocument::decodePage (int pageIndex)
{
    if (zip_ == nullptr || pageIndex < 0 || pageIndex >= (int) pages_.size())
        return {};

    const auto& page = pages_[(size_t) pageIndex];

    if (page.isText)
        return {};   // 文本页由 UI 实时渲染，不走位图解码

    if (const auto* entry = zip_->getEntry (page.entryIndex))
        return ZipDocument::decodeImageEntry (*zip_, *entry);
    return {};
}

bool EpubDocument::isTextPage (int pageIndex) const
{
    return pageIndex >= 0 && pageIndex < (int) pages_.size()
        && pages_[(size_t) pageIndex].isText;
}

juce::String EpubDocument::getTextContent (int pageIndex) const
{
    if (pageIndex < 0 || pageIndex >= (int) pages_.size())
        return {};

    const auto& page = pages_[(size_t) pageIndex];
    if (! page.isText)
        return {};

    return textChapters_[(size_t) page.chapterIndex].substring (page.startOffset, page.endOffset);
}

juce::String EpubDocument::getPageDescription (int pageIndex) const
{
    if (zip_ == nullptr || pageIndex < 0 || pageIndex >= (int) pages_.size())
        return {};

    const auto& page = pages_[(size_t) pageIndex];

    if (! page.isText)
    {
        if (const auto* entry = zip_->getEntry (page.entryIndex))
            return entry->filename;
        return {};
    }

    return juce::String::fromUTF8 ("文本") + juce::String (page.chapterIndex + 1);
}

} // namespace fus::reader
