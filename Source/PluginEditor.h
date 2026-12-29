#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

//==============================================================================
// Vista del EQ: puntos arrastrables + captura de movimiento
class EQView : public juce::Component, private juce::Timer
{
public:
    explicit EQView (ShakeBreakerProcessor& p);

    int  eq = 0, selBand = 0;
    bool captureArmed = false;
    int  captureSlot = 0;
    std::function<void (int)> onBandSelected;
    std::function<void()> onCaptured;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void timerCallback() override;
    juce::Rectangle<float> area() const { return getLocalBounds().toFloat().reduced (6.f); }
    float xOf (float f) const;
    float yOf (float g) const;
    float fOf (float x) const;
    float gOf (float y) const;
    juce::RangedAudioParameter* par (int b, const char* n) const;
    float val (int b, const char* n) const;
    void  setVal (int b, const char* n, float v);
    int   hit (juce::Point<float> pt) const;

    ShakeBreakerProcessor& proc;
    int dragBand = -1;
    bool capturing = false;
    float startF = 1000.f, startG = 0.f, curF = 1000.f, curG = 0.f;
    std::vector<float> capOct, capDb;
};

//==============================================================================
class ShakeBreakerEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ShakeBreakerEditor (ShakeBreakerProcessor&);
    ~ShakeBreakerEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider s;
        juce::Label l;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    void addKnob (Knob&, const juce::String& name, const juce::String& id);
    void place (Knob&, int x, int y);
    void bindBand();
    void selectEQ (int e);
    void timerCallback() override;

    ShakeBreakerProcessor& proc;

    EQView view;
    juce::TextButton eqTab[3];
    juce::ToggleButton eqOnBtn { "ON" }, captureBtn { "CAPTURE MOTION" };
    std::unique_ptr<BA> eqOnAtt;

    Knob kFreq, kGain, kQ;
    juce::ComboBox targetBox;
    std::unique_ptr<CA> targetAtt;
    juce::Label targetLbl;

    juce::TextButton recBtn[sb::kSlots], clearBtn[sb::kSlots];
    juce::ToggleButton playBtn[sb::kSlots];
    juce::Label infoLbl[sb::kSlots];
    Knob kRate[sb::kSlots], kDepth[sb::kSlots];
    std::unique_ptr<BA> playAtt[sb::kSlots];

    juce::ComboBox preBox, finBox;
    std::unique_ptr<CA> preAtt, finAtt;
    Knob kPre, kWave, kFin, kTilt, kExc, kBits, kDown, kMix, kOut;

    int curEQ = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShakeBreakerEditor)
};
