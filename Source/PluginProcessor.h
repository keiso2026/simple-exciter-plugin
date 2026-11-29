#pragma once

#include <JuceHeader.h>

//==============================================================================
/** Simple Exciter - a primitive, educational half-clip exciter.

    Signal chain:
        input --+--> dry ------------------------------------+
                |                                            +--> Output gain --> out
                +--> high-pass (Freq) --> Drive gain         |
                     --> half-clip: max(x, 0)                |
                     --> DC blocker (~20 Hz high-pass)     |
                     --> added back via Mix -----------------+

    Half-wave rectification (keeping only the positive half of the
    waveform) generates new harmonics that were not in the original
    signal. Adding only the high-passed, rectified signal back to the
    dry signal is the classic, primitive exciter principle.

    Parameters (all automatable, via APVTS):
      bypass  bool    false = effect ON, true = bypass (dry only).
                      Switching is crossfaded over ~40 ms (see
                      smoothedBypassGain) to avoid click/pop noise;
                      once the fade completes, bypass is a true
                      dry passthrough (no Output gain).
      drive   0..100 %          default 40
      freq    1000..12000 Hz    default 3000 (log-ish skew)
      mix     0..100 %          default 30
      output  -24..+12 dB       default 0
      mode    choice  Vocal / Guitar / Master, default Vocal.
                      Changing the mode sets drive/freq/mix to the
                      preset values (output is untouched). It is only
                      applied when the mode value actually changes,
                      never repeatedly, so afterwards the knobs can be
                      tweaked freely while the mode stays selected.
*/
class SimpleExciterAudioProcessor final : public juce::AudioProcessor
{
public:
    SimpleExciterAudioProcessor();
    ~SimpleExciterAudioProcessor() override;

    //==========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    //==========================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    //==========================================================================
    const juce::String getName() const override { return JucePlugin_Name; }

    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    //==========================================================================
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    //==========================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    juce::AudioProcessorValueTreeState& getValueTreeState() { return apvts; }

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    static constexpr const char* bypassParameterID = "bypass";
    static constexpr const char* driveParameterID  = "drive";
    static constexpr const char* freqParameterID   = "freq";
    static constexpr const char* mixParameterID    = "mix";
    static constexpr const char* outputParameterID = "output";
    static constexpr const char* modeParameterID   = "mode";

private:
    void applyModePresetIfChanged();
    void setParameterValue (const char* parameterID, float plainValue);

    juce::AudioProcessorValueTreeState apvts;

    std::atomic<float>* bypassParameter = nullptr;
    std::atomic<float>* driveParameter  = nullptr;
    std::atomic<float>* freqParameter   = nullptr;
    std::atomic<float>* mixParameter    = nullptr;
    std::atomic<float>* outputParameter = nullptr;
    std::atomic<float>* modeParameter   = nullptr;

    // Mode change detection: -1 until the first processBlock call, which
    // only records the current mode (so a restored session is not
    // overwritten by the preset on load).
    int lastMode = -1;

    // One 2nd-order high-pass filter object; it keeps separate state
    // per channel internally (prepared for up to 2 channels) and its
    // processSample() takes a channel index.
    juce::dsp::StateVariableTPTFilter<float> highPassFilter;

    // One-pole DC blocker state per channel (after the rectifier).
    std::array<float, 2> dcPrevInput  { 0.0f, 0.0f };
    std::array<float, 2> dcPrevOutput { 0.0f, 0.0f };
    float dcCoeff = 0.995f; // set properly in prepareToPlay (~20 Hz)

    // Smoothed parameter values (per-sample, ~20 ms) to avoid zipper noise.
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedDrivePercent;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedFreqHz;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedMixPercent;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedOutputGain;

    // Bypass crossfade (v1.0.1): 1.0 = effect fully on, 0.0 = fully
    // bypassed. Ramped over ~40 ms per sample so toggling ON/OFF does
    // not produce a click from the dry/wet waveform discontinuity.
    // The DSP chain always runs, so the filter / DC-blocker state
    // stays continuous while bypassed.
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedBypassGain;

    double currentSampleRate = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SimpleExciterAudioProcessor)
};
