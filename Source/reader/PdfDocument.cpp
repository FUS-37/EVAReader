#include "PdfDocument.h"

#if JUCE_MAC
 #include <CoreGraphics/CoreGraphics.h>
 #include <CoreFoundation/CoreFoundation.h>
#elif JUCE_WINDOWS
 #include <mupdf/fitz.h>
#endif

#include <cmath>

namespace fus::reader
{

#if JUCE_MAC
//==============================================================================
struct PdfDocument::Impl
{
    CGPDFDocumentRef doc = nullptr;
    float renderScale = 2.0f;
    int numPages = 0;
    bool valid = false;
};
#elif JUCE_WINDOWS
//==============================================================================
struct PdfDocument::Impl
{
    fz_context*  ctx = nullptr;
    fz_document* doc = nullptr;
    float renderScale = 2.0f;
    int numPages = 0;
    bool valid = false;
};
#else
struct PdfDocument::Impl
{
    float renderScale = 1.0f;
    int numPages = 0;
    bool valid = false;
};
#endif

//==============================================================================
bool PdfDocument::isPdfExtension (const juce::String& ext)
{
    return ext.toLowerCase().trimCharactersAtStart (".") == "pdf";
}

PdfDocument::PdfDocument (const juce::File& file)
    : impl_ (std::make_unique<Impl>()), file_ (file)
{
#if JUCE_MAC
    if (! file_.existsAsFile())
    {
        lastError_ = juce::String::fromUTF8 ("PDF 文件不存在");
        return;
    }

    CFStringRef path = file_.getFullPathName().toCFString();
    CFURLRef url = CFURLCreateWithFileSystemPath (kCFAllocatorDefault, path, kCFURLPOSIXPathStyle, false);
    if (path != nullptr) CFRelease (path);

    impl_->doc = (url != nullptr) ? CGPDFDocumentCreateWithURL (url) : nullptr;
    if (url != nullptr) CFRelease (url);

    if (impl_->doc == nullptr)
    {
        lastError_ = juce::String::fromUTF8 ("无法解析 PDF");
        return;
    }

    impl_->numPages = (int) CGPDFDocumentGetNumberOfPages (impl_->doc);
    if (impl_->numPages <= 0)
    {
        lastError_ = juce::String::fromUTF8 ("PDF 无有效页面");
        CGPDFDocumentRelease (impl_->doc);
        impl_->doc = nullptr;
        return;
    }

    impl_->valid = true;
#elif JUCE_WINDOWS
    if (! file_.existsAsFile())
    {
        lastError_ = juce::String::fromUTF8 ("PDF 文件不存在");
        return;
    }

    // MuPDF 的 fz_context 不是线程安全的；decodePage() 内部已用 renderLock_ 串行化，
    // 故此处使用无锁上下文（多线程访问时仍需由调用方保证互斥）。
    impl_->ctx = fz_new_context (nullptr, nullptr, FZ_STORE_DEFAULT);
    if (impl_->ctx == nullptr)
    {
        lastError_ = juce::String::fromUTF8 ("无法创建 MuPDF 上下文");
        return;
    }

    const juce::String fullPath = file_.getFullPathName();
    const char* path = fullPath.toRawUTF8();

    fz_document* doc = nullptr;
    int numPages = 0;
    fz_var (doc);

    fz_try (impl_->ctx)
    {
        fz_register_document_handlers (impl_->ctx);
        doc = fz_open_document (impl_->ctx, path);
        numPages = fz_count_pages (impl_->ctx, doc);
    }
    fz_catch (impl_->ctx)
    {
        // 失败时保持 doc 的状态以便下方清理。
    }

    impl_->doc = doc;
    impl_->numPages = numPages;

    if (impl_->doc == nullptr)
    {
        lastError_ = juce::String::fromUTF8 ("无法解析 PDF");
        return;
    }

    if (impl_->numPages <= 0)
    {
        lastError_ = juce::String::fromUTF8 ("PDF 无有效页面");
        fz_drop_document (impl_->ctx, impl_->doc);
        impl_->doc = nullptr;
        return;
    }

    impl_->valid = true;
#else
    lastError_ = juce::String::fromUTF8 ("当前平台未启用 PDF 渲染");
#endif
}

PdfDocument::~PdfDocument()
{
#if JUCE_MAC
    if (impl_ != nullptr && impl_->doc != nullptr)
    {
        CGPDFDocumentRelease (impl_->doc);
        impl_->doc = nullptr;
    }
#elif JUCE_WINDOWS
    if (impl_ != nullptr)
    {
        if (impl_->doc != nullptr)
        {
            fz_drop_document (impl_->ctx, impl_->doc);
            impl_->doc = nullptr;
        }
        if (impl_->ctx != nullptr)
        {
            fz_drop_context (impl_->ctx);
            impl_->ctx = nullptr;
        }
    }
#endif
}

bool PdfDocument::isValid() const noexcept
{
    return impl_ != nullptr && impl_->valid;
}

juce::String PdfDocument::getLastError() const
{
    return lastError_;
}

void PdfDocument::setRenderScale (float scale)
{
    impl_->renderScale = juce::jlimit (1.0f, 6.0f, scale);
}

float PdfDocument::getRenderScale() const noexcept
{
    return impl_->renderScale;
}

juce::String PdfDocument::getTitle() const
{
    return file_.getFileNameWithoutExtension();
}

int PdfDocument::getNumPages() const
{
    return impl_->numPages;
}

juce::String PdfDocument::getPageDescription (int pageIndex) const
{
    return juce::String::fromUTF8 ("第 ") + juce::String (pageIndex + 1) + juce::String::fromUTF8 (" 页");
}

//==============================================================================
juce::Image PdfDocument::decodePage (int pageIndex)
{
#if JUCE_MAC
    if (impl_->doc == nullptr || pageIndex < 0 || pageIndex >= impl_->numPages)
        return {};

    const juce::ScopedLock sl (renderLock_);

    CGPDFPageRef page = CGPDFDocumentGetPage (impl_->doc, (size_t) pageIndex + 1);
    if (page == nullptr)
        return {};

    // PDF 页面坐标（点）。/Rotate 可能为 90/180/270，需要交换显示宽高。
    const CGRect box = CGPDFPageGetBoxRect (page, kCGPDFCropBox);
    const double bw = (double) box.size.width;
    const double bh = (double) box.size.height;
    if (bw <= 0.0 || bh <= 0.0)
        return {};

    const int rotation = (((int) CGPDFPageGetRotationAngle (page) % 360) + 360) % 360;
    const bool swap = (rotation == 90 || rotation == 270);
    const double dispW = swap ? bh : bw;
    const double dispH = swap ? bw : bh;

    // 限制最长边，避免超大位图触发内存爆炸。
    const double maxDimension = 6000.0;
    double s = (double) impl_->renderScale;
    if (dispW * s > maxDimension) s = maxDimension / dispW;
    if (dispH * s > maxDimension) s = maxDimension / dispH;
    if (s <= 0.0)
        return {};

    const int w = (int) std::lround (dispW * s);
    const int h = (int) std::lround (dispH * s);
    if (w <= 0 || h <= 0)
        return {};

    juce::Image image (juce::Image::ARGB, w, h, true);
    {
        juce::Image::BitmapData bits (image, juce::Image::BitmapData::writeOnly);

        CGColorSpaceRef colourSpace = CGColorSpaceCreateDeviceRGB();
        CGContextRef ctx = CGBitmapContextCreate (bits.data,
                                                  (size_t) w, (size_t) h,
                                                  8, (size_t) bits.lineStride,
                                                  colourSpace,
                                                  kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
        CGColorSpaceRelease (colourSpace);

        if (ctx == nullptr)
            return {};

        // 先铺白底（未变换的像素空间），保证透明区域不透黑。
        CGContextSetRGBFillColor (ctx, 1.0, 1.0, 1.0, 1.0);
        CGContextFillRect (ctx, CGRectMake (0.0, 0.0, (CGFloat) w, (CGFloat) h));
        CGContextSetInterpolationQuality (ctx, kCGInterpolationHigh);

        // 依据 /Rotate 构造 用户空间 -> 图像空间 的仿射变换。
        // 注意：CGBitmapContext 的坐标原点在左下、y 轴向上（与 PDF 用户空间一致），
        // 因此这里不能对 y 取负（否则整页会上下镜像）。
        const CGFloat k = (CGFloat) s;
        const CGFloat ox = (CGFloat) box.origin.x;
        const CGFloat oy = (CGFloat) box.origin.y;
        CGAffineTransform t;

        switch (rotation)
        {
            case 90:  t = CGAffineTransformMake (0.0f, -k,  k, 0.0f, -k * oy,         k * (ox + (CGFloat) bw)); break;
            case 180: t = CGAffineTransformMake (-k,    0.0f, 0.0f, -k, k * (ox + (CGFloat) bw), k * (oy + (CGFloat) bh)); break;
            case 270: t = CGAffineTransformMake (0.0f,  k, -k, 0.0f,  k * (oy + (CGFloat) bh), -k * ox); break;
            default:  t = CGAffineTransformMake (k,     0.0f, 0.0f,  k, -k * ox,        -k * oy); break;
        }

        CGContextConcatCTM (ctx, t);
        CGContextDrawPDFPage (ctx, page);
        CGContextRelease (ctx);
    }

    return image;
#elif JUCE_WINDOWS
    if (impl_->ctx == nullptr || impl_->doc == nullptr
         || pageIndex < 0 || pageIndex >= impl_->numPages)
        return {};

    const juce::ScopedLock sl (renderLock_);

    fz_context* ctx = impl_->ctx;
    juce::Image image;

    fz_page*    page = nullptr;
    fz_pixmap*  pix  = nullptr;
    fz_var (page);
    fz_var (pix);

    fz_try (ctx)
    {
        page = fz_load_page (ctx, impl_->doc, pageIndex);

        // fz_bound_page 已包含页面 /Rotate，返回的是最终显示尺寸。
        const fz_rect bounds = fz_bound_page (ctx, page);
        const double bw = (double) (bounds.x1 - bounds.x0);
        const double bh = (double) (bounds.y1 - bounds.y0);

        if (bw <= 0.0 || bh <= 0.0)
            fz_throw (ctx, FZ_ERROR_GENERIC, "pdf page has no area");

        // 限制最长边，避免超大位图触发内存爆炸。
        const double maxDimension = 6000.0;
        double s = (double) impl_->renderScale;
        if (bw * s > maxDimension) s = maxDimension / bw;
        if (bh * s > maxDimension) s = maxDimension / bh;

        // fz_new_pixmap_from_page 在 alpha=0 时自动铺白底并返回 RGB 位图。
        const fz_matrix ctm = fz_scale ((float) s, (float) s);
        pix = fz_new_pixmap_from_page (ctx, page, ctm, fz_device_rgb (ctx), 0);

        const int pw = pix->w;
        const int ph = pix->h;
        const int n  = (int) pix->n;
        const size_t stride = (size_t) pix->stride;
        const unsigned char* samples = pix->samples;

        image = juce::Image (juce::Image::ARGB, pw, ph, true);
        {
            juce::Image::BitmapData dest (image, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < ph; ++y)
            {
                const unsigned char* src = samples + (size_t) y * stride;
                for (int x = 0; x < pw; ++x)
                {
                    dest.setPixelColour (x, y, juce::Colour (src[0], src[1], src[2]));
                    src += n;
                }
            }
        }
    }
    fz_always (ctx)
    {
        fz_drop_pixmap (ctx, pix);   // 均为 NULL 安全
        fz_drop_page (ctx, page);
    }
    fz_catch (ctx)
    {
        image = {};
    }

    return image;
#else
    juce::ignoreUnused (pageIndex);
    return {};
#endif
}

} // namespace fus::reader
