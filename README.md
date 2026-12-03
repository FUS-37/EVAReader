# EVA Reader

基于 [JUCE 9](https://juce.com/) 的 VST3 阅读器插件，可在宿主（DAW）中阅读漫画与小说。

## 功能特性

- 支持格式：ZIP / CBZ（漫画）、PDF、EPUB（小说 / 纯文本）
- 翻页模式：单页、双页（对开）、连续滚动
- 阅读方向：左→右、右→左、上→下
- 适配方式：整页、适配宽度、适配高度、原始尺寸
- 亮度与缩放调节
- 三套 EVA 主题配色：零号机 / 初号机 / 二号机
- EPUB 文本实时矢量渲染（可调字号、行距）
- 滚动条（垂直 / 水平）与开关
- 独立全屏阅读窗口
- 双击页码直接输入跳转

## 构建

依赖：

- [JUCE 9](https://github.com/juce-framework/JUCE)
- [libwebp](https://chromium.googlesource.com/webm/libwebp)（ZIP/CBZ/EPUB 内的 `.webp` 页面解码）

macOS 示例：

```bash
brew install webp
cmake -S . -B build
cmake --build build --config Debug
```

构建产物会安装到 `~/Library/Audio/Plug-Ins/VST3/EVA Reader.vst3`。

> 注意：`CMakeLists.txt` 中的 `JUCE_DIR` 默认指向本地 JUCE 目录，构建前请按需修改。

PDF 渲染说明：

- macOS 使用系统 CoreGraphics / CoreText / CoreFoundation。
- Windows 使用 [MuPDF](https://mupdf.com/)（AGPL-3.0），需在 `third_party/mupdf` 放置预编译产物（目录约定见 `CMakeLists.txt` 注释）。

## 许可证

本项目以 [GNU Affero General Public License v3.0 (AGPL-3.0)](LICENSE) 发布。

- 本项目基于 JUCE 9，其开源授权要求以 AGPLv3 发布（或购买商业许可）。
- 第三方依赖：libwebp（BSD-3-Clause）、MuPDF（AGPL-3.0，仅 Windows PDF 渲染）。

## 版权

Copyright 2026 FUS
