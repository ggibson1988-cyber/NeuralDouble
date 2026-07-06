/*
  ==============================================================================
    NeuralDouble — PluginProcessor.cpp
  ==============================================================================
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
// Static instance counter — guarantees every plugin instance has a unique seed
std::atomic<int> NeuralDoubleAudioProcessor::instanceCounter { 0 };

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout
NeuralDoubleAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        "inputMode", "Input Mode",
        juce::StringArray { "Electric", "Acoustic" }, 0));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        "monoCrossover", "Mono Crossover",
        juce::NormalisableRange<float> (20.f, 250.f, 0.1f, 0.5f), 120.f));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        "smoothing", "Smoothing",
        juce::NormalisableRange<float> (0.f, 100.f, 0.1f), 50.f));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        "gateRoom", "Gate / Room",
        juce::NormalisableRange<float> (-100.f, 100.f, 0.1f), 0.f));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        "position", "Position",
        juce::NormalisableRange<float> (-100.f, 100.f, 0.1f), 0.f));

    return layout;
}

//==============================================================================
NeuralDoubleAudioProcessor::NeuralDoubleAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
    : AudioProcessor (BusesProperties()
                     #if ! JucePlugin_IsMidiEffect
                      #if ! JucePlugin_IsSynth
                       .withInput  ("Input",  juce::AudioChannelSet::mono(),   true)
                      #endif
                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                     #endif
                     ),
      apvts (*this, nullptr, "NeuralDoubleState", createParameterLayout()),
      instanceSeed (instanceCounter.fetch_add (1, std::memory_order_relaxed)),
      rng (static_cast<unsigned int> (instanceSeed ^ 0xCA11AB1Eu))
#else
    : apvts (*this, nullptr, "NeuralDoubleState", createParameterLayout()),
      instanceSeed (instanceCounter.fetch_add (1, std::memory_order_relaxed)),
      rng (static_cast<unsigned int> (instanceSeed ^ 0xCA11AB1Eu))
#endif
{
}

NeuralDoubleAudioProcessor::~NeuralDoubleAudioProcessor() {}

//==============================================================================
const juce::String NeuralDoubleAudioProcessor::getName() const { return JucePlugin_Name; }

bool NeuralDoubleAudioProcessor::acceptsMidi() const
{
   #if JucePlugin_WantsMidiInput
    return true;
   #else
    return false;
   #endif
}

bool NeuralDoubleAudioProcessor::producesMidi() const
{
   #if JucePlugin_ProducesMidiOutput
    return true;
   #else
    return false;
   #endif
}

bool NeuralDoubleAudioProcessor::isMidiEffect() const
{
   #if JucePlugin_IsMidiEffect
    return true;
   #else
    return false;
   #endif
}

double NeuralDoubleAudioProcessor::getTailLengthSeconds() const { return 0.5; }

int  NeuralDoubleAudioProcessor::getNumPrograms()                          { return 1; }
int  NeuralDoubleAudioProcessor::getCurrentProgram()                       { return 0; }
void NeuralDoubleAudioProcessor::setCurrentProgram (int)                   {}
const juce::String NeuralDoubleAudioProcessor::getProgramName (int)        { return {}; }
void NeuralDoubleAudioProcessor::changeProgramName (int, const juce::String&) {}

//==============================================================================
void NeuralDoubleAudioProcessor::prepareToPlay (double sampleRate, int /*samplesPerBlock*/)
{
    currentSampleRate = sampleRate;

    // Reset delay buffer
    delayBuffer.fill (0.f);
    delayWritePos       = 0;
    currentDelaySamples = static_cast<float> (5e-3 * sampleRate);  // 5 ms initial

    // Reset all-pass state
    apW.fill (0.f);

    // Reset biquad state
    for (auto& s : hpfState) s = {};

    // Reset envelope / gate state
    envFollower     = 0.f;
    prevEnvFollower = 0.f;
    transientGain   = 1.f;
    gateGain        = 1.f;
    roomDecay       = 0.f;

    // ------------------------------------------------------------------
    // Brownian random-walk initialisation — each instance starts at a
    // seed-unique timing offset so parallel instances never track together.
    // rwTimingAlpha is sized so the worst-case Doppler pitch stays ≤ 11.5 cents.
    // ------------------------------------------------------------------
    {
        const float srf = static_cast<float> (sampleRate);
        std::uniform_real_distribution<float> initPosDist (0.2f, 0.8f);
        rwTiming           = {};
        rwTiming.position  = initPosDist (rng) * 5e-3f * srf;   // 0–5 ms initial offset
        rwTiming.target    = rwTiming.position;
        rwTiming.countdown = 1;   // fire on first sample
        rwPitch            = {};
        rwPitch.countdown  = 1;
        rwTimingAlpha      = 1.f / (3.f * srf);   // 3-second glide → < 12 cents max Doppler
    }

    // ------------------------------------------------------------------
    // Seed-unique all-pass coefficients — distributed across the audio
    // band so different spectral regions receive different phase rotation.
    // ------------------------------------------------------------------
    const float baseCoeffs[kNumAPStages] = { 0.30f, 0.45f, 0.57f, 0.68f, 0.80f, 0.91f };
    std::uniform_real_distribution<float> jitter (-0.06f, 0.06f);
    for (int i = 0; i < kNumAPStages; ++i)
        apCoeff[i] = juce::jlimit (0.10f, 0.94f, baseCoeffs[i] + jitter (rng));

    // ------------------------------------------------------------------
    // HPF initialisation (coefficients will be set accurately on first block)
    // ------------------------------------------------------------------
    updateHPF (120.f);

    // ------------------------------------------------------------------
    // Smoothed-value ramp times
    // ------------------------------------------------------------------
    const double rampSec = 0.05;
    smoothedCrossover.reset (sampleRate, rampSec);
    smoothedSmoothing.reset (sampleRate, rampSec);
    smoothedGateRoom .reset (sampleRate, rampSec);
    smoothedPosition .reset (sampleRate, rampSec);

    smoothedCrossover.setCurrentAndTargetValue (
        apvts.getRawParameterValue ("monoCrossover")->load());
    smoothedSmoothing.setCurrentAndTargetValue (
        apvts.getRawParameterValue ("smoothing")->load());
    smoothedGateRoom .setCurrentAndTargetValue (
        apvts.getRawParameterValue ("gateRoom")->load());
    smoothedPosition .setCurrentAndTargetValue (
        apvts.getRawParameterValue ("position")->load());

    // Envelope follower time constants (will be updated per-block by inputMode)
    const float srF = static_cast<float> (sampleRate);
    envAttackCoeff  = 1.f - std::exp (-1.f / (0.001f * srF));   // 1 ms
    envReleaseCoeff = 1.f - std::exp (-1.f / (0.060f * srF));   // 60 ms
}

void NeuralDoubleAudioProcessor::releaseResources() {}

//==============================================================================
#ifndef JucePlugin_PreferredChannelConfigurations
bool NeuralDoubleAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
  #if JucePlugin_IsMidiEffect
    juce::ignoreUnused (layouts);
    return true;
  #else
    // Strictly enforce Mono Input → Stereo Output
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

   #if ! JucePlugin_IsSynth
    if (layouts.getMainInputChannelSet() != juce::AudioChannelSet::mono())
        return false;
   #endif

    return true;
  #endif
}
#endif

//==============================================================================
// DSP helpers
//==============================================================================

void NeuralDoubleAudioProcessor::updateHPF (float cutoffHz) noexcept
{
    // 2nd-order Butterworth HPF via bilinear transform with frequency pre-warping.
    // Two identical cascaded sections → 4th order → ≥24 dB/oct.
    const float K    = std::tan (juce::MathConstants<float>::pi * cutoffHz
                                 / static_cast<float> (currentSampleRate));
    const float K2   = K * K;
    const float norm = 1.f / (1.f + juce::MathConstants<float>::sqrt2 * K + K2);

    BiquadCoeffs c;
    c.b0 =  norm;
    c.b1 = -2.f * norm;
    c.b2 =  norm;
    c.a1 =  2.f * (K2 - 1.f) * norm;
    c.a2 = (1.f - juce::MathConstants<float>::sqrt2 * K + K2) * norm;

    hpfCoeffs[0] = c;
    hpfCoeffs[1] = c;   // identical cascade for max-flat Butterworth rolloff
}

float NeuralDoubleAudioProcessor::readDelay (float delaySamples) const noexcept
{
    // delayWritePos points to the NEXT write slot; last written sample is at writePos-1.
    // Reading d samples back: index = writePos - d  (read-before-write ordering)
    float idx = static_cast<float> (delayWritePos) - delaySamples;
    if (idx < 0.f) idx += static_cast<float> (kDelayBufferSize);

    const int i0   = static_cast<int> (idx) & (kDelayBufferSize - 1);  // power-of-2 mask
    const int i1   = (i0 - 1 + kDelayBufferSize) & (kDelayBufferSize - 1);
    const float fr = idx - std::floor (idx);

    return delayBuffer[i0] * (1.f - fr) + delayBuffer[i1] * fr;
}

//==============================================================================
void NeuralDoubleAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                               juce::MidiBuffer& /*midiMessages*/)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numOut     = getTotalNumOutputChannels();

    if (numOut < 2)
    {
        buffer.clear();
        return;
    }

    // ------------------------------------------------------------------
    // Refresh smoothed parameter targets (atomic loads — lock-free)
    // ------------------------------------------------------------------
    smoothedCrossover.setTargetValue (apvts.getRawParameterValue ("monoCrossover")->load());
    smoothedSmoothing.setTargetValue (apvts.getRawParameterValue ("smoothing")->load());
    smoothedGateRoom .setTargetValue (apvts.getRawParameterValue ("gateRoom")->load());
    smoothedPosition .setTargetValue (apvts.getRawParameterValue ("position")->load());

    const int inputMode = static_cast<int> (apvts.getRawParameterValue ("inputMode")->load());

    // Per-block envelope follower time constants (inputMode switches thresholds)
    const float srF = static_cast<float> (currentSampleRate);
    if (inputMode == 0)   // Electric: fast attack, moderate release
    {
        envAttackCoeff  = 1.f - std::exp (-1.f / (0.0010f * srF));
        envReleaseCoeff = 1.f - std::exp (-1.f / (0.0500f * srF));
    }
    else                  // Acoustic: slightly slower for complex strumming
    {
        envAttackCoeff  = 1.f - std::exp (-1.f / (0.0050f * srF));
        envReleaseCoeff = 1.f - std::exp (-1.f / (0.1000f * srF));
    }

    // Transient detection sensitivity per mode
    const float transientThresh = (inputMode == 0) ? 0.04f : 0.015f;
    // Attack dip applied to clone at onset (Electric = sharper, Acoustic = gentler)
    const float transientDip    = (inputMode == 0) ? 0.25f : 0.50f;
    // Transient gain recovery rate (per-sample)
    const float transientRecover = (inputMode == 0) ? 0.0005f : 0.0002f;

    // Update HPF once per block using the current crossover value
    {
        const float crossNow = smoothedCrossover.getTargetValue();
        updateHPF (juce::jlimit (20.f, 250.f, crossNow));
        smoothedCrossover.skip (numSamples);   // advance smoother without per-sample HPF recalc
    }

    // Advance smoothing smoother once per block (not needed per-sample for Brownian walk).
    // maxDriftSamples is held constant for the block; updates at next walk step.
    smoothedSmoothing.skip (numSamples);
    const float smoothingBlock   = smoothedSmoothing.getCurrentValue();   // 0 – 100
    const float maxDriftMs       = 1.f + (1.f - smoothingBlock * 0.01f) * 19.f;
    const float maxDriftSamples  = maxDriftMs * 0.001f * srF;

    auto* leftData  = buffer.getWritePointer (0);   // original mono = left output
    auto* rightData = buffer.getWritePointer (1);   // clone          = right output

    // ------------------------------------------------------------------
    // Sample loop
    // ------------------------------------------------------------------
    for (int i = 0; i < numSamples; ++i)
    {
        const float gateRoomVal  = smoothedGateRoom .getNextValue();   // -100 – +100
        const float positionVal  = smoothedPosition .getNextValue();   // -100 – +100

        const float inputSample  = leftData[i];

        // --------------------------------------------------------------
        // Envelope follower (half-wave rectified RMS-like)
        // --------------------------------------------------------------
        const float rectified = std::abs (inputSample);
        const float eCoeff    = (rectified > envFollower) ? envAttackCoeff : envReleaseCoeff;
        envFollower          += eCoeff * (rectified - envFollower);

        // --------------------------------------------------------------
        // Transient detection: compare current envelope to previous frame
        // --------------------------------------------------------------
        const float envDelta = envFollower - prevEnvFollower;
        prevEnvFollower      = envFollower;

        if (envDelta > transientThresh)
            transientGainTarget = transientDip;   // dip the clone on attack
        else
            transientGainTarget = 1.f;

        transientGain += transientRecover * (transientGainTarget - transientGain);

        // --------------------------------------------------------------
        // Brownian random-walk modulation — two independent walks:
        //   rwTiming: macro timing offset, 0–maxDriftMs range, 3–9 s glides.
        //             Alpha-limited so Doppler pitch stays ≤ 11.5 cents.
        //   rwPitch:  micro pitch bend, impulse every 0.15–1.5 s.
        //             Velocity clamped to ±0.007 samples/sample (≈ 12 cents).
        // The countdown fires at different random intervals per instance, so
        // every plugin instance in a project drifts on a unique trajectory.
        // kRngNorm maps mt19937's uint output to [0, 1).
        // --------------------------------------------------------------
        static constexpr float kRngNorm = 1.f / 4294967295.f;

        // --- Macro timing walk ---
        if (--rwTiming.countdown <= 0)
        {
            const float u      = static_cast<float> (rng()) * kRngNorm;
            rwTiming.target    = u * maxDriftSamples;
            const float intU   = static_cast<float> (rng()) * kRngNorm;
            rwTiming.countdown = static_cast<int> ((3.f + intU * 6.f) * srF);
        }
        rwTiming.position += rwTimingAlpha * (rwTiming.target - rwTiming.position);
        rwTiming.position  = juce::jlimit (0.f, maxDriftSamples + 1.f, rwTiming.position);

        // --- Micro pitch walk ---
        if (--rwPitch.countdown <= 0)
        {
            const float pRand   = static_cast<float> (rng()) * kRngNorm * 2.f - 1.f;
            rwPitch.velocity    = rwPitch.velocity * 0.35f + pRand * 0.004f;
            const float pU      = static_cast<float> (rng()) * kRngNorm;
            rwPitch.countdown   = static_cast<int> ((0.15f + pU * 1.35f) * srF);
        }
        rwPitch.velocity  = juce::jlimit (-0.007f, 0.007f, rwPitch.velocity);
        rwPitch.velocity *= 0.9998f;                         // gentle damping toward zero
        rwPitch.position += rwPitch.velocity;
        rwPitch.position *= 0.9997f;                         // soft spring back to centre
        rwPitch.position  = juce::jlimit (-3e-3f * srF, 3e-3f * srF, rwPitch.position);

        // Combined delay: macro offset (clone always ≥ 1 sample behind original)
        //                 + micro pitch variance (signed, small)
        currentDelaySamples = juce::jlimit (1.f, static_cast<float> (kDelayBufferSize - 2),
                                            rwTiming.position + rwPitch.position + 1.f);

        // --------------------------------------------------------------
        // Delay line: read clone (before write so minimum delay = 1 sample)
        // --------------------------------------------------------------
        float cloneSample = readDelay (currentDelaySamples);

        // Write mono input into circular buffer
        delayBuffer[delayWritePos] = inputSample;
        delayWritePos = (delayWritePos + 1) & (kDelayBufferSize - 1);

        // --------------------------------------------------------------
        // Apply transient gain shaping to clone's attack
        // --------------------------------------------------------------
        cloneSample *= transientGain;

        // --------------------------------------------------------------
        // All-pass phase decorrelation (6 cascaded stages)
        // Rotates spectral phases without altering magnitude, preventing
        // comb filtering when L+R are summed to mono.
        // --------------------------------------------------------------
        for (int s = 0; s < kNumAPStages; ++s)
            cloneSample = processAP (cloneSample, apCoeff[s], apW[s]);

        // --------------------------------------------------------------
        // Gate / Room processing (applied only to clone, never to dry)
        // --------------------------------------------------------------
        constexpr float kSilenceThresh = 0.003f;   // ≈ −50 dBFS
        const float gateRoomNorm = gateRoomVal * 0.01f;   // −1 .. +1

        if (gateRoomNorm < 0.f)
        {
            // GATE mode: clamp clone to silence during input silence.
            // More negative = faster, harder gate.
            const float gateSpeed = std::abs (gateRoomNorm);
            if (envFollower < kSilenceThresh)
            {
                const float closeRate = gateSpeed * 0.008f;
                gateGain = std::max (0.f, gateGain - closeRate);
            }
            else
            {
                const float openRate = 0.003f;   // ~1 ms open
                gateGain = std::min (1.f, gateGain + openRate);
            }
            cloneSample *= gateGain;
        }
        else if (gateRoomNorm > 0.f)
        {
            // ROOM mode: natural exponential decay tail during silence.
            gateGain = 1.f;
            // Decay time: 0% → 50 ms,  100% → 500 ms
            const float decayTimeSec = 0.05f + gateRoomNorm * 0.45f;
            const float decayCoeff   = std::exp (-1.f / (decayTimeSec * srF));
            roomDecay = cloneSample + decayCoeff * roomDecay;

            if (envFollower < kSilenceThresh)
                cloneSample += roomDecay * gateRoomNorm * 0.25f;
        }
        else
        {
            gateGain = 1.f;
        }

        // --------------------------------------------------------------
        // M/S encode
        // --------------------------------------------------------------
        const float mid  = (inputSample + cloneSample) * 0.5f;
        const float side = (inputSample - cloneSample) * 0.5f;

        // --------------------------------------------------------------
        // HPF Side channel — low-end below monoCrossover collapses to mono.
        // Coefficients already updated per-block above.
        // --------------------------------------------------------------
        float sideHP = processBQ (side, hpfCoeffs[0], hpfState[0]);
        sideHP       = processBQ (sideHP, hpfCoeffs[1], hpfState[1]);

        // --------------------------------------------------------------
        // Position — shifts stereo soundstage for mid/high content.
        // The HPF'd side signal is asymmetrically scaled before decode;
        // low-end (zeroed side) is unaffected → always centred.
        // pan = −1 (full left) … 0 (centre) … +1 (full right)
        // --------------------------------------------------------------
        const float pan   = positionVal * 0.01f;
        const float sideL = sideHP * (1.f - pan * 0.5f);
        const float sideR = sideHP * (1.f + pan * 0.5f);

        // --------------------------------------------------------------
        // M/S decode → stereo outputs
        // --------------------------------------------------------------
        leftData[i]  = mid + sideL;
        rightData[i] = mid - sideR;
    }
}

//==============================================================================
bool NeuralDoubleAudioProcessor::hasEditor() const { return true; }

juce::AudioProcessorEditor* NeuralDoubleAudioProcessor::createEditor()
{
    return new NeuralDoubleAudioProcessorEditor (*this);
}

//==============================================================================
void NeuralDoubleAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void NeuralDoubleAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xmlState));
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new NeuralDoubleAudioProcessor();
}
