#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
EvaReaderAudioProcessor::EvaReaderAudioProcessor()
    : AudioProcessor (BusesProperties()
                      #if ! JucePlugin_IsMidiEffect
                       #if ! JucePlugin_IsSynth
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                       #endif
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                      #endif
                        )
{
}

EvaReaderAudioProcessor::~EvaReaderAudioProcessor() = default;

//==============================================================================
const juce::String EvaReaderAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool EvaReaderAudioProcessor::acceptsMidi() const
{
   #if JucePlugin_WantsMidiInput
    return true;
   #else
    return false;
   #endif
}

bool EvaReaderAudioProcessor::producesMidi() const
{
   #if JucePlugin_ProducesMidiOutput
    return true;
   #else
    return false;
   #endif
}

bool EvaReaderAudioProcessor::isMidiEffect() const
{
   #if JucePlugin_IsMidiEffect
    return true;
   #else
    return false;
   #endif
}

double EvaReaderAudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int EvaReaderAudioProcessor::getNumPrograms()
{
    return 1;
}

int EvaReaderAudioProcessor::getCurrentProgram()
{
    return 0;
}

void EvaReaderAudioProcessor::setCurrentProgram (int index)
{
    juce::ignoreUnused (index);
}

const juce::String EvaReaderAudioProcessor::getProgramName (int index)
{
    juce::ignoreUnused (index);
    return {};
}

void EvaReaderAudioProcessor::changeProgramName (int index, const juce::String& newName)
{
    juce::ignoreUnused (index, newName);
}

//==============================================================================
void EvaReaderAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    juce::ignoreUnused (sampleRate, samplesPerBlock);
}

void EvaReaderAudioProcessor::releaseResources()
{
}

bool EvaReaderAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
  #if JucePlugin_IsMidiEffect
    juce::ignoreUnused (layouts);
    return true;
  #else
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

   #if ! JucePlugin_IsSynth
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
   #endif

    return true;
  #endif
}

void EvaReaderAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                            juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);

    // 纯直通：清空未连接的输出通道即可，不参与音频处理。
    juce::ScopedNoDenormals noDenormals;

    const auto totalNumInputChannels  = getTotalNumInputChannels();
    const auto totalNumOutputChannels = getTotalNumOutputChannels();

    for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear (i, 0, buffer.getNumSamples());
}

//==============================================================================
bool EvaReaderAudioProcessor::hasEditor() const
{
    return true;
}

juce::AudioProcessorEditor* EvaReaderAudioProcessor::createEditor()
{
    return new EvaReaderAudioProcessorEditor (*this);
}

//==============================================================================
void EvaReaderAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = controller_.toValueTree().createXml())
        copyXmlToBinary (*xml, destData);
}

void EvaReaderAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        const auto tree = juce::ValueTree::fromXml (*xml);
        if (tree.isValid())
            controller_.restoreFromValueTree (tree);
    }
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new EvaReaderAudioProcessor();
}
