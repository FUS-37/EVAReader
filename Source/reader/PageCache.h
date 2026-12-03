#pragma once

#include <juce_graphics/juce_graphics.h>
#include <list>
#include <unordered_map>

namespace fus::reader
{

/** 已解码页面的 LRU 缓存，同时受“条目数”和“总字节数”双重限制。

    自身线程安全（内部 CriticalSection）。Image 为引用计数，拷贝廉价。
*/
class PageCache
{
public:
    explicit PageCache (int maxItems = 8, size_t maxBytes = 256u * 1024u * 1024u);

    void setLimits (int maxItems, size_t maxBytes);

    /** 命中则返回图像并把它标记为最近使用；未命中返回空 Image。 */
    juce::Image get (int page);
    void put (int page, juce::Image image);
    bool contains (int page) const;
    void remove (int page);
    void clear();

    int getNumCached() const;
    size_t getBytesUsed() const;

private:
    struct Entry
    {
        juce::Image image;
        std::list<int>::iterator orderIt;
    };

    static size_t bytesOf (const juce::Image& image);
    void evictToFit();

    mutable juce::CriticalSection lock_;
    std::list<int> order_;                            // front = 最近使用
    std::unordered_map<int, Entry> entries_;
    size_t bytesUsed_ = 0;
    int maxItems_;
    size_t maxBytes_;

    JUCE_DECLARE_NON_COPYABLE (PageCache)
};

} // namespace fus::reader
