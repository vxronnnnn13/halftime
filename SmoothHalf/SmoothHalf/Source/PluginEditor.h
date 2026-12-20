#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

class SmoothHalfAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit SmoothHalfAudioProcessorEditor (SmoothHalfAudioProcessor&);
    ~SmoothHalfAudioProcessorEditor() override = default;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
    };

    void addKnob (Knob&, const juce::String& id, const juce::String& name, const juce::String& suffix);

    SmoothHalfAudioProcessor& processor;
    juce::TextButton engageButton { "HALF TIME" };
    juce::ComboBox windowBox;
    juce::Label windowLabel;
    Knob speed, glide, freeMs, xfade, mix, output;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> engageAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> windowAttach;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SmoothHalfAudioProcessorEditor)
};
