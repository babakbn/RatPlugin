#include "PluginProcessor.h"
#include "PluginEditor.h"

RatAudioProcessor::RatAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout
RatAudioProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    auto range = juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f);

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "distortion", 1 }, "Distortion", range, 0.5f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "filter", 1 }, "Filter", range, 0.3f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "volume", 1 }, "Volume", range, 0.7f));

    return { params.begin(), params.end() };
}

void RatAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    rat.prepare (sampleRate, samplesPerBlock, getTotalNumInputChannels());
    setLatencySamples (rat.getLatencySamples());
}

bool RatAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
        && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
    return true;
}

void RatAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const float dist = apvts.getRawParameterValue ("distortion")->load();
    const float filt = apvts.getRawParameterValue ("filter")->load();
    const float vol  = apvts.getRawParameterValue ("volume")->load();

    rat.processBlock (buffer, dist, filt, vol);
}

juce::AudioProcessorEditor* RatAudioProcessor::createEditor()
{
    return new RatAudioProcessorEditor (*this);
}

void RatAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void RatAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}
