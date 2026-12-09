#include "PluginEditor.h"

using namespace juce;

namespace
{
const Colour kBg (10, 9, 16), kPanel (20, 18, 30), kLine (48, 42, 70), kText (226, 222, 240), kDim (140, 132, 170);
const Colour kPink (255, 50, 160), kCyan (40, 220, 255), kLime (170, 255, 60);

const char* kPageNames[VenueVRContent::kPages] = { "SOUND", "ROOM & PA", "CROWD", "LIGHTS", "LASERS", "MOVING HEADS", "STROBES & DROPS", "ATMOSPHERE", "CAMERA" };

int pageForGroup (vv::Group g)
{
    switch (g)
    {
        case vv::Group::Venue: return 0;
        case vv::Group::Room: return 1;
        case vv::Group::Crowd: return 2;
        case vv::Group::Lights: return 3;
        case vv::Group::Lasers: return 4;
        case vv::Group::Beams: return 5;
        case vv::Group::Strobe: return 6;
        case vv::Group::Atmos: return 7;
        case vv::Group::Camera: default: return 8;
    }
}
} // namespace

// ---------------------------------------------------------------- look and feel
VenueLookAndFeel::VenueLookAndFeel()
{
    setColour (Slider::textBoxTextColourId, kText);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour (ComboBox::backgroundColourId, kPanel);
    setColour (ComboBox::textColourId, kText);
    setColour (ComboBox::outlineColourId, kLine);
    setColour (ComboBox::arrowColourId, kCyan);
    setColour (PopupMenu::backgroundColourId, Colour (16, 14, 26));
    setColour (PopupMenu::textColourId, kText);
    setColour (PopupMenu::highlightedBackgroundColourId, kPink.withAlpha (0.35f));
    setColour (TextButton::buttonColourId, kPanel);
    setColour (TextButton::buttonOnColourId, kPink.withAlpha (0.8f));
    setColour (TextButton::textColourOffId, kText);
    setColour (TextButton::textColourOnId, Colours::white);
    setColour (ToggleButton::textColourId, kText);
    setColour (Label::textColourId, kText);
    setColour (AlertWindow::backgroundColourId, Colour (18, 16, 28));
    setColour (AlertWindow::textColourId, kText);
    setColour (TextEditor::backgroundColourId, kPanel);
    setColour (TextEditor::textColourId, kText);
    setColour (TooltipWindow::backgroundColourId, Colour (24, 22, 36));
    setColour (TooltipWindow::textColourId, kText);
}

void VenueLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float start, float end, Slider& s)
{
    const auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
    const float r = jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float ang = start + pos * (end - start);
    Path track;
    track.addCentredArc (c.x, c.y, r, r, 0, start, end, true);
    g.setColour (kLine);
    g.strokePath (track, PathStrokeType (4.0f, PathStrokeType::curved, PathStrokeType::rounded));
    Path val;
    val.addCentredArc (c.x, c.y, r, r, 0, start, ang, true);
    const bool lights = s.getProperties()["lights"];
    g.setGradientFill (ColourGradient (lights ? kLime : kCyan, c.x - r, c.y + r, kPink, c.x + r, c.y - r, false));
    g.strokePath (val, PathStrokeType (4.0f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (Colour (28, 26, 40));
    g.fillEllipse (c.x - r * 0.68f, c.y - r * 0.68f, r * 1.36f, r * 1.36f);
    g.setColour (Colours::white.withAlpha (0.85f));
    g.drawLine (c.x + std::sin (ang) * r * 0.2f, c.y - std::cos (ang) * r * 0.2f, c.x + std::sin (ang) * r * 0.62f, c.y - std::cos (ang) * r * 0.62f, 2.2f);
}

void VenueLookAndFeel::drawToggleButton (Graphics& g, ToggleButton& b, bool hi, bool)
{
    const auto r = b.getLocalBounds().toFloat().reduced (2.0f);
    const bool on = b.getToggleState();
    const auto pill = r.withWidth (jmin (40.0f, r.getHeight() * 1.8f)).withSizeKeepingCentre (jmin (40.0f, r.getHeight() * 1.8f), jmin (20.0f, r.getHeight()));
    g.setColour (on ? kPink.withAlpha (hi ? 1.0f : 0.85f) : kLine);
    g.fillRoundedRectangle (pill, pill.getHeight() * 0.5f);
    const float d = pill.getHeight() - 4;
    g.setColour (Colours::white);
    g.fillEllipse (on ? pill.getRight() - d - 2 : pill.getX() + 2, pill.getY() + 2, d, d);
    g.setColour (kText);
    g.setFont (FontOptions (12.5f, Font::bold));
    g.drawText (b.getButtonText(), r.withTrimmedLeft (pill.getWidth() + 6), Justification::centredLeft);
}

void VenueLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool hi, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    g.setColour (on ? kPink.withAlpha (0.75f) : (down ? kLine.brighter (0.2f) : (hi ? kLine : kPanel)));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (on ? kPink : kLine);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
}

void VenueLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& box)
{
    const auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (1.0f);
    g.setColour (kPanel);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (box.hasKeyboardFocus (true) ? kCyan : kLine);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
    Path arrow;
    const float ax = (float) w - 16, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 5, ay - 3, ax + 5, ay - 3, ax, ay + 4);
    g.setColour (kCyan);
    g.fillPath (arrow);
}

Font VenueLookAndFeel::getComboBoxFont (ComboBox&) { return FontOptions (14.0f); }
Font VenueLookAndFeel::getTextButtonFont (TextButton&, int h) { return FontOptions (jmin (13.0f, h * 0.5f), Font::bold); }

// ---------------------------------------------------------------- content
Component* VenueVRContent::Control::comp() const
{
    if (slider) return slider.get();
    if (combo) return combo.get();
    return toggle.get();
}

VenueVRContent::VenueVRContent (VenueVRProcessor& p) : proc (p), view (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (view);
    view.onDoubleClick = [this] { setImmersive (! immersive); };

    for (int i = 0; i < vv::kNumVenues; ++i) venueBox.addItem (vv::venue (i).name, i + 1);
    venueAttach = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "venue", venueBox);
    venueBox.setTooltip ("Venue");
    addAndMakeVisible (venueBox);

    for (int i = 0; i < vv::kNumViews; ++i)
    {
        auto& b = viewButtons[i];
        b.setClickingTogglesState (false);
        b.onClick = [this, i] { proc.setParamFromUi (vv::View, (float) i); };
        b.setTooltip ("Viewpoint: where you stand. It changes what you hear as well as what you see.");
        addAndMakeVisible (b);
    }

    for (int i = 0; i < kPages; ++i)
    {
        tabs[i].setButtonText (kPageNames[i]);
        tabs[i].onClick = [this, i] { showPage (i); };
        addAndMakeVisible (tabs[i]);
    }

    presetButton.onClick = [this] { showPresetMenu(); };
    prevButton.onClick = [this] { proc.stepPreset (-1); };
    nextButton.onClick = [this] { proc.stepPreset (1); };
    saveButton.onClick = [this] { savePresetDialog(); };
    presetButton.setTooltip ("Browse presets");
    saveButton.setTooltip ("Save the current settings as a user preset");
    fullButton.onClick = [this] { setImmersive (! immersive); };
    fullButton.setTooltip ("Hide the controls and fill the window with the venue (or double-click the view)");
    bypassAttach = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "bypass", bypassButton);
    matchAttach = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "level_match", matchButton);
    bypassButton.setTooltip ("Hear your mix without the venue (smooth crossfade)");
    matchButton.setTooltip ("Keep the venue as loud as your dry mix, so you compare the room and not the level");
    for (auto* c : std::initializer_list<Component*> { &presetButton, &prevButton, &nextButton, &saveButton, &fullButton, &bypassButton, &matchButton })
        addAndMakeVisible (*c);

    lookBox.setTextWhenNothingSelected ("Load a look...");
    for (int i = 0; i < (int) vv::looks().size(); ++i) lookBox.addItem (vv::looks()[(size_t) i].name, i + 1);
    lookBox.onChange = [this]
    {
        const int id = lookBox.getSelectedId();
        if (id > 0) proc.applyLook (id - 1);
        lookBox.setSelectedId (0, dontSendNotification);
    };
    lookBox.setTooltip ("Load a ready-made light show into all the light settings");
    addChildComponent (lookBox);

    strobeWarning.setText ("Strobes and blinders flash. Switch Strobes off if flashing lights affect you.", dontSendNotification);
    strobeWarning.setFont (FontOptions (12.0f, Font::italic));
    strobeWarning.setColour (Label::textColourId, Colour (255, 200, 90));
    addChildComponent (strobeWarning);

    buildControls();
    page = jlimit (0, kPages - 1, proc.page);
    immersive = proc.immersive;
    setSize (W, H);
    showPage (page);
    setImmersive (immersive);
    timerCallback();
    startTimerHz (20);
}

VenueVRContent::~VenueVRContent()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void VenueVRContent::buildControls()
{
    const auto* defs = vv::paramDefs();
    for (int i = 0; i < vv::NumParams; ++i)
    {
        if (i == vv::Venue || i == vv::View || i == vv::Bypass || i == vv::LevelMatch) continue;   // in the header
        const auto& d = defs[i];
        auto c = std::make_unique<Control>();
        c->param = i;
        c->page = pageForGroup (d.group);
        switch (d.kind)
        {
            case vv::Kind::Float:
                c->slider = std::make_unique<Slider> (Slider::RotaryHorizontalVerticalDrag, Slider::TextBoxBelow);
                c->slider->setTextBoxStyle (Slider::TextBoxBelow, false, 86, 16);
                c->slider->setName (d.name);
                c->slider->getProperties().set ("lights", c->page >= 3 && c->page <= 7);
                c->sAttach = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, d.id, *c->slider);
                c->slider->setDoubleClickReturnValue (true, d.def);
                break;
            case vv::Kind::Choice:
                c->combo = std::make_unique<ComboBox> (d.name);
                c->combo->addItemList (StringArray::fromTokens (d.choices, "|", ""), 1);
                c->cAttach = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, d.id, *c->combo);
                break;
            case vv::Kind::Bool:
            default:
                c->toggle = std::make_unique<ToggleButton> (String (d.name).toUpperCase());
                c->bAttach = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, d.id, *c->toggle);
                break;
        }
        addChildComponent (c->comp());
        controls.push_back (std::move (c));
    }
}

void VenueVRContent::resized()
{
    // header row 1: brand, presets, switches; row 2: venue + viewpoints
    prevButton.setBounds (250, 10, 28, 28);
    presetButton.setBounds (282, 10, 300, 28);
    nextButton.setBounds (586, 10, 28, 28);
    saveButton.setBounds (618, 10, 60, 28);
    bypassButton.setBounds (700, 10, 110, 28);
    matchButton.setBounds (814, 10, 140, 28);
    fullButton.setBounds (962, 10, 100, 28);
    meterArea = { 1074, 8, 196, 32 };
    venueBox.setBounds (12, 50, 220, 30);
    const int vx = 240, vw = (W - vx - 12) / vv::kNumViews;
    for (int i = 0; i < vv::kNumViews; ++i) viewButtons[i].setBounds (vx + i * vw, 50, vw - 4, 30);

    const int top = 88;
    if (immersive)
    {
        viewArea = { 0, top, W, H - top };
        tabArea = {};
        panelArea = {};
    }
    else
    {
        viewArea = { 0, top, W, 480 };
        tabArea = { 0, viewArea.getBottom(), W, 32 };
        panelArea = { 0, tabArea.getBottom(), W, H - tabArea.getBottom() };
    }
    view.setBounds (viewArea);
    const int tw = W / kPages;
    for (int i = 0; i < kPages; ++i)
    {
        tabs[i].setVisible (! immersive);
        tabs[i].setBounds (tabArea.getX() + i * tw + 2, tabArea.getY() + 3, tw - 4, tabArea.getHeight() - 5);
    }
    layoutPage();
}

void VenueVRContent::layoutPage()
{
    for (auto& c : controls) c->comp()->setVisible (false);
    lookBox.setVisible (false);
    strobeWarning.setVisible (false);
    if (immersive) return;
    auto area = panelArea.reduced (14, 10);
    int x = area.getX(), y = area.getY() + 18;
    const int rowH = 104;
    auto place = [&] (Component& comp, int w, int h, int yOff)
    {
        if (x + w > area.getRight()) { x = area.getX(); y += rowH; }
        comp.setBounds (x, y + yOff, w, h);
        comp.setVisible (true);
        x += w + 10;
    };
    if (page == 3)
    {
        place (lookBox, 190, 30, 30);
    }
    // toggles first, then choices, then knobs: it reads well left to right
    for (int pass = 0; pass < 3; ++pass)
        for (auto& c : controls)
        {
            if (c->page != page) continue;
            if (pass == 0 && c->toggle) place (*c->toggle, 170, 28, 30);
            if (pass == 1 && c->combo) place (*c->combo, 170, 30, 30);
            if (pass == 2 && c->slider) place (*c->slider, 92, 88, 0);
            c->cell = c->comp()->getBounds();
        }
    if (page == 6)
    {
        strobeWarning.setBounds (area.getX(), panelArea.getBottom() - 26, 700, 20);
        strobeWarning.setVisible (true);
    }
    repaint();
}

void VenueVRContent::showPage (int p)
{
    page = jlimit (0, kPages - 1, p);
    proc.page = page;
    for (int i = 0; i < kPages; ++i) tabs[i].setToggleState (i == page, dontSendNotification);
    layoutPage();
}

void VenueVRContent::setImmersive (bool on)
{
    immersive = on;
    proc.immersive = on;
    fullButton.setToggleState (on, dontSendNotification);
    fullButton.setButtonText (on ? "SHOW CONTROLS" : "FULL VIEW");
    resized();
    repaint();
}

void VenueVRContent::paint (Graphics& g)
{
    g.fillAll (kBg);
    // brand
    g.setGradientFill (ColourGradient (kPink, 14, 0, kCyan, 220, 0, false));
    g.setFont (FontOptions (30.0f, Font::bold));
    g.drawText ("VENUE VR", 14, 6, 230, 36, Justification::left);
    g.setColour (kLine);
    g.drawHorizontalLine (44, 0, (float) W);
    g.drawHorizontalLine (86, 0, (float) W);
    drawMeter (g, meterArea.withHeight (14).toFloat(), inDb, "IN");
    drawMeter (g, meterArea.withTrimmedTop (18).toFloat(), outDb, "OUT");
    if (! immersive)
    {
        g.setColour (kPanel);
        g.fillRect (panelArea);
        g.setColour (kLine);
        g.drawRect (panelArea);
        // labels over the controls
        g.setFont (FontOptions (11.0f, Font::bold));
        for (auto& c : controls)
        {
            if (c->page != page || ! c->comp()->isVisible()) continue;
            const auto b = c->comp()->getBounds();
            if (c->slider) { g.setColour (kDim); g.drawText (String (vv::paramDefs()[c->param].name).toUpperCase(), b.getX() - 9, b.getY() - 16, b.getWidth() + 18, 14, Justification::centred); }
            if (c->combo) { g.setColour (kDim); g.drawText (String (vv::paramDefs()[c->param].name).toUpperCase(), b.getX(), b.getY() - 18, b.getWidth(), 14, Justification::left); }
        }
        if (page == 3 && lookBox.isVisible())
        {
            g.setColour (kLime);
            g.drawText ("LIGHT SHOW LOOKS", lookBox.getX(), lookBox.getY() - 18, lookBox.getWidth(), 14, Justification::left);
        }
        if (page == 0)
        {
            const auto& ac = proc.getEngine().acoustics();
            g.setColour (kDim);
            g.setFont (FontOptions (13.0f));
            auto r = Rectangle<int> (panelArea.getRight() - 470, panelArea.getY() + 20, 450, 18);
            auto line = [&] (const String& s) { g.drawText (s, r, Justification::left); r.translate (0, 19); };
            g.setColour (kCyan);
            line ("WHAT YOU'RE HEARING");
            g.setColour (kText);
            line ("Decay " + String (ac.rtMid, 2) + " s (lows " + String (ac.rtLow, 1) + " s, highs " + String (ac.rtHigh, 1) + " s)");
            line (String (roundToInt (ac.distance)) + " m from the nearest stack, " + String ((int) ac.taps.size()) + " early reflections");
            line ("Air absorption " + String (ac.airShelfDb, 1) + " dB at 6 kHz, bass build-up " + String (ac.bassDb, 1) + " dB at " + String (roundToInt (ac.bassHz)) + " Hz");
            line ("Level Match " + String (proc.getEngine().matchGainDb.load(), 1) + " dB, limiter " + String (proc.getEngine().limiterDb.load(), 1) + " dB");
            if (ac.occlusionLpHz > 0) line ("Through a wall: everything above " + String (roundToInt (ac.occlusionLpHz)) + " Hz is lost");
        }
    }
}

void VenueVRContent::drawMeter (Graphics& g, Rectangle<float> r, float db, const String& label)
{
    g.setColour (kDim);
    g.setFont (FontOptions (10.0f, Font::bold));
    g.drawText (label, r.removeFromLeft (28), Justification::centredLeft);
    g.setColour (kPanel);
    g.fillRoundedRectangle (r, 3.0f);
    const float fr = jlimit (0.0f, 1.0f, (db + 48.0f) / 48.0f);
    g.setGradientFill (ColourGradient (kCyan, r.getX(), 0, db > -1.0f ? Colours::red : kPink, r.getRight(), 0, false));
    g.fillRoundedRectangle (r.withWidth (r.getWidth() * fr), 3.0f);
}

void VenueVRContent::timerCallback()
{
    auto& e = proc.getEngine();
    const float in = e.inPeak.exchange (0.0f), out = e.outPeak.exchange (0.0f);
    inDb = jmax ((float) vv::gainToDb (in, -60), inDb - 1.5f);
    outDb = jmax ((float) vv::gainToDb (out, -60), outDb - 1.5f);

    const int venue = roundToInt (proc.param (vv::Venue)), v = roundToInt (proc.param (vv::View));
    if (venue != shownVenue)
    {
        shownVenue = venue;
        for (int i = 0; i < vv::kNumViews; ++i) viewButtons[i].setButtonText (vv::venue (venue).viewNames[i]);
    }
    if (v != shownView)
    {
        shownView = v;
        for (int i = 0; i < vv::kNumViews; ++i) viewButtons[i].setToggleState (i == v, dontSendNotification);
    }
    if (proc.getPresetName() != shownPreset)
    {
        shownPreset = proc.getPresetName();
        presetButton.setButtonText (shownPreset.isEmpty() ? String ("(no preset)") : shownPreset);
    }
    repaint (meterArea);
    if (page == 0 && ! immersive) repaint (panelArea);
}

void VenueVRContent::showPresetMenu()
{
    PopupMenu menu;
    const auto& ps = vv::factoryPresets();
    for (const auto& bank : vv::presetBanks())
    {
        PopupMenu sub;
        for (int i = 0; i < (int) ps.size(); ++i)
            if (ps[(size_t) i].bank == bank) sub.addItem (i + 1, ps[(size_t) i].name, true, proc.getCurrentProgram() == i && proc.getPresetName() == String (ps[(size_t) i].name));
        menu.addSubMenu (bank, sub);
    }
    const auto users = proc.userPresets();
    PopupMenu user;
    for (int i = 0; i < users.size(); ++i) user.addItem (1000 + i, users[i].getFileNameWithoutExtension());
    if (users.isEmpty()) user.addItem (-1, "(none saved yet)", false);
    menu.addSubMenu ("User", user);
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (&presetButton).withParentComponent (this),
                        [this, users] (int r)
                        {
                            if (r >= 1000) proc.loadUserPreset (users[r - 1000]);
                            else if (r > 0) proc.loadFactoryPreset (r - 1);
                        });
}

void VenueVRContent::savePresetDialog()
{
    saveWindow = std::make_unique<AlertWindow> ("Save preset", "Name for this preset:", MessageBoxIconType::NoIcon, this);
    saveWindow->setLookAndFeel (&lnf);
    saveWindow->addTextEditor ("name", proc.getPresetName());
    saveWindow->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
    saveWindow->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    saveWindow->enterModalState (true, ModalCallbackFunction::create ([this] (int result)
    {
        if (result == 1 && saveWindow != nullptr) proc.saveUserPreset (saveWindow->getTextEditorContents ("name"));
        saveWindow.reset();
    }), false);
}

// ---------------------------------------------------------------- editor
VenueVREditor::VenueVREditor (VenueVRProcessor& p) : AudioProcessorEditor (p), proc (p), content (p)
{
    addAndMakeVisible (content);
    const double ratio = (double) VenueVRContent::W / VenueVRContent::H;
    setResizable (true, true);
    setResizeLimits ((int) (VenueVRContent::W * 0.5), (int) (VenueVRContent::H * 0.5), VenueVRContent::W * 2, VenueVRContent::H * 2);
    getConstrainer()->setFixedAspectRatio (ratio);
    const float s = jlimit (0.5f, 2.0f, proc.uiScale);
    setSize (roundToInt (VenueVRContent::W * s), roundToInt (VenueVRContent::H * s));
}

void VenueVREditor::resized()
{
    const float s = jmin ((float) getWidth() / (float) VenueVRContent::W, (float) getHeight() / (float) VenueVRContent::H);
    content.setTransform (AffineTransform::scale (s).translated ((getWidth() - VenueVRContent::W * s) * 0.5f, 0.0f));
    content.setBounds (0, 0, VenueVRContent::W, VenueVRContent::H);
    proc.uiScale = s;
}
