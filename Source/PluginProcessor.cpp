#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
SimpleExciterAudioProcessor::SimpleExciterAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Parameters", createParameterLayout())
{
    bypassParameter = apvts.getRawParameterValue (bypassParameterID);
    driveParameter  = apvts.getRawParameterValue (driveParameterID);
    freqParameter   = apvts.getRawParameterValue (freqParameterID);
    mixParameter    = apvts.getRawParameterValue (mixParameterID);
    outputParameter = apvts.getRawParameterValue (outputParameterID);
    modeParameter   = apvts.getRawParameterValue (modeParameterID);
}

SimpleExciterAudioProcessor::~SimpleExciterAudioProcessor() = default;

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout
SimpleExciterAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    // Bypass: false = effect ON (default), true = bypass.
    // Switching is crossfaded (~40 ms, see smoothedBypassGain) to
    // avoid click noise; fully bypassed = dry passthrough unchanged.
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { bypassParameterID, 1 }, "Bypass", false));

    // Drive: 0..100 %, default 40 %. Mapped to 0..+24 dB before the rectifier.
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { driveParameterID, 1 }, "Drive",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 40.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));

    // Freq: 1000..12000 Hz, default 3000 Hz, skewed so the musically
    // useful low end of the range gets more knob travel.
    auto freqRange = juce::NormalisableRange<float> (1000.0f, 12000.0f, 1.0f);
    freqRange.setSkewForCentre (3500.0f);
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { freqParameterID, 1 }, "Freq", freqRange, 3000.0f,
        juce::AudioParameterFloatAttributes()
            .withLabel ("Hz")
            .withStringFromValueFunction ([] (float value, int)
            {
                if (value >= 1000.0f)
                    return juce::String (value / 1000.0f, 2) + " kHz";
                return juce::String ((int) value) + " Hz";
            })));

    // Mix: 0..100 %, default 30 %. Amount of exciter signal added to the dry.
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { mixParameterID, 1 }, "Mix",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 30.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));

    // Output: -24..+12 dB, default 0 dB.
    auto outputRange = juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f);
    outputRange.setSkewForCentre (0.0f);
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { outputParameterID, 1 }, "Output", outputRange, 0.0f,
        juce::AudioParameterFloatAttributes()
            .withLabel ("dB")
            .withStringFromValueFunction ([] (float value, int)
            {
                return juce::String (value, 1) + " dB";
            })));

    // Mode: preset selector. 0 = Vocal, 1 = Guitar, 2 = Master.
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { modeParameterID, 1 }, "Mode",
        juce::StringArray { "Vocal", "Guitar", "Master" }, 0));

    return layout;
}

//==============================================================================
void SimpleExciterAudioProcessor::setParameterValue (const char* parameterID, float plainValue)
{
    if (auto* param = apvts.getParameter (parameterID))
        param->setValueNotifyingHost (param->convertTo0to1 (plainValue));
}

void SimpleExciterAudioProcessor::applyModePresetIfChanged()
{
    const int mode = (int) modeParameter->load();

    // First call after loading: just remember the current mode, so a
    // restored Drive/Freq/Mix is not overwritten by the preset.
    if (lastMode < 0)
    {
        lastMode = mode;
        return;
    }

    if (mode == lastMode)
        return;

    lastMode = mode;

    // Preset table: Freq (Hz) / Drive (%) / Mix (%). Output is untouched.
    float freqHz = 3000.0f, drivePercent = 40.0f, mixPercent = 30.0f; // Vocal
    if (mode == 1)      { freqHz = 2000.0f; drivePercent = 50.0f; mixPercent = 35.0f; } // Guitar
    else if (mode == 2) { freqHz = 5000.0f; drivePercent = 25.0f; mixPercent = 15.0f; } // Master

    setParameterValue (freqParameterID,   freqHz);
    setParameterValue (driveParameterID,  drivePercent);
    setParameterValue (mixParameterID,    mixPercent);
    // Note: changing drive/freq/mix does not change the mode parameter,
    // so this cannot create a feedback loop.
}

//==============================================================================
void SimpleExciterAudioProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate;

    highPassFilter.prepare ({ sampleRate, 512, 2 });
    highPassFilter.setType (juce::dsp::StateVariableTPTFilterType::highpass);
    highPassFilter.setResonance (0.707f); // Butterworth
    highPassFilter.setCutoffFrequency (freqParameter->load());
    highPassFilter.reset();

    // One-pole DC blocker after the rectifier, cutoff approx. 20 Hz:
    //   y[n] = coeff * (y[n-1] + x[n] - x[n-1])
    dcCoeff = (float) std::exp (-2.0 * juce::MathConstants<double>::pi * 20.0 / sampleRate);
    dcPrevInput.fill (0.0f);
    dcPrevOutput.fill (0.0f);

    // Reset smoothers to the current parameter values.
    smoothedDrivePercent.reset (sampleRate, 0.02);
    smoothedFreqHz.reset (sampleRate, 0.02);
    smoothedMixPercent.reset (sampleRate, 0.02);
    smoothedOutputGain.reset (sampleRate, 0.02);

    smoothedDrivePercent.setCurrentAndTargetValue (driveParameter->load());
    smoothedFreqHz.setCurrentAndTargetValue (freqParameter->load());
    smoothedMixPercent.setCurrentAndTargetValue (mixParameter->load());
    smoothedOutputGain.setCurrentAndTargetValue (
        juce::Decibels::decibelsToGain (outputParameter->load()));

    // Bypass crossfade: ~40 ms ramp. Initialise to the current state
    // (not faded in) so loading a bypassed session starts bypassed.
    smoothedBypassGain.reset (sampleRate, 0.04);
    smoothedBypassGain.setCurrentAndTargetValue (
        bypassParameter->load() > 0.5f ? 0.0f : 1.0f);

    lastMode = -1;
}

void SimpleExciterAudioProcessor::releaseResources() {}

bool SimpleExciterAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();

    if (in != out)
        return false;

    return in == juce::AudioChannelSet::mono()
        || in == juce::AudioChannelSet::stereo();
}

//==============================================================================
void SimpleExciterAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                                juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    for (auto i = getTotalNumInputChannels(); i < getTotalNumOutputChannels(); ++i)
        buffer.clear (i, 0, buffer.getNumSamples());

    // v1.0.1: no hard true-bypass early return. The full DSP chain
    // always runs (even while bypassed) so the high-pass filter and
    // DC-blocker state stay continuous, and the dry/wet output is
    // crossfaded per sample via smoothedBypassGain (~40 ms). The old
    // early return froze the filter state and jumped instantly
    // between dry and wet, which caused a click/pop on toggle.
    // Note: applyModePresetIfChanged() now also runs while bypassed,
    // so a preset selected while bypassed is applied immediately
    // (previously the mode tracker was silently kept in sync and the
    // preset was only applied after un-bypassing in some cases).
    applyModePresetIfChanged();

    smoothedDrivePercent.setTargetValue (driveParameter->load());
    smoothedFreqHz.setTargetValue (freqParameter->load());
    smoothedMixPercent.setTargetValue (mixParameter->load());
    smoothedOutputGain.setTargetValue (
        juce::Decibels::decibelsToGain (outputParameter->load()));
    smoothedBypassGain.setTargetValue (
        bypassParameter->load() > 0.5f ? 0.0f : 1.0f);

    const int numChannels = juce::jmin (buffer.getNumChannels(), 2);
    const int numSamples  = buffer.getNumSamples();

    for (int sample = 0; sample < numSamples; ++sample)
    {
        // Advance the smoothers once per sample (not once per channel).
        // Drive: 0..100 % maps to 0..+24 dB of gain into the rectifier.
        const float driveGain = juce::Decibels::decibelsToGain (
            smoothedDrivePercent.getNextValue() / 100.0f * 24.0f);
        const float freqHz     = smoothedFreqHz.getNextValue();
        const float mixAmount  = smoothedMixPercent.getNextValue() / 100.0f;
        const float outputGain = smoothedOutputGain.getNextValue();
        const float bypassGain = smoothedBypassGain.getNextValue(); // 1 = on, 0 = bypassed

        for (int channel = 0; channel < numChannels; ++channel)
        {
            auto* data = buffer.getWritePointer (channel);
            const float dry = data[sample];

            // --- Exciter branch -------------------------------------------
            // 1) High-pass: only the highs get harmonics added.
            highPassFilter.setCutoffFrequency (freqHz);
            float exciter = highPassFilter.processSample (channel, dry);

            // 2) Drive: push the high-passed signal harder into the clipper.
            exciter *= driveGain;

            // 3) Half-clip / half-wave rectification: the negative half
            //    of the waveform is clipped to zero. This asymmetry is
            //    what generates the new harmonics (odd and even).
            exciter = juce::jmax (exciter, 0.0f);

            // 4) DC blocking: a half-rectified signal has a large DC
            //    offset and is strongly asymmetric. A gentle one-pole
            //    high-pass at ~20 Hz removes the DC while leaving the
            //    generated harmonics (which are in the audible highs)
            //    essentially untouched.
            const float blocked = dcCoeff * (dcPrevOutput[(size_t) channel] + exciter - dcPrevInput[(size_t) channel]);
            dcPrevInput[(size_t) channel]  = exciter;
            dcPrevOutput[(size_t) channel] = blocked;
            exciter = blocked;

            // --- Mix back with the dry signal, then Output gain -----------
            // Mix is additive: at 0 % you hear the dry signal only, and
            // the exciter signal is added on top as Mix is raised.
            const float wet = (dry + exciter * mixAmount) * outputGain;

            // Bypass crossfade: dry is the raw input, unchanged (no
            // Output gain), so once the fade completes (bypassGain == 0)
            // the bypassed sound is exactly the previous true bypass.
            data[sample] = dry * (1.0f - bypassGain) + wet * bypassGain;
        }
    }
}

//==============================================================================
juce::AudioProcessorEditor* SimpleExciterAudioProcessor::createEditor()
{
    return new SimpleExciterAudioProcessorEditor (*this);
}

//==============================================================================
void SimpleExciterAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto state = apvts.copyState(); state.isValid())
    {
        std::unique_ptr<juce::XmlElement> xml (state.createXml());
        copyXmlToBinary (*xml, destData);
    }
}

void SimpleExciterAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));

    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
    {
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
        lastMode = -1; // do not let the restored mode overwrite restored knobs
    }
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SimpleExciterAudioProcessor();
}
