#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PitchDetector.h"
#include "ScaleEngine.h"
#include "FormantProcessor.h"
#include "PitchShifter.h"
#include "TelemetryBuffer.h"

inline const char* const noteIds[] { "n0","n1","n2","n3","n4","n5","n6","n7","n8","n9","n10","n11" };

class TuneProcessor : public juce::AudioProcessor, private juce::Timer {
public:
    TuneProcessor();
    void prepareToPlay(double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Metreal Tune"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.1; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    float get(const char* id) const { return apvts.getRawParameterValue(id)->load(); }
    void set(const juce::String& id, float value);
    void selectAB(int);
    void copyAB();
    void selectSlot(int);
    void factory(int);

    juce::UndoManager undo;
    juce::AudioProcessorValueTreeState apvts;
    TelemetryBuffer telemetry;
    std::atomic<float> inNote { -1 }, outNote { -1 }, inLevel { 0 }, outLevel { 0 };
    int ab = 0, slot = 0;
    juce::String presetName { "No preset selected" };
private:
    void timerCallback() override { setLatencySamples(latency.load()); }
    int latencyFor(bool low) const { return (int)(sampleRate * (low ? 0.025 : 0.040)); }
    juce::ValueTree abState[2], slotState[4];
    PitchDetector detector;
    PitchShifter shifter;
    juce::SmoothedValue<float> amount, bypass, tone;
    std::atomic<int> latency { 0 };
    double sampleRate = 48000, phase = 0;
    int target = -1, candidate = -1, candidateTime = 0, held = 0, frameClock = 0;
    float corr = 0, centre = 0;
    std::vector<float> periodLine, semiLine;
    size_t linePos = 0;
    bool midiHeld[128] {};
};
