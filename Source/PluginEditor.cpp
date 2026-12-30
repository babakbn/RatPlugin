#include "PluginEditor.h"

RatAudioProcessorEditor::RatAudioProcessorEditor (RatAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p),
      distAtt (p.apvts, "distortion", distSlider),
      filtAtt (p.apvts, "filter",     filtSlider),
      volAtt  (p.apvts, "volume",     volSlider)
{
    auto setup = [this] (juce::Slider& s, juce::Label& l, const juce::String& name)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 20);
        s.setRange (0.0, 1.0, 0.001);
        addAndMakeVisible (s);
        l.setText (name, juce::dontSendNotification);
        l.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (l);
    };

    setup (distSlider, distLabel, "Distortion");
    setup (filtSlider, filtLabel, "Filter");
    setup (volSlider,  volLabel,  "Volume");

    setSize (420, 220);
    setResizable (false, false);
}

void RatAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff2b2b2b));
    g.setColour (juce::Colours::white);
    g.setFont (18.0f);
    g.drawFittedText ("ProCo RAT Model",
                      getLocalBounds().removeFromTop (30),
                      juce::Justification::centred, 1);
}

void RatAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (20);
    area.removeFromTop (30);
    const int w = area.getWidth() / 3;

    auto col1 = area.removeFromLeft (w);
    auto col2 = area.removeFromLeft (w);
    auto col3 = area;

    auto layout = [] (juce::Rectangle<int> r, juce::Slider& s, juce::Label& l)
    {
        l.setBounds (r.removeFromTop (20));
        s.setBounds (r);
    };

    layout (col1, distSlider, distLabel);
    layout (col2, filtSlider, filtLabel);
    layout (col3, volSlider,  volLabel);
}
