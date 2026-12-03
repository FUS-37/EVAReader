#pragma once

#include "ComicDocument.h"

namespace fus::reader
{

/** 以 PDF 为数据源的文档（macOS 用 CoreGraphics，Windows 用 MuPDF 渲染）。

    底层渲染库的并发访问均不可靠，decodePage() 内部用 renderLock_ 串行化。
*/
class PdfDocument final : public ComicDocument
{
public:
    explicit PdfDocument (const juce::File& file);
    ~PdfDocument() override;

    bool isValid() const noexcept;
    juce::String getLastError() const;

    juce::String getTitle() const override;
    int getNumPages() const override;
    juce::Image decodePage (int pageIndex) override;
    juce::String getPageDescription (int pageIndex) const override;

    /** 渲染倍率：1.0 对应 72dpi；默认 2.0 提升清晰度。 */
    void setRenderScale (float scale);
    float getRenderScale() const noexcept;

    static bool isPdfExtension (const juce::String& ext);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    juce::File file_;
    juce::String lastError_;
    juce::CriticalSection renderLock_;

    JUCE_DECLARE_NON_COPYABLE (PdfDocument)
};

} // namespace fus::reader
