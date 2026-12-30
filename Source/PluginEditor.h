#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class RatAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit RatAudioProcessorEditor (RatAudioProcessor&);
    ~RatAudioProcessorEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    RatAudioProcessor& processor;

    juce::Slider distSlider, filtSlider, volSlider;
    juce::Label  distLabel,  filtLabel,  volLabel;

    using Attachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    Attachment distAtt, filtAtt, volAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RatAudioProcessorEditor)
};
