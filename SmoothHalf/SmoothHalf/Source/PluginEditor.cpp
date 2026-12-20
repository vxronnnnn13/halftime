#include "PluginEditor.h"

SmoothHalfAudioProcessorEditor::SmoothHalfAudioProcessorEditor (SmoothHalfAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setSize (600, 320);

    engageButton.setClickingTogglesState (true);
    engageButton.setColour (juce::TextButton::buttonColourId,   juce::Colour (0xff2a2d36));
    engageButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffff7a1a));
    engageButton.setColour (juce::TextButton::textColourOffId,  juce::Colours::lightgrey);
    engageButton.setColour (juce::TextButton::textColourOnId,   juce::Colours::black);
    addAndMakeVisible (engageButton);
    engageAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "engage", engageButton);

    windowBox.addItemList ({ "Free", "1/16", "1/8", "1/4", "1/2", "1 Bar", "2 Bars" }, 1);
    addAndMakeVisible (windowBox);
    windowAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "window", windowBox);
    windowLabel.setText ("Window (sync)", juce::dontSendNotification);
    windowLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (windowLabel);

    addKnob (speed,  "speed",  "Speed",     "x");
    addKnob (glide,  "glide",  "Glide",     " ms");
    addKnob (xfade,  "xfade",  "Crossfade", " ms");
    addKnob (freeMs, "freems", "Free ms",   " ms");
    addKnob (mix,    "mix",    "Mix",       "");
    addKnob (output, "output", "Output",    " dB");
}

void SmoothHalfAudioProcessorEditor::addKnob (Knob& k, const juce::String& id, const juce::String& name, const juce::String& suffix)
{
    k.slider.setTextValueSuffix (suffix);
    k.slider.setColour (juce::Slider::rotarySliderFillColourId, juce::Colour (0xffff7a1a));
    addAndMakeVisible (k.slider);
    k.label.setText (name, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (k.label);
    k.attach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.apvts, id, k.slider);
}

void SmoothHalfAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff15171c));
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (22.f, juce::Font::bold));
    g.drawText ("SmoothHalf", 20, 10, 300, 30, juce::Justification::centredLeft);
    g.setColour (juce::Colours::grey);
    g.setFont (juce::FontOptions (12.f));
    g.drawText ("smooth half-time / tape slow", 20, 36, 300, 18, juce::Justification::centredLeft);
}

void SmoothHalfAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (20);
    area.removeFromTop (50);

    auto top = area.removeFromTop (60);
    engageButton.setBounds (top.removeFromLeft (200));
    top.removeFromLeft (30);
    windowLabel.setBounds (top.removeFromLeft (110).withTrimmedTop (18).withHeight (24));
    windowBox.setBounds (top.removeFromLeft (110).withTrimmedTop (18).withHeight (24));

    area.removeFromTop (15);
    const int w = area.getWidth() / 6;
    for (auto* k : { &speed, &glide, &xfade, &freeMs, &mix, &output })
    {
        auto col = area.removeFromLeft (w);
        k->label.setBounds (col.removeFromTop (20));
        k->slider.setBounds (col);
        k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, w - 10, 20);
    }
}
