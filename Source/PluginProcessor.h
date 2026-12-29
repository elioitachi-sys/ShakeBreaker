#pragma once
#include <JuceHeader.h>
#include "Dsp.h"

class ShakeBreakerProcessor : public juce::AudioProcessor
{
public:
    ShakeBreakerProcessor();
    ~ShakeBreakerProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "ShakeBreaker"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- Capture Motion ----
    void commitMotion (int slot, int eq, int band, const std::vector<float>& oct, const std::vector<float>& db);
    void clearMotion (int slot);

    juce::AudioProcessorValueTreeState apvts;

    // Info para la GUI
    std::atomic<int>   motionLen[sb::kSlots], motionEq[sb::kSlots], motionBand[sb::kSlots];
    std::atomic<float> shownOct[sb::kEQs][sb::kBands], shownDb[sb::kEQs][sb::kBands];
    double getSR() const { return sampleRate; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    struct Motion { int eq = 0, band = 0, length = 0; float oct[sb::kMotionMax] {}; float db[sb::kMotionMax] {}; };
    Motion motions[sb::kSlots];
    juce::SpinLock motionLock;
    double motPhase[sb::kSlots] {};

    double sampleRate = 44100.0;

    // parámetros (punteros atómicos)
    std::atomic<float> *eqFreq[sb::kEQs][sb::kBands], *eqGain[sb::kEQs][sb::kBands],
                       *eqQ[sb::kEQs][sb::kBands], *eqTarget[sb::kEQs][sb::kBands], *eqOn[sb::kEQs];
    std::atomic<float> *motOn[sb::kSlots], *motRate[sb::kSlots], *motDepth[sb::kSlots];
    std::atomic<float> *preType, *preAmt, *waveAmt, *finType, *finAmt,
                       *colTilt, *colExc, *colBits, *colDown, *mixP, *outDb;

    // estado DSP
    sb::Biquad bands[sb::kEQs][sb::kBands][2];
    bool bandActive[sb::kEQs][sb::kBands] {};
    float offOct[sb::kEQs][sb::kBands] {}, offDb[sb::kEQs][sb::kBands] {};

    float sPre = 0, sWave = 0, sFin = 0, sTilt = 0, sExc = 0, sMix = 1, sOut = 1;
    float lpTilt[2] {}, lpExc[2] {}, hold[2] {}, dcX[2] {}, dcY[2] {};
    int   dsCount[2] {};

    void computeMotion (int len, bool haveMotion);
    void updateCoeffs();
    void processEQ (int e, float* l, float* r, int len);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShakeBreakerProcessor)
};
