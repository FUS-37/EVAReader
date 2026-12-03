#pragma once

#include "PluginProcessor.h"

#include "ui/EvaLookAndFeel.h"
#include "ui/ReaderCanvas.h"
#include "ui/ReaderToolbar.h"

#include <memory>

namespace fus::reader { class FullscreenWindow; }

//==============================================================================
/** 插件编辑器：工具条 + 画布的容器，并负责窗口级副作用（文件对话框 / 全屏 / 主题）。 */
class EvaReaderAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                            private juce::ChangeListener
{
public:
    explicit EvaReaderAudioProcessorEditor (EvaReaderAudioProcessor&);
    ~EvaReaderAudioProcessorEditor() override;

    //==============================================================================
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void openFile();
    void toggleFullscreen();
    void closeFullscreen();

    EvaReaderAudioProcessor& processorRef;
    fus::reader::ColourTheme  lastTheme_ = fus::reader::ColourTheme::unitOne;

    fus::reader::EvaLookAndFeel lookAndFeel_;
    fus::reader::ReaderToolbar   toolbar_;
    fus::reader::ReaderCanvas    canvas_;

    std::unique_ptr<juce::FileChooser>               fileChooser_;
    std::unique_ptr<fus::reader::FullscreenWindow>   fullscreenWindow_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EvaReaderAudioProcessorEditor)
};
