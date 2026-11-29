#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
SimpleExciterAudioProcessorEditor::SimpleExciterAudioProcessorEditor (SimpleExciterAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    auto& apvts = audioProcessor.getValueTreeState();

    titleLabel.setText ("Simple Exciter - keiso", juce::dontSendNotification);
    titleLabel.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    titleLabel.setColour (juce::Label::textColourId, juce::Colours::whitesmoke);
    titleLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (titleLabel);

    // Mode preset selector: Vocal / Guitar / Master
    modeLabel.setText ("Mode", juce::dontSendNotification);
    modeLabel.setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    modeLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (modeLabel);

    modeBox.addItem ("Vocal", 1);
    modeBox.addItem ("Guitar", 2);
    modeBox.addItem ("Master", 3);
    addAndMakeVisible (modeBox);
    modeAttachment = std::make_unique<ComboBoxAttachment> (
        apvts, SimpleExciterAudioProcessor::modeParameterID, modeBox);

    // ON/OFF toggle: ON means the effect is active (bypass = false).
    powerToggle.setColour (juce::ToggleButton::textColourId, juce::Colours::whitesmoke);
    powerToggle.setColour (juce::ToggleButton::tickColourId, juce::Colour (0xff4da3ff));
    const bool effectOn = apvts.getRawParameterValue (
        SimpleExciterAudioProcessor::bypassParameterID)->load() < 0.5f;
    powerToggle.setToggleState (effectOn, juce::dontSendNotification);
    powerToggle.onClick = [this]
    {
        const bool on = powerToggle.getToggleState();
        if (auto* param = audioProcessor.getValueTreeState().getParameter (
                SimpleExciterAudioProcessor::bypassParameterID))
        {
            // bypass is the inverse of ON.
            param->beginChangeGesture();
            param->setValueNotifyingHost (param->convertTo0to1 (on ? 0.0f : 1.0f));
            param->endChangeGesture();
        }
    };
    addAndMakeVisible (powerToggle);

    setupRotarySlider (driveSlider.slider,  driveSlider.label,  "Drive");
    setupRotarySlider (freqSlider.slider,   freqSlider.label,   "Freq");
    setupRotarySlider (mixSlider.slider,    mixSlider.label,    "Mix");
    setupRotarySlider (outputSlider.slider, outputSlider.label, "Output");

    driveAttachment = std::make_unique<SliderAttachment> (
        apvts, SimpleExciterAudioProcessor::driveParameterID, driveSlider.slider);
    freqAttachment = std::make_unique<SliderAttachment> (
        apvts, SimpleExciterAudioProcessor::freqParameterID, freqSlider.slider);
    mixAttachment = std::make_unique<SliderAttachment> (
        apvts, SimpleExciterAudioProcessor::mixParameterID, mixSlider.slider);
    outputAttachment = std::make_unique<SliderAttachment> (
        apvts, SimpleExciterAudioProcessor::outputParameterID, outputSlider.slider);

    setSize (480, 360);
    startTimerHz (10);
}

SimpleExciterAudioProcessorEditor::~SimpleExciterAudioProcessorEditor()
{
    stopTimer();
}

void SimpleExciterAudioProcessorEditor::setupRotarySlider (juce::Slider& slider,
                                                           juce::Label& label,
                                                           const juce::String& name)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 18);
    slider.setColour (juce::Slider::rotarySliderFillColourId,    juce::Colour (0xff4da3ff));
    slider.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff3a3a3a));
    slider.setColour (juce::Slider::thumbColourId,               juce::Colours::whitesmoke);
    slider.setColour (juce::Slider::textBoxTextColourId,         juce::Colours::lightgrey);
    addAndMakeVisible (slider);

    label.setText (name, juce::dontSendNotification);
    label.setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    label.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (label);
}

//==============================================================================
void SimpleExciterAudioProcessorEditor::timerCallback()
{
    // Keep the ON toggle in sync with the bypass parameter.
    const bool effectOn = audioProcessor.getValueTreeState()
        .getRawParameterValue (SimpleExciterAudioProcessor::bypassParameterID)
        ->load() < 0.5f;

    if (powerToggle.getToggleState() != effectOn)
        powerToggle.setToggleState (effectOn, juce::dontSendNotification);
}

void SimpleExciterAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff202024));
}

void SimpleExciterAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (16);

    titleLabel.setBounds (area.removeFromTop (32));
    area.removeFromTop (10);

    // Top row: Mode combo (left) + ON toggle (right)
    auto topRow = area.removeFromTop (30);
    auto powerArea = topRow.removeFromRight (90);
    powerToggle.setBounds (powerArea);
    modeLabel.setBounds (topRow.removeFromLeft (50));
    topRow.removeFromLeft (6);
    modeBox.setBounds (topRow.removeFromLeft (160));
    area.removeFromTop (20);

    // Four rotary sliders in a row
    const int columnWidth = area.getWidth() / 4;
    for (auto* item : { &driveSlider, &freqSlider, &mixSlider, &outputSlider })
    {
        auto column = area.removeFromLeft (columnWidth);
        item->label.setBounds (column.removeFromTop (22));
        column.removeFromTop (4);
        item->slider.setBounds (column.removeFromTop (150));
    }
}
