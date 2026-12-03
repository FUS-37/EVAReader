cmake_minimum_required(VERSION 3.22)

project(EVAREADER VERSION 1.0.0)

set(JUCE_DIR "/Users/Admin/work/JUCE")
add_subdirectory(${JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

juce_add_plugin(EVAREADER
    PRODUCT_NAME                 "EVA Reader"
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
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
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
    # 需在仓库内放置预编译产物，目录约定如下（以 x64 为例）：
    #   third_party/mupdf/include/mupdf/fitz.h     头文件
    #   third_party/mupdf/lib/win-x64/mupdf.lib    导入库（配 DLL）或静态库
    #   third_party/mupdf/bin/win-x64/mupdf.dll    动态库运行时（用静态库时无需）
    # 也可用 -DMUPDF_INCLUDE_DIR=... -DMUPDF_LIBRARY=... 覆盖。
    # 注意：静态链接时 MuPDF 可能还需附加系统库，建议优先使用 DLL + 导入库。
    set(MUPDF_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/third_party/mupdf"
        CACHE PATH "MuPDF 预编译库根目录")

    find_path(MUPDF_INCLUDE_DIR mupdf/fitz.h
        HINTS "${MUPDF_ROOT}/include" NO_DEFAULT_PATH)
    find_library(MUPDF_LIBRARY NAMES mupdf libmupdf
        HINTS "${MUPDF_ROOT}/lib/win-x64" "${MUPDF_ROOT}/lib" NO_DEFAULT_PATH)

    if(NOT MUPDF_INCLUDE_DIR OR NOT MUPDF_LIBRARY)
        message(FATAL_ERROR
            "未找到 MuPDF。请把预编译头文件/库放到 ${MUPDF_ROOT}（布局见 CMakeLists.txt 注释），"
            "或通过 -DMUPDF_INCLUDE_DIR=... -DMUPDF_LIBRARY=... 指定。")
    endif()

    target_include_directories(EVAREADER PRIVATE "${MUPDF_INCLUDE_DIR}")
    target_link_libraries(EVAREADER PRIVATE "${MUPDF_LIBRARY}")

    # 动态库时把 DLL 复制到 VST3 产物目录，保证运行时能加载。
    find_file(MUPDF_DLL NAMES mupdf.dll
        HINTS "${MUPDF_ROOT}/bin/win-x64" "${MUPDF_ROOT}/bin" "${MUPDF_ROOT}/lib/win-x64" NO_DEFAULT_PATH)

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
