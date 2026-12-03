cmake_minimum_required(VERSION 3.22)

project(EVAREADER VERSION 1.0.0)

if(MSVC)
    add_compile_options(/utf-8)
endif()

if(APPLE)
    set(JUCE_DIR "/Users/Admin/work/JUCE")
elseif(WIN32)
    set(JUCE_DIR "E:/2work/JUCE")
endif()
add_subdirectory(${JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

juce_add_plugin(EVAREADER
    PRODUCT_NAME                "EVA Reader"
    COMPANY_NAME                "FUS"
    COMPANY_COPYRIGHT           "Copyright 2026 FUS"
    COMPANY_WEBSITE             "https://github.com/FUS-37"
    VERSION                     "1.0.0"
    PRODUCT_VERSION_CODE        0x00010000
    FORMATS                     VST3
    BUNDLE_ID                   "com.fus.evareader"
    PLUGIN_MANUFACTURER_CODE    Fusa
    PLUGIN_CODE                 Evrd
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     TRUE
    NEEDS_WEB_BROWSER           FALSE
    NEEDS_CURL                  FALSE
)

target_sources(EVAREADER PRIVATE
    Source/PluginProcessor.h
    Source/PluginProcessor.cpp
    Source/PluginEditor.h
    Source/PluginEditor.cpp

    Source/reader/ComicDocument.h
    Source/reader/DocumentLoader.h
    Source/reader/DocumentLoader.cpp
    Source/reader/EpubDocument.h
    Source/reader/EpubDocument.cpp
    Source/reader/EvaColours.h
    Source/reader/PageCache.h
    Source/reader/PageCache.cpp
    Source/reader/PdfDocument.h
    Source/reader/PdfDocument.cpp
    Source/reader/ReaderController.h
    Source/reader/ReaderController.cpp
    Source/reader/ReaderTypes.h
    Source/reader/ZipDocument.h
    Source/reader/ZipDocument.cpp

    Source/ui/EvaLookAndFeel.h
    Source/ui/EvaLookAndFeel.cpp
    Source/ui/FullscreenWindow.h
    Source/ui/FullscreenWindow.cpp
    Source/ui/ReaderCanvas.h
    Source/ui/ReaderCanvas.cpp
    Source/ui/ReaderToolbar.h
    Source/ui/ReaderToolbar.cpp
    Source/ui/SettingsPanel.h
    Source/ui/SettingsPanel.cpp
)

# 让 "reader/..."、"ui/..." 形式的包含路径成立。
target_include_directories(EVAREADER PRIVATE Source)

target_compile_definitions(EVAREADER PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(EVAREADER PRIVATE
    juce::juce_audio_utils
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)

if(APPLE)
    # PDF 渲染使用 CoreGraphics / CoreFoundation（见 PdfDocument.cpp）。
    target_link_libraries(EVAREADER PRIVATE
        "-framework CoreGraphics"
        "-framework CoreFoundation"
        "-framework CoreText"
    )

    set_target_properties(EVAREADER_VST3 PROPERTIES
        XCODE_ATTRIBUTE_CODE_SIGN_IDENTITY "-"
        XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "com.fus.evareader")
endif()

if(WIN32)
    # Windows 端 PDF 渲染使用 MuPDF（AGPL-3.0，见 PdfDocument.cpp）。
    # MuPDF 以 DLL 形式提供（mupdfcpp64.dll），并延迟加载（/DELAYLOAD），
    # 运行时由 Source/MuPdfDllLoad.cpp 从插件自身目录解析，以规避 VST3 宿主
    # 用普通 LoadLibrary 加载插件时不会搜索插件目录解析依赖 DLL 的问题。
    # 预编译产物目录约定：
    #   third_party/mupdf/include/mupdf/fitz.h                     头文件
    #   third_party/mupdf/wheel-extracted/pymupdf/mupdf-devel/lib/mupdfcpp64.lib  导入库
    #   third_party/mupdf/wheel-extracted/pymupdf/mupdfcpp64.dll   运行时 DLL
    set(MUPDF_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/third_party/mupdf"
        CACHE PATH "MuPDF 预编译库根目录")

    # 清掉旧缓存（历史配置里残留了静态库/旧路径），强制重新查找。
    unset(MUPDF_INCLUDE_DIR CACHE)
    unset(MUPDF_LIBRARY CACHE)
    unset(MUPDF_DLL CACHE)

    # 优先用 wheel 里与 DLL 配套的干净头文件（third_party/mupdf/include 下
    # 残留了一套旧的嵌套 mupdf/mupdf 头，会导致版本不匹配）。
    find_path(MUPDF_INCLUDE_DIR mupdf/fitz.h
        HINTS "${MUPDF_ROOT}/wheel-extracted/pymupdf/mupdf-devel/include"
              "${MUPDF_ROOT}/include"
        NO_DEFAULT_PATH)
    find_library(MUPDF_LIBRARY NAMES mupdfcpp64
        HINTS "${MUPDF_ROOT}/wheel-extracted/pymupdf/mupdf-devel/lib"
              "${MUPDF_ROOT}/lib/win-x64" "${MUPDF_ROOT}/lib"
        NO_DEFAULT_PATH)

    if(NOT MUPDF_INCLUDE_DIR OR NOT MUPDF_LIBRARY)
        message(FATAL_ERROR
            "未找到 MuPDF。请把头文件/导入库放到 ${MUPDF_ROOT}（布局见 CMakeLists.txt 注释）。")
    endif()

    target_include_directories(EVAREADER PRIVATE "${MUPDF_INCLUDE_DIR}")
    target_link_libraries(EVAREADER PRIVATE "${MUPDF_LIBRARY}")

    # MuPDF 运行所需的 Windows 系统库。
    target_link_libraries(EVAREADER PRIVATE
        user32 gdi32 advapi32 shell32 ole32 oleaut32 uuid)

    # 延迟加载 mupdfcpp64.dll，加载失败时由 Source/MuPdfDllLoad.cpp 的钩子
    # 从插件自身目录加载，从而不依赖宿主的 DLL 搜索路径。
    target_sources(EVAREADER PRIVATE Source/MuPdfDllLoad.cpp)
    target_link_libraries(EVAREADER_VST3 PRIVATE delayimp)
    target_link_options(EVAREADER_VST3 PRIVATE "/DELAYLOAD:mupdfcpp64.dll")

    # 把 DLL 复制到 VST3 产物目录，供运行时加载。
    find_file(MUPDF_DLL NAMES mupdfcpp64.dll
        HINTS "${MUPDF_ROOT}/wheel-extracted/pymupdf"
              "${MUPDF_ROOT}/bin/win-x64" "${MUPDF_ROOT}/lib/win-x64"
        NO_DEFAULT_PATH)
    if(MUPDF_DLL)
        add_custom_command(TARGET EVAREADER_VST3 POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${MUPDF_DLL}" "$<TARGET_FILE_DIR:EVAREADER_VST3>")
    endif()
endif()

#===============================================================================
# WebP 解码（libwebp，BSD-3-Clause）
# ZIP/CBZ/EPUB 内的 .webp 页面由 libwebp 解码（JUCE 自带解码器不含 WebP）。
# 查找顺序：仓库内 third_party/libwebp -> Homebrew / 系统路径 -> CMAKE_PREFIX_PATH
# （vcpkg 用户用 toolchain 文件即可）。
# 仓库内预编译库目录约定（可选）：
#   third_party/libwebp/include/webp/decode.h
#   third_party/libwebp/lib/win-x64/webp.lib        Windows 导入库
#   third_party/libwebp/bin/win-x64/webp.dll        Windows 运行时（静态库时无需）
#   third_party/libwebp/lib/mac-universal/libwebp.a macOS 静态库
# 也可用 -DWEBP_ROOT=... 或 -DWEBP_INCLUDE_DIR=... -DWEBP_LIBRARY=... 覆盖。
set(WEBP_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/third_party/libwebp"
    CACHE PATH "libwebp 预编译库根目录")

set(_webp_search_dirs
    "${WEBP_ROOT}/include" "${WEBP_ROOT}/lib/win-x64" "${WEBP_ROOT}/lib")
if(DEFINED ENV{HOMEBREW_PREFIX})
    list(APPEND _webp_search_dirs
        "$ENV{HOMEBREW_PREFIX}/include" "$ENV{HOMEBREW_PREFIX}/lib")
endif()
list(APPEND _webp_search_dirs
    /opt/homebrew/include /opt/homebrew/lib /usr/local/include /usr/local/lib)

find_path(WEBP_INCLUDE_DIR webp/decode.h HINTS ${_webp_search_dirs})
find_library(WEBP_LIBRARY NAMES webp libwebp HINTS ${_webp_search_dirs})

if(NOT WEBP_INCLUDE_DIR OR NOT WEBP_LIBRARY)
    message(FATAL_ERROR
        "未找到 libwebp。请先安装（macOS: brew install webp；"
        "Windows: vcpkg install libwebp），或把预编译产物放到 ${WEBP_ROOT}"
        "（布局见 CMakeLists.txt 注释），"
        "或用 -DWEBP_INCLUDE_DIR=... -DWEBP_LIBRARY=... 指定。")
endif()

target_include_directories(EVAREADER PRIVATE "${WEBP_INCLUDE_DIR}")
target_link_libraries(EVAREADER PRIVATE "${WEBP_LIBRARY}")

# Windows 动态库时把 DLL 复制到 VST3 产物目录，保证运行时能加载。
if(WIN32)
    find_file(WEBP_DLL NAMES webp.dll libwebp.dll
        HINTS "${WEBP_ROOT}/bin/win-x64" "${WEBP_ROOT}/bin" "${WEBP_ROOT}/lib/win-x64")

    if(WEBP_DLL)
        add_custom_command(TARGET EVAREADER_VST3 POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${WEBP_DLL}" "$<TARGET_FILE_DIR:EVAREADER_VST3>")
    endif()
endif()
