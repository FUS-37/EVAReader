# EVA Reader

基于 [JUCE 9](https://juce.com/) 的 VST3 阅读器插件，可在宿主（DAW）中阅读漫画与小说。

## 功能特性

- 支持格式：ZIP / CBZ（漫画）、PDF、EPUB（漫画 / 小说）
- 翻页模式：单页、双页（对开）、连续滚动
- 阅读方向：左→右、右→左、上→下
- 适配方式：整页、适配宽度、适配高度、原始尺寸
- 亮度与缩放调节
- 三套 EVA 主题配色：零号机 / 初号机 / 二号机
- EPUB 文本矢量渲染（可调字号、行距）
- 滚动条（垂直 / 水平）与开关
- 独立全屏阅读窗口
- 双击页码直接输入跳转

## 构建

依赖：

- [JUCE 9](https://github.com/juce-framework/JUCE)
- [libwebp](https://chromium.googlesource.com/webm/libwebp)（ZIP/CBZ/EPUB 内的 `.webp` 页面解码）
- [MuPDF](https://mupdf.com/)（AGPL-3.0，**仅 Windows 的 PDF 渲染**）

> 注意：`CMakeLists.txt` 中的 `JUCE_DIR` 默认指向本地 JUCE 目录（macOS `/Users/Admin/work/JUCE`，Windows `E:/2work/JUCE`），构建前请按需修改。

### macOS

```bash
brew install webp
cmake -S . -B build
cmake --build build --config Debug
```

构建产物安装到 `~/Library/Audio/Plug-Ins/VST3/EVA Reader.vst3`。PDF 渲染使用系统 CoreGraphics / CoreText / CoreFoundation，无需 MuPDF。

### Windows

#### 前置条件

- Visual Studio 2026（安装「使用 C++ 的桌面开发」工作负载）
- [CMake](https://cmake.org/) ≥ 3.22
- [JUCE 9](https://github.com/juce-framework/JUCE) 源码

#### 准备第三方依赖

**libwebp（静态库）**

任选其一：

- vcpkg：`vcpkg install libwebp:x64-windows-static`；
- 或下载官方 Windows 预编译包，解压后按如下结构放置：

```
third_party/libwebp/
├─ include/webp/decode.h
└─ lib/win-x64/libwebp.lib
```

**MuPDF（仅 PDF 渲染）**

推荐从 PyMuPDF 的 Windows wheel 获取（自带与头文件配套的 `mupdfcpp64.dll` 与导入库）：

1. 下载 `pymupdf-*-win_amd64.whl`（`.whl` 本质是 zip）；
2. 解压后把其中的 `pymupdf/` 目录放到 `third_party/mupdf/wheel-extracted/` 下，最终结构：

```
third_party/mupdf/wheel-extracted/pymupdf/
├─ mupdfcpp64.dll                  # 运行时 DLL（延迟加载）
└─ mupdf-devel/
   ├─ include/mupdf/fitz.h         # 头文件
   └─ lib/mupdfcpp64.lib           # 导入库
```

> 也可手动整理为 `third_party/mupdf/{include, lib/win-x64, bin/win-x64}` 布局，
> 具体搜索路径见 `CMakeLists.txt` 中 `find_path` / `find_library` / `find_file` 的 HINTS。

#### 配置与构建

在项目根目录打开 PowerShell：

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release --target EVAREADER_VST3
```

#### 产物

- 生成目录：`build/EVAREADER_artefacts/Release/VST3/EVA Reader.vst3`
- 同时自动安装到 `C:\Program Files\Common Files\VST3\EVA Reader.vst3`，
  其 `Contents\x86_64-win\` 下包含 `EVA Reader.vst3` 与 `mupdfcpp64.dll`。

> 说明：
> - MuPDF 以「延迟加载」方式集成：插件被 DAW 加载时**不**要求 `mupdfcpp64.dll`
>   出现在宿主 DLL 搜索路径中，首次打开 PDF 时才从插件自身目录加载，因此 DAW
>   能正常识别并加载插件。
> - 插件与 `mupdfcpp64.dll` 依赖 MSVC 运行库（VC++ 2015-2022 可再发行组件），
>   目标机器一般已具备；缺失时安装 Microsoft Visual C++ Redistributable 即可。

## 许可证

本项目以 [GNU Affero General Public License v3.0 (AGPL-3.0)](LICENSE) 发布。

- 本项目基于 JUCE 9，其开源授权要求以 AGPLv3 发布（或购买商业许可）。
- 第三方依赖：libwebp（BSD-3-Clause）、MuPDF（AGPL-3.0，仅 Windows PDF 渲染）。

## 版权

Copyright 2026 FUS
