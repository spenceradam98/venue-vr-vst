// Renders the editor to PNG files for the docs (several venues, viewpoints and pages) and smoke-tests
// the processor: runs audio through every venue and checks the output.
// Build with -DVENUEVR_BUILD_SNAPSHOTS=ON; on Linux run under a display (e.g. xvfb-run).
// Usage: venuevr_snapshots <out-dir>
#include "../Source/plugin/PluginProcessor.h"
#include "../Source/plugin/PluginEditor.h"

namespace
{
void setP (VenueVRProcessor& p, const char* id, float v)
{
    if (auto* prm = p.apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

void write (const juce::Image& img, const juce::File& f)
{
    juce::FileOutputStream out (f);
    out.setPosition (0); out.truncate();
    juce::PNGImageFormat().writeImageToStream (img, out);
}

// fake music for still pictures: a loud groove with a full spectrum
void fakeMusic (vv::ShowInput& in, double t)
{
    in.low = 0.75f; in.mid = 0.5f; in.high = 0.4f; in.intensity = 1.0f;
    in.hostPlaying = true; in.hostBpm = 128; in.hostPpq = t * 128.0 / 60.0;
    for (int b = 0; b < 16; ++b) in.spectrum[b] = 0.25f + 0.6f * (float) std::abs (std::sin (b * 0.7 + t * 3));
    for (int k = 0; k < 64; ++k) in.wave[k] = 0.3f * (float) std::sin (k * 0.4 + t * 5) * (float) std::sin (k * 0.07);
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File dir (argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]) : juce::File::getCurrentWorkingDirectory());
    dir.createDirectory();

    // ---- smoke test: every venue at every viewpoint through the real processor
    VenueVRProcessor proc;
    proc.prepareToPlay (48000, 512);
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    bool finite = true;
    float peak = 0;
    for (int v = 0; v < vv::kNumVenues; ++v)
        for (int view = 0; view < vv::kNumViews; ++view)
        {
            setP (proc, "venue", (float) v);
            setP (proc, "view", (float) view);
            for (int b = 0; b < 40; ++b)
            {
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < 512; ++i) buf.setSample (c, i, 0.4f * std::sin ((float) (b * 512 + i) * (0.013f + 0.002f * c)));
                proc.processBlock (buf, midi);
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < 512; ++i) { const float x = buf.getSample (c, i); finite = finite && std::isfinite (x); peak = std::max (peak, std::abs (x)); }
            }
        }
    std::printf ("smoke test: 80 venue/viewpoint combinations, output peak %.3f, finite %d\n", peak, (int) finite);
    if (! finite || peak < 0.05f || peak > 1.0f) return 1;
    // state round trip
    juce::MemoryBlock state;
    proc.getStateInformation (state);
    VenueVRProcessor proc2;
    proc2.setStateInformation (state.getData(), (int) state.getSize());
    if (std::abs (proc2.param (vv::View) - proc.param (vv::View)) > 0.01f) { std::printf ("state round trip failed\n"); return 1; }

    // ---- pictures
    struct Shot { const char* file; int preset; int view; int page; bool immersive; float yaw; };
    const Shot shots[] = {
        { "01_superclub_dancefloor.png", 4, 1, 3, false, 0 },
        { "02_warehouse_front.png", 2, 0, 4, false, 0 },
        { "03_festival_crowd.png", 13, 1, 0, true, 0 },
        { "04_cathedral_nave.png", 11, 1, 1, false, 0 },
        { "05_forest_rig.png", 15, 1, 7, true, 0 },
        { "06_basement_club.png", 0, 1, 2, false, 0 },
        { "07_arena_upper_tier.png", 10, 3, 5, true, 0 },
        { "08_dj_booth.png", 18, 4, 6, false, 0 },
        { "09_beach_sunset.png", 17, 1, 8, true, 0 },
        { "10_railway_arches.png", 6, 1, 3, true, 0 },
        { "11_gig_hall_balcony.png", 8, 3, 1, true, 0 },
        { "12_smoking_area.png", 19, 7, 0, true, 0 },
    };
    double worstMs = 0;
    for (const auto& s : shots)
    {
        proc.setCurrentProgram (s.preset);
        setP (proc, "view", (float) s.view);
        setP (proc, "look_yaw", s.yaw);
        setP (proc, "quality", 2);
        proc.uiScale = 1.0f;
        for (int b = 0; b < 8; ++b) proc.processBlock (buf, midi);   // let the engine pick up the new venue
        proc.page = s.page;
        proc.immersive = s.immersive;
        std::unique_ptr<VenueVREditor> ed (dynamic_cast<VenueVREditor*> (proc.createEditor()));
        ed->setSize (VenueVRContent::W, VenueVRContent::H);
        auto& view = ed->getContent().getView();
        view.setAnimating (false);
        view.useForcedInput = true;
        // run the show for a few seconds with a drop in the middle so the effects are mid-flight
        double t = 0;
        for (int k = 0; k < 150; ++k)
        {
            t += 1.0 / 30.0;
            fakeMusic (view.overrideInput(), t);
            view.overrideInput().beats = (int) (t * 128 / 60);
            if (k == 75) view.overrideInput().drops = 1;
            view.advance (1.0 / 30.0);
        }
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        worstMs = std::max (worstMs, view.lastRenderMs());
        write (img, dir.getChildFile (s.file));
        std::printf ("%s (3D view rendered in %.1f ms)\n", s.file, view.lastRenderMs());
    }
    std::printf ("slowest 3D frame at High quality: %.1f ms\n", worstMs);

    // frame time at the default (Medium) quality in the normal window, busiest venues
    for (int preset : { 9, 13, 4 })
    {
        proc.setCurrentProgram (preset);
        setP (proc, "quality", 1);
        proc.immersive = false;
        std::unique_ptr<VenueVREditor> ed (dynamic_cast<VenueVREditor*> (proc.createEditor()));
        ed->setSize (VenueVRContent::W, VenueVRContent::H);
        auto& view = ed->getContent().getView();
        view.setAnimating (false);
        view.useForcedInput = true;
        double total = 0, t = 0;
        juce::Image img (juce::Image::RGB, view.getWidth(), view.getHeight(), true);
        for (int k = 0; k < 40; ++k)
        {
            t += 1.0 / 24.0;
            fakeMusic (view.overrideInput(), t);
            view.advance (1.0 / 24.0);
            juce::Graphics g (img);
            view.paintEntireComponent (g, false);
            if (k >= 10) total += view.lastRenderMs();
        }
        std::printf ("Medium quality, %s: %.1f ms per frame\n", vv::factoryPresets()[(size_t) preset].name.c_str(), total / 30.0);
    }
    return 0;
}
