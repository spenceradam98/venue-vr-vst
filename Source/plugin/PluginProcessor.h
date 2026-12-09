#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"
#include "LightShow.h"

class VenueVRProcessor : public juce::AudioProcessor,
                         private juce::AudioProcessorValueTreeState::Listener,
                         private juce::AsyncUpdater
{
public:
    VenueVRProcessor();
    ~VenueVRProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return vv::Engine::kTailSeconds; }
    juce::AudioProcessorParameter* getBypassParameter() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override { return juce::jmax (0, currentProgram); }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- presets (factory + user files)
    void loadFactoryPreset (int index);
    bool loadUserPreset (const juce::File&);
    bool saveUserPreset (const juce::String& name);
    juce::Array<juce::File> userPresets() const;
    static juce::File userPresetFolder();
    juce::String getPresetName() const { return presetName; }
    void stepPreset (int delta);

    // ---- light-show looks
    void applyLook (int lookIndex);

    // ---- UI state saved with the session
    float uiScale = 0.85f;
    int page = 0;
    bool immersive = false;

    void setParamFromUi (int index, float value);
    float param (int index) const { return raw[(size_t) index]->load(); }

    vv::Engine& getEngine() { return engine; }
    // host transport for the light show
    std::atomic<bool> hostPlaying { false };
    std::atomic<double> hostBpm { 0 }, hostPpq { 0 };

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    void applyValues (const vv::ParamValues&);
    void parameterChanged (const juce::String& id, float value) override;
    void handleAsyncUpdate() override;

    vv::Engine engine;
    std::array<std::atomic<float>*, vv::NumParams> raw {};
    std::vector<float> scratchL, scratchR;
    int currentProgram = 0;
    juce::String presetName;
    std::atomic<int> venueSeen { -1 };   // the venue the house show was last applied for

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VenueVRProcessor)
};
