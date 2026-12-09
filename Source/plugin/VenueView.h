// The 3D venue: a software-rendered, VR-style view from the chosen viewpoint, with the light show,
// haze, the stage, the PA and a dancing crowd. Drag to look around, double-click for immersive mode.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

class VenueView : public juce::Component, private juce::Timer
{
public:
    explicit VenueView (VenueVRProcessor&);
    ~VenueView() override;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    std::function<void()> onDoubleClick;

    // Advances the show by dt seconds using the processor's live music features (the snapshot tool
    // calls this with fake features to render stills).
    void advance (double dt);
    vv::ShowInput& overrideInput() { return forced; }   // used when useForcedInput is set
    bool useForcedInput = false;
    void setAnimating (bool on) { if (on) startTimerHz (fps); else stopTimer(); }
    double lastRenderMs() const { return renderMs; }

private:
    struct Person
    {
        vv::Vec3 pos;
        float height, phase, style, hue, shirt;
        bool phone, onTier;
    };

    void timerCallback() override;
    void rebuildIfNeeded();
    void render (juce::Graphics&, int w, int h);

    // drawing helpers (world space -> screen)
    bool proj (const vv::Vec3&, juce::Point<float>&, float& depth) const;
    void fillPoly (juce::Graphics&, std::vector<vv::Vec3> pts, juce::Colour c, juce::Colour bottom = {}) const;
    void fillBox (juce::Graphics&, const vv::Vec3& lo, const vv::Vec3& hi, juce::Colour c, float shade = 1.0f) const;
    void drawLine3 (juce::Graphics&, const vv::Vec3& a, const vv::Vec3& b, juce::Colour c, float thick) const;
    bool clipSegment (vv::Vec3& a, vv::Vec3& b) const;   // camera-space near-plane clip of a world segment

    void drawSky (juce::Graphics&);
    void drawRoom (juce::Graphics&);
    void drawScenery (juce::Graphics&);
    void drawStage (juce::Graphics&);
    void drawLedWall (juce::Graphics&);
    void drawWashes (juce::Graphics&);
    void drawMirrorBall (juce::Graphics&);
    void drawBeams (juce::Graphics&);
    void drawLasers (juce::Graphics&);
    void drawFog (juce::Graphics&);
    void drawCrowd (juce::Graphics&);
    void drawPerson (juce::Graphics&, const Person&, juce::Point<float> feet, float px, float depth);
    void drawEffects (juce::Graphics&);
    void drawHud (juce::Graphics&);
    void renderLedImage();

    juce::Colour lit (juce::Colour base, float amount = 1.0f) const;   // a surface lit by the show
    static juce::Colour toColour (const vv::Rgb&, float alpha = 1.0f);

    VenueVRProcessor& proc;
    vv::LightShow show;
    vv::ShowInput forced;
    vv::Camera cam;
    vv::Room room;
    int W = 800, H = 450;
    int fps = 24;
    int builtVenue = -1, builtQuality = -1;
    float builtSize = -1, builtCrowd = -1;
    std::vector<Person> people;
    std::vector<vv::Vec3> stars, trees, tierDots, mirrorDirs;
    juce::Image frame, ledImg, vignette;
    float adaptiveRes = 1.0f;
    double lastTick = 0, renderMs = 0;
    float bob = 0;
    juce::Point<float> dragStart;
    float yawAtDrag = 0, pitchAtDrag = 0;
    bool dragging = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VenueView)
};
