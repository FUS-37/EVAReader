#include "ReaderController.h"
#include "DocumentLoader.h"

namespace fus::reader
{

//==============================================================================
ReaderController::ReaderController()
{
    // 8 张 / 256MB 上限；单张漫画页通常 2~30MB，足以覆盖当前页 ± 数页。
    cache_.setLimits (8, 256u * 1024u * 1024u);
}

ReaderController::~ReaderController()
{
    {
        const juce::ScopedLock sl (ctrlLock_);
        ++generation_;   // 令所有在途任务的结果失效
    }

    pool_.removeAllJobs (true, 10000);
}

//==============================================================================
int ReaderController::spreadStartFor (const ViewSettings& s, int page)
{
    if (s.mode != PageTurnMode::doublePage)
        return page;

    if (s.doublePageCoverAlone)
    {
        if (page <= 0)
            return 0;
        return 1 + ((page - 1) / 2) * 2;
    }

    return (page / 2) * 2;
}

int ReaderController::navigationStepFor (const ViewSettings& s, int fromPage, bool forward)
{
    if (s.mode != PageTurnMode::doublePage)
        return 1;

    if (s.doublePageCoverAlone)
        return forward ? ((fromPage <= 0) ? 1 : 2) : ((fromPage <= 1) ? 1 : 2);

    return 2;
}

//==============================================================================
bool ReaderController::openFile (const juce::File& file, juce::String& errorOut)
{
    auto doc = DocumentLoader::open (file, errorOut);
    if (doc == nullptr)
        return false;

    applyDocument (std::move (doc), file);
    return true;
}

void ReaderController::applyDocument (std::unique_ptr<ComicDocument> doc, const juce::File& file)
{
    cancelPending();

    {
        const juce::ScopedLock sl (ctrlLock_);
        ++generation_;   // 之后入队的解码任务才属于新文档
    }

    cache_.clear();

    document_ = std::move (doc);
    documentPath_ = file.getFullPathName();
    currentPage_ = 0;

    sendChangeMessage();
}

void ReaderController::closeDocument()
{
    cancelPending();

    {
        const juce::ScopedLock sl (ctrlLock_);
        ++generation_;
    }

    cache_.clear();
    document_.reset();
    documentPath_.clear();
    currentPage_ = 0;

    sendChangeMessage();
}

bool ReaderController::hasDocument() const
{
    return document_ != nullptr;
}

juce::String ReaderController::getDocumentTitle() const
{
    return document_ != nullptr ? document_->getTitle() : juce::String();
}

juce::String ReaderController::getDocumentPath() const
{
    return documentPath_;
}

int ReaderController::getNumPages() const
{
    return document_ != nullptr ? document_->getNumPages() : 0;
}

//==============================================================================
juce::Image ReaderController::getPageForDisplay (int pageIndex)
{
    if (document_ == nullptr || pageIndex < 0 || pageIndex >= document_->getNumPages())
        return {};

    if (auto image = cache_.get (pageIndex); image.isValid())
        return image;

    requestDecode (pageIndex);
    return {};
}

bool ReaderController::isPageReady (int pageIndex) const
{
    return cache_.contains (pageIndex);
}

void ReaderController::prefetchPage (int pageIndex)
{
    if (document_ == nullptr || pageIndex < 0 || pageIndex >= document_->getNumPages())
        return;

    if (document_->isTextPage (pageIndex))
        return;   // 文本页实时渲染，无需预解码

    if (! cache_.contains (pageIndex))
        requestDecode (pageIndex);
}

bool ReaderController::isTextPage (int pageIndex) const
{
    return document_ != nullptr && document_->isTextPage (pageIndex);
}

juce::String ReaderController::getTextContent (int pageIndex) const
{
    return document_ != nullptr ? document_->getTextContent (pageIndex) : juce::String();
}

void ReaderController::requestDecode (int pageIndex)
{
    auto doc = document_;                 // 共享持有，解码期间文档不会被销毁
    if (doc == nullptr)
        return;
    if (pageIndex < 0 || pageIndex >= doc->getNumPages())
        return;

    uint64_t gen = 0;
    {
        const juce::ScopedLock sl (ctrlLock_);
        if (inFlight_.count (pageIndex) > 0)
            return;
        inFlight_.insert (pageIndex);
        gen = generation_.load();
    }

    pool_.addJob ([this, doc, pageIndex, gen]
    {
        juce::Image image = doc->decodePage (pageIndex);

        bool cached = false;
        {
            const juce::ScopedLock sl (ctrlLock_);
            inFlight_.erase (pageIndex);

            // generation 校验与缓存写入保持原子，杜绝切换文档后写入陈旧页。
            if (gen == generation_.load())
            {
                cache_.put (pageIndex, std::move (image));
                cached = true;
            }
        }

        if (cached)
            sendChangeMessage();
    });
}

void ReaderController::cancelPending()
{
    // 注意：不可持有 ctrlLock_ 调用 removeAllJobs，否则在途任务收尾时抢锁会死锁。
    pool_.removeAllJobs (true, 4000);

    const juce::ScopedLock sl (ctrlLock_);
    inFlight_.clear();
}

//==============================================================================
int ReaderController::getCurrentPage() const
{
    return currentPage_;
}

void ReaderController::goToPage (int pageIndex)
{
    if (document_ == nullptr)
        return;

    const int n = document_->getNumPages();
    if (n <= 0)
        return;

    const int snapped = spreadStartFor (settings_, juce::jlimit (0, n - 1, pageIndex));
    if (snapped == currentPage_)
        return;

    currentPage_ = snapped;

    // 预取相邻页，降低翻页时的等待。
    for (int i = 1; i <= 2; ++i)
        prefetchPage (currentPage_ + i);

    sendChangeMessage();
}

void ReaderController::nextPage()
{
    if (document_ == nullptr)
        return;
    goToPage (currentPage_ + navigationStepFor (settings_, currentPage_, true));
}

void ReaderController::previousPage()
{
    if (document_ == nullptr)
        return;
    goToPage (currentPage_ - navigationStepFor (settings_, currentPage_, false));
}

std::vector<int> ReaderController::getVisiblePages() const
{
    std::vector<int> pages;

    if (document_ == nullptr)
        return pages;

    const int n = document_->getNumPages();

    if (settings_.mode == PageTurnMode::doublePage)
    {
        const int start = spreadStartFor (settings_, currentPage_);
        for (int i = 0; i < 2; ++i)
        {
            const int p = start + i;
            if (p >= 0 && p < n)
                pages.push_back (p);
        }
    }
    else if (currentPage_ >= 0 && currentPage_ < n)
    {
        pages.push_back (currentPage_);
    }

    return pages;
}

//==============================================================================
void ReaderController::setSettings (const ViewSettings& newSettings)
{
    const bool textStyleChanged = (newSettings.textStyle != settings_.textStyle);

    settings_ = newSettings;

    // topToBottom 仅对连续滚动有意义；切回单页 / 双页时回退到左→右（默认）。
    if (settings_.mode != PageTurnMode::verticalScroll
         && settings_.direction == ReadingDirection::topToBottom)
        settings_.direction = ReadingDirection::leftToRight;

    // 适配宽度 / 高度时缩放固定为 1：缩放会破坏“恰好贴合宽/高”的语义。
    if (settings_.fit == FitMode::fitWidth || settings_.fit == FitMode::fitHeight)
        settings_.zoom = 1.0f;

    // 文本样式变化会改变文本页数，需在无在途解码时重分页并清空缓存。
    if (textStyleChanged && document_ != nullptr)
    {
        cancelPending();
        document_->setTextStyle (settings_.textStyle);
        cache_.clear();
    }

    if (document_ != nullptr)
    {
        const int n = document_->getNumPages();
        if (n > 0)
            currentPage_ = spreadStartFor (settings_, juce::jlimit (0, n - 1, currentPage_));
        else
            currentPage_ = 0;
    }

    sendChangeMessage();
}

void ReaderController::setBrightness (float brightness)
{
    auto s = settings_;
    s.brightness = juce::jlimit (kMinBrightness, kMaxBrightness, brightness);
    setSettings (s);
}

void ReaderController::setZoom (float zoom)
{
    auto s = settings_;
    s.zoom = juce::jlimit (kMinZoom, kMaxZoom, zoom);
    setSettings (s);
}

void ReaderController::setTheme (ColourTheme theme)
{
    auto s = settings_;
    s.theme = theme;
    setSettings (s);
}

void ReaderController::setTextStyle (const TextStyle& style)
{
    auto s = settings_;
    s.textStyle = style;
    setSettings (s);
}

void ReaderController::setShowScrollbar (bool show)
{
    auto s = settings_;
    s.showScrollbar = show;
    setSettings (s);
}

void ReaderController::setPageTurnMode (PageTurnMode mode)
{
    auto s = settings_;
    s.mode = mode;
    setSettings (s);
}

void ReaderController::setFitMode (FitMode fit)
{
    auto s = settings_;
    s.fit = fit;
    setSettings (s);
}

void ReaderController::setReadingDirection (ReadingDirection direction)
{
    auto s = settings_;
    s.direction = direction;
    setSettings (s);
}

//==============================================================================
juce::ValueTree ReaderController::toValueTree() const
{
    auto v = settingsToValueTree (settings_);
    v.setProperty ("filePath", documentPath_, nullptr);
    v.setProperty ("currentPage", currentPage_, nullptr);
    return v;
}

void ReaderController::restoreFromValueTree (const juce::ValueTree& v)
{
    settings_ = settingsFromValueTree (v);

    const auto path = v.getProperty ("filePath").toString();
    if (path.isNotEmpty() && document_ == nullptr)
    {
        juce::String error;
        openFile (juce::File (path), error);   // 失败则仅恢复设置
    }

    if (document_ != nullptr)
        goToPage ((int) v.getProperty ("currentPage", 0));

    sendChangeMessage();
}

} // namespace fus::reader
