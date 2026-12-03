#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "reader/ReaderController.h"

//==============================================================================
/** EVAREADER 的 AudioProcessor。

    本插件无音频处理逻辑，processor 主要承担两件事：
      1. 作为 ReaderController 的宿主，使其生命周期跨越编辑器的打开/关闭；
      2. 通过 getStateInformation / setStateInformation 持久化阅读状态
         （当前文件、页码与全部视图设置）。
*/
class EvaReaderAudioProcessor final : public juce::AudioProcessor
{
public:
    //==============================================================================
    EvaReaderAudioProcessor();
    ~EvaReaderAudioProcessor() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    //==============================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    //==============================================================================
    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    //==============================================================================
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    //==============================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    fus::reader::ReaderController& getReaderController() noexcept { return controller_; }

private:
    fus::reader::ReaderController controller_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EvaReaderAudioProcessor)
};
