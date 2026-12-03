#pragma once

#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>
#include <juce_events/juce_events.h>

#include "ComicDocument.h"
#include "ReaderTypes.h"
#include "PageCache.h"

#include <memory>
#include <set>
#include <vector>

namespace fus::reader
{

/** 阅读器核心控制器：持有文档、页面缓存、后台解码线程池与视图设置。

    线程模型：
      - 文档切换 / 导航 / 设置修改在消息线程调用；
      - 解码在内部 ThreadPool 上进行，完成后通过 ChangeBroadcaster 通知 UI；
      - ctrlLock_ 保护 { document_, generation_, inFlight_ }，并在“generation 校验 +
        缓存写入”之间保持原子，避免切换文档后陈旧结果污染缓存。

    UI 仅需监听 change 消息并重绘即可。
*/
class ReaderController final : public juce::ChangeBroadcaster
{
public:
    ReaderController();
    ~ReaderController() override;

    //==========================================================================
    // 文档
    bool openFile (const juce::File& file, juce::String& errorOut);
    void closeDocument();
    bool hasDocument() const;
    juce::String getDocumentTitle() const;
    juce::String getDocumentPath() const;
    int getNumPages() const;

    //==========================================================================
    // 页面访问（异步解码）
    /** 命中缓存返回图像；否则返回空并把该页排入解码队列。 */
    juce::Image getPageForDisplay (int pageIndex);
    bool isPageReady (int pageIndex) const;
    void prefetchPage (int pageIndex);

    /** 该页是否为文本页（实时渲染，无需位图解码）。 */
    bool isTextPage (int pageIndex) const;
    /** 文本页的文本内容（仅 isTextPage 为 true 时有效）。 */
    juce::String getTextContent (int pageIndex) const;

    //==========================================================================
    // 导航
    int getCurrentPage() const;
    void goToPage (int pageIndex);
    void nextPage();
    void previousPage();
    /** 当前可见页索引（单页 1 个；双页 1~2 个）。 */
    std::vector<int> getVisiblePages() const;

    //==========================================================================
    // 设置
    const ViewSettings& getSettings() const noexcept { return settings_; }
    void setSettings (const ViewSettings& newSettings);
    void setBrightness (float brightness);
    void setZoom (float zoom);
    void setTheme (ColourTheme theme);
    void setTextStyle (const TextStyle& style);
    void setShowScrollbar (bool show);
    void setPageTurnMode (PageTurnMode mode);
    void setFitMode (FitMode fit);
    void setReadingDirection (ReadingDirection direction);

    //==========================================================================
    // 状态持久化
    juce::ValueTree toValueTree() const;
    void restoreFromValueTree (const juce::ValueTree& v);

private:
    static int spreadStartFor (const ViewSettings& s, int page);
    static int navigationStepFor (const ViewSettings& s, int fromPage, bool forward);

    void applyDocument (std::unique_ptr<ComicDocument> doc, const juce::File& file);
    void requestDecode (int pageIndex);
    void cancelPending();

    std::shared_ptr<ComicDocument> document_;
    juce::String documentPath_;
    PageCache cache_;
    ViewSettings settings_;
    int currentPage_ = 0;

    juce::ThreadPool pool_ { 2 };

    juce::CriticalSection ctrlLock_;
    std::atomic<uint64_t> generation_ { 0 };
    std::set<int> inFlight_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ReaderController)
};

} // namespace fus::reader
