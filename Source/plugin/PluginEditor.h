#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "VenueView.h"

// Dark "club at night" look: neon arcs on the knobs, pill toggles.
class VenueLookAndFeel : public juce::LookAndFeel_V4
{
public:
    VenueLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
};

// All controls live in a fixed-size content component that is scaled to the window.
class VenueVRContent : public juce::Component, private juce::Timer
{
public:
    static constexpr int W = 1280, H = 800;
    static constexpr int kPages = 9;

    explicit VenueVRContent (VenueVRProcessor&);
    ~VenueVRContent() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    VenueView& getView() { return view; }
    void showPage (int page);
    void setImmersive (bool);

private:
    struct Control
    {
        int param = 0;
        int page = 0;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::ComboBox> combo;
        std::unique_ptr<juce::ToggleButton> toggle;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sAttach;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> cAttach;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bAttach;
        juce::Rectangle<int> cell;
        juce::Component* comp() const;
    };

    void buildControls();
    void layoutPage();
    void showPresetMenu();
    void savePresetDialog();
    void timerCallback() override;
    void drawMeter (juce::Graphics&, juce::Rectangle<float>, float db, const juce::String& label);

    VenueVRProcessor& proc;
    VenueLookAndFeel lnf;
    VenueView view;
    std::vector<std::unique_ptr<Control>> controls;
    juce::TextButton tabs[kPages];
    juce::TextButton viewButtons[vv::kNumViews];
    juce::ComboBox venueBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> venueAttach;
    juce::TextButton presetButton, prevButton { "<" }, nextButton { ">" }, saveButton { "SAVE" };
    juce::TextButton fullButton { "FULL VIEW" };
    juce::ToggleButton bypassButton { "BYPASS" }, matchButton { "LEVEL MATCH" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttach, matchAttach;
    juce::ComboBox lookBox;
    juce::Label strobeWarning;
    std::unique_ptr<juce::AlertWindow> saveWindow;
    int page = 0;
    bool immersive = false;
    int shownVenue = -1, shownView = -1;
    float inDb = -60, outDb = -60;
    juce::String shownPreset;
    juce::Rectangle<int> viewArea, tabArea, panelArea, meterArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VenueVRContent)
};

class VenueVREditor : public juce::AudioProcessorEditor
{
public:
    explicit VenueVREditor (VenueVRProcessor&);
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::black); }
    VenueVRContent& getContent() { return content; }

private:
    VenueVRProcessor& proc;
    VenueVRContent content;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VenueVREditor)
};
