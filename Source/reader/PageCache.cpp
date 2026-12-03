#include "PageCache.h"

namespace fus::reader
{

size_t PageCache::bytesOf (const juce::Image& image)
{
    if (! image.isValid())
        return 0;
    return (size_t) image.getWidth() * (size_t) image.getHeight() * 4u;
}

PageCache::PageCache (int maxItems, size_t maxBytes)
    : maxItems_ (juce::jmax (1, maxItems)), maxBytes_ (maxBytes)
{
}

void PageCache::setLimits (int maxItems, size_t maxBytes)
{
    const juce::ScopedLock sl (lock_);
    maxItems_ = juce::jmax (1, maxItems);
    maxBytes_ = maxBytes;
    evictToFit();
}

juce::Image PageCache::get (int page)
{
    const juce::ScopedLock sl (lock_);

    const auto it = entries_.find (page);
    if (it == entries_.end())
        return {};

    // 移到表头（最近使用）
    order_.splice (order_.begin(), order_, it->second.orderIt);
    it->second.orderIt = order_.begin();
    return it->second.image;
}

void PageCache::put (int page, juce::Image image)
{
    const juce::ScopedLock sl (lock_);

    if (! image.isValid())
    {
        // 无效结果不入缓存，同时清掉旧值。
        const auto it = entries_.find (page);
        if (it != entries_.end())
        {
            bytesUsed_ -= bytesOf (it->second.image);
            order_.erase (it->second.orderIt);
            entries_.erase (it);
        }
        return;
    }

    if (const auto it = entries_.find (page); it != entries_.end())
    {
        bytesUsed_ -= bytesOf (it->second.image);
        order_.erase (it->second.orderIt);
        entries_.erase (it);
    }

    order_.push_front (page);
    bytesUsed_ += bytesOf (image);
    entries_[page] = Entry { std::move (image), order_.begin() };

    evictToFit();
}

bool PageCache::contains (int page) const
{
    const juce::ScopedLock sl (lock_);
    return entries_.find (page) != entries_.end();
}

void PageCache::remove (int page)
{
    const juce::ScopedLock sl (lock_);
    const auto it = entries_.find (page);
    if (it == entries_.end())
        return;

    bytesUsed_ -= bytesOf (it->second.image);
    order_.erase (it->second.orderIt);
    entries_.erase (it);
}

void PageCache::clear()
{
    const juce::ScopedLock sl (lock_);
    order_.clear();
    entries_.clear();
    bytesUsed_ = 0;
}

int PageCache::getNumCached() const
{
    const juce::ScopedLock sl (lock_);
    return (int) entries_.size();
}

size_t PageCache::getBytesUsed() const
{
    const juce::ScopedLock sl (lock_);
    return bytesUsed_;
}

void PageCache::evictToFit()
{
    while (! order_.empty() && ((int) entries_.size() > maxItems_ || bytesUsed_ > maxBytes_))
    {
        const int victim = order_.back();
        order_.pop_back();
        if (const auto it = entries_.find (victim); it != entries_.end())
        {
            bytesUsed_ -= bytesOf (it->second.image);
            entries_.erase (it);
        }
    }
}

} // namespace fus::reader
