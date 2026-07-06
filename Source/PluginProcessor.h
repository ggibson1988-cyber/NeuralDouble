/*
  ==============================================================================
    NeuralDouble — PluginProcessor.h
  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include <array>
#include <atomic>
#include <random>

class NeuralDoubleAudioProcessor : public juce::AudioProcessor
{
public:
    NeuralDoubleAudioProcessor();
    ~NeuralDoubleAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

   #ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
   #endif

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;
    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Public so the editor can bind attachments directly
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    // -------------------------------------------------------------------------
    // Procedural seeding — each plugin instance gets a unique mathematical seed
    // -------------------------------------------------------------------------
    static std::atomic<int> instanceCounter;
    int   instanceSeed;
    std::mt19937 rng;

    // -------------------------------------------------------------------------
    // Smoothed parameters (jitter-free automation)
    // -------------------------------------------------------------------------
    juce::SmoothedValue<float> smoothedCrossover;
    juce::SmoothedValue<float> smoothedSmoothing;
    juce::SmoothedValue<float> smoothedGateRoom;
    juce::SmoothedValue<float> smoothedPosition;

    // -------------------------------------------------------------------------
    // Fractional delay line — timing drift + Doppler pitch variance
    // -------------------------------------------------------------------------
    static constexpr int kDelayBufferSize = 8192;  // ~170 ms headroom @ 48 kHz
    std::array<float, kDelayBufferSize> delayBuffer {};
    int   delayWritePos       = 0;
    float currentDelaySamples = 100.f;

    // -------------------------------------------------------------------------
    // Brownian random-walk modulation (replaces cyclical LFO)
    //   rwTiming — macro timing offset, glides on 3–9 s intervals.
    //              Alpha-limited so Doppler pitch shift stays ≤ 11.5 cents.
    //   rwPitch  — micro pitch variance, impulse every 0.15–1.5 s.
    //              Velocity clamped to 0–12 cents equivalent.
    // -------------------------------------------------------------------------
    struct BrownianWalk
    {
        float position  = 0.f;   // current smoothed value (samples)
        float velocity  = 0.f;   // current velocity (samples / sample)
        float target    = 0.f;   // next glide target
        int   countdown = 1;     // samples until next random impulse
    };
    BrownianWalk rwTiming;
    BrownianWalk rwPitch;
    float        rwTimingAlpha = 0.f;   // 1 / (3 * sampleRate), precomputed

    // -------------------------------------------------------------------------
    // All-pass phase decorrelation — 6 first-order stages, seed-unique coeffs
    // -------------------------------------------------------------------------
    static constexpr int kNumAPStages = 6;
    std::array<float, kNumAPStages> apCoeff {};   // filter coefficients
    std::array<float, kNumAPStages> apW     {};   // w[n-1] state per stage

    // -------------------------------------------------------------------------
    // Biquad HPF for Side channel (two cascaded = 4th order = 24 dB/oct)
    // -------------------------------------------------------------------------
    struct BiquadCoeffs { float b0=0,b1=0,b2=0,a1=0,a2=0; };
    struct BiquadState  { float x1=0,x2=0,y1=0,y2=0; };
    std::array<BiquadCoeffs, 2> hpfCoeffs {};
    std::array<BiquadState,  2> hpfState  {};

    // -------------------------------------------------------------------------
    // Transient / envelope detection
    // -------------------------------------------------------------------------
    float envFollower     = 0.f;
    float prevEnvFollower = 0.f;
    float envAttackCoeff  = 0.f;
    float envReleaseCoeff = 0.f;

    float transientGain       = 1.f;
    float transientGainTarget = 1.f;

    // -------------------------------------------------------------------------
    // Gate / Room state
    // -------------------------------------------------------------------------
    float gateGain  = 1.f;
    float roomDecay = 0.f;

    double currentSampleRate = 44100.0;

    // -------------------------------------------------------------------------
    // DSP helpers — defined inline here for zero-overhead inlining
    // -------------------------------------------------------------------------

    // First-order all-pass: H(z) = (g + z^-1) / (1 + g*z^-1), |H| = 1 for all f
    static inline float processAP (float x, float g, float& w) noexcept
    {
        const float wPrev = w;
        w = x - g * wPrev;
        return g * w + wPrev;
    }

    // Direct-form I biquad
    static inline float processBQ (float x, const BiquadCoeffs& c, BiquadState& s) noexcept
    {
        const float y = c.b0*x + c.b1*s.x1 + c.b2*s.x2 - c.a1*s.y1 - c.a2*s.y2;
        s.x2 = s.x1; s.x1 = x;
        s.y2 = s.y1; s.y1 = y;
        return y;
    }

    // Linear-interpolated read from circular delay buffer
    float readDelay (float delaySamples) const noexcept;

    // Recompute Butterworth HPF coefficients (called per block when crossover changes)
    void updateHPF (float cutoffHz) noexcept;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NeuralDoubleAudioProcessor)
};
