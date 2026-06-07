#pragma once

#include <JuceHeader.h>
#include <atomic>

class ReverbEngine;

class RMX16AudioProcessor : public juce::AudioProcessor,
                             public juce::AudioProcessorValueTreeState::Listener
{
public:
    RMX16AudioProcessor();
    ~RMX16AudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "AlphaReMiX64Verb"; }
    bool acceptsMidi()  const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // Output peak level — written by audio thread, read by editor timer for VU LEDs
    std::atomic<float> outputLevel { 0.0f };

private:
    void parameterChanged(const juce::String& parameterID, float newValue) override;

    enum class Program { Ambience, Room, Hall1, Hall2, Plate, NonLin1, NonLin2, Reverse, count };
    std::atomic<int> currentProgramIndex { 0 };
    std::vector<std::unique_ptr<ReverbEngine>> engines;

    juce::dsp::ProcessSpec    spec;
    juce::AudioBuffer<float>  dryBuffer;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RMX16AudioProcessor)
};
