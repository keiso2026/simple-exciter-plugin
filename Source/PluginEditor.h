#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

//==============================================================================
/** Simple editor: 4 rotary sliders (Drive / Freq / Mix / Output),
    a Mode combo box (Vocal / Guitar / Master) and an ON/OFF toggle.

    The ON/OFF toggle is the inverse of the "bypass" parameter
    (toggle ON = effect active = bypass false). It is not attached
    directly, because a ButtonAttachment would show the bypass value
    itself; instead the toggle sets the parameter on click and a timer
    keeps the toggle in sync with the parameter (e.g. host automation).
*/
class SimpleExciterAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                                private juce::Timer
{
public:
    explicit SimpleExciterAudioProcessorEditor (SimpleExciterAudioProcessor& processor);
    ~SimpleExciterAudioProcessorEditor() override;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;
    void setupRotarySlider (juce::Slider& slider, juce::Label& label, const juce::String& name);

    SimpleExciterAudioProcessor& audioProcessor;

    juce::Label titleLabel;

    juce::Label modeLabel;
    juce::ComboBox modeBox;

    juce::ToggleButton powerToggle { "ON" };

    struct SliderWithLabel
    {
        juce::Slider slider;
        juce::Label label;
    };

    SliderWithLabel driveSlider, freqSlider, mixSlider, outputSlider;

    using SliderAttachment  = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboBoxAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    std::unique_ptr<SliderAttachment> driveAttachment, freqAttachment,
                                      mixAttachment, outputAttachment;
    std::unique_ptr<ComboBoxAttachment> modeAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SimpleExciterAudioProcessorEditor)
};
