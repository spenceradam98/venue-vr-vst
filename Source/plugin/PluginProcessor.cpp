#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

namespace
{
String formatValue (const vv::ParamDef& d, float v)
{
    const String unit (d.unit);
    if (unit == "dB") return (v > 0 ? "+" : "") + String (v, 1) + " dB";
    if (unit == "dBOff") return v <= vv::kCrowdOffDb + 0.5f ? String ("Off") : String (v, 1) + " dB";
    if (unit == "Hz") return String (v, v < 10.0f ? 1 : 0) + " Hz";
    if (unit == "x") return String (v, 2) + "x";
    if (unit == "deg") return String (roundToInt (v)) + String (CharPointer_UTF8 ("\xc2\xb0"));
    if (unit == "n") return String (roundToInt (v));
    if (unit == "%") return String (roundToInt (v * 100.0f)) + "%";
    return String (v, 2);
}
} // namespace

AudioProcessorValueTreeState::ParameterLayout VenueVRProcessor::createLayout()
{
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    const auto* defs = vv::paramDefs();
    for (int i = 0; i < vv::NumParams; ++i)
    {
        const auto& d = defs[i];
        const ParameterID pid { d.id, 1 };
        switch (d.kind)
        {
            case vv::Kind::Bool:
                p.push_back (std::make_unique<AudioParameterBool> (pid, d.name, d.def > 0.5f));
                break;
            case vv::Kind::Choice:
                p.push_back (std::make_unique<AudioParameterChoice> (pid, d.name, StringArray::fromTokens (d.choices, "|", ""), (int) d.def));
                break;
            case vv::Kind::Float:
            default:
            {
                NormalisableRange<float> range (d.min, d.max);
                if (String (d.unit) == "n") range.interval = 1.0f;
                if (d.centre > d.min && d.centre < d.max) range.setSkewForCentre (d.centre);
                const auto attrs = AudioParameterFloatAttributes()
                                       .withLabel (d.unit)
                                       .withStringFromValueFunction ([d] (float v, int) { return formatValue (d, v); });
                p.push_back (std::make_unique<AudioParameterFloat> (pid, d.name, range, d.def, attrs));
                break;
            }
        }
    }
    return { p.begin(), p.end() };
}

VenueVRProcessor::VenueVRProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", AudioChannelSet::stereo(), true)
                          .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "VenueVR", createLayout())
{
    const auto* defs = vv::paramDefs();
    for (int i = 0; i < vv::NumParams; ++i) raw[(size_t) i] = apvts.getRawParameterValue (defs[i].id);
    loadFactoryPreset (0);
    apvts.addParameterListener ("venue", this);
}

VenueVRProcessor::~VenueVRProcessor()
{
    cancelPendingUpdate();
    apvts.removeParameterListener ("venue", this);
}

AudioProcessorParameter* VenueVRProcessor::getBypassParameter() const { return apvts.getParameter ("bypass"); }

bool VenueVRProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet(), in = layouts.getMainInputChannelSet();
    const bool okOut = out == AudioChannelSet::mono() || out == AudioChannelSet::stereo();
    const bool okIn = in == AudioChannelSet::mono() || in == AudioChannelSet::stereo();
    return okOut && okIn;
}

void VenueVRProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    for (int i = 0; i < vv::NumParams; ++i) engine.setParam (i, raw[(size_t) i]->load());
    engine.prepare (sampleRate, jmax (32, samplesPerBlock));
    scratchL.assign ((size_t) jmax (1, samplesPerBlock), 0.0f);
    scratchR.assign ((size_t) jmax (1, samplesPerBlock), 0.0f);
    setLatencySamples (0);
}

void VenueVRProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int inCh = getTotalNumInputChannels(), outCh = getTotalNumOutputChannels();
    if (n == 0 || outCh == 0) return;
    if ((int) scratchL.size() < n) { scratchL.resize ((size_t) n); scratchR.resize ((size_t) n); }

    for (int i = 0; i < vv::NumParams; ++i) engine.setParam (i, raw[(size_t) i]->load());

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            hostPlaying.store (pos->getIsPlaying());
            if (auto bpm = pos->getBpm()) hostBpm.store (*bpm);
            if (auto ppq = pos->getPpqPosition()) hostPpq.store (*ppq);
        }

    const float* inL = inCh > 0 ? buffer.getReadPointer (0) : scratchL.data();
    const float* inR = inCh > 1 ? buffer.getReadPointer (1) : inL;
    if (inCh == 0) std::fill (scratchL.begin(), scratchL.begin() + n, 0.0f);

    engine.process (inL, inR, scratchL.data(), scratchR.data(), n);

    if (outCh == 1)
    {
        auto* o = buffer.getWritePointer (0);
        for (int i = 0; i < n; ++i) o[i] = 0.5f * (scratchL[(size_t) i] + scratchR[(size_t) i]);
    }
    else
    {
        buffer.copyFrom (0, 0, scratchL.data(), n);
        buffer.copyFrom (1, 0, scratchR.data(), n);
        for (int c = 2; c < outCh; ++c) buffer.clear (c, 0, n);
    }
}

// ---------------------------------------------------------------- venue house show
void VenueVRProcessor::parameterChanged (const String&, float) { triggerAsyncUpdate(); }

void VenueVRProcessor::handleAsyncUpdate()
{
    const int v = roundToInt (raw[vv::Venue]->load());
    if (v == venueSeen.load()) return;
    venueSeen.store (v);
    if (raw[vv::Follow]->load() > 0.5f) applyLook (vv::venue (v).houseLook);
}

void VenueVRProcessor::applyLook (int lookIndex)
{
    vv::ParamValues cur {};
    for (int i = 0; i < vv::NumParams; ++i) cur[(size_t) i] = raw[(size_t) i]->load();
    const auto v = vv::lookValues (lookIndex, cur);
    const auto* defs = vv::paramDefs();
    for (int i = 0; i < vv::NumParams; ++i)
        if (vv::isLightParam (i))
            if (auto* prm = apvts.getParameter (defs[i].id))
                prm->setValueNotifyingHost (prm->convertTo0to1 (v[(size_t) i]));
}

// ---------------------------------------------------------------- presets
int VenueVRProcessor::getNumPrograms() { return (int) vv::factoryPresets().size(); }

const String VenueVRProcessor::getProgramName (int index)
{
    const auto& ps = vv::factoryPresets();
    return isPositiveAndBelow (index, (int) ps.size()) ? String (ps[(size_t) index].name) : String();
}

void VenueVRProcessor::setCurrentProgram (int index) { loadFactoryPreset (index); }

void VenueVRProcessor::applyValues (const vv::ParamValues& v)
{
    venueSeen.store (roundToInt (v[vv::Venue]));   // a preset brings its own lights: don't swap them for the house show
    const auto* defs = vv::paramDefs();
    for (int i = 0; i < vv::NumParams; ++i)
    {
        if (i == vv::Bypass) continue;
        if (auto* prm = apvts.getParameter (defs[i].id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (v[(size_t) i]));
    }
}

void VenueVRProcessor::loadFactoryPreset (int index)
{
    const auto& ps = vv::factoryPresets();
    if (! isPositiveAndBelow (index, (int) ps.size())) return;
    currentProgram = index;
    presetName = ps[(size_t) index].name;
    applyValues (vv::presetValues (ps[(size_t) index]));
}

File VenueVRProcessor::userPresetFolder()
{
    return File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("Venue VR").getChildFile ("Presets");
}

Array<File> VenueVRProcessor::userPresets() const
{
    auto files = userPresetFolder().findChildFiles (File::findFiles, false, "*.vvrpreset");
    files.sort();
    return files;
}

bool VenueVRProcessor::saveUserPreset (const String& name)
{
    const auto clean = File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    XmlElement xml ("VenueVRPreset");
    xml.setAttribute ("name", name.trim());
    xml.setAttribute ("version", 1);
    const auto* defs = vv::paramDefs();
    for (int i = 0; i < vv::NumParams; ++i)
    {
        if (i == vv::Bypass) continue;
        auto* e = xml.createNewChildElement ("param");
        e->setAttribute ("id", defs[i].id);
        e->setAttribute ("value", (double) raw[(size_t) i]->load());
    }
    userPresetFolder().createDirectory();
    if (! xml.writeTo (userPresetFolder().getChildFile (clean + ".vvrpreset"))) return false;
    presetName = name.trim();
    currentProgram = -1;
    return true;
}

bool VenueVRProcessor::loadUserPreset (const File& f)
{
    auto xml = XmlDocument::parse (f);
    if (xml == nullptr || ! xml->hasTagName ("VenueVRPreset")) return false;
    vv::ParamValues v {};
    for (int i = 0; i < vv::NumParams; ++i) v[(size_t) i] = vv::paramDefs()[i].def;
    for (auto* e : xml->getChildWithTagNameIterator ("param"))
    {
        const int idx = vv::paramIndex (e->getStringAttribute ("id").toRawUTF8());
        if (idx >= 0) v[(size_t) idx] = (float) e->getDoubleAttribute ("value", v[(size_t) idx]);
    }
    applyValues (v);
    presetName = xml->getStringAttribute ("name", f.getFileNameWithoutExtension());
    currentProgram = -1;
    return true;
}

void VenueVRProcessor::stepPreset (int delta)
{
    const int nf = getNumPrograms();
    const auto users = userPresets();
    const int total = nf + users.size();
    int cur = currentProgram;
    if (cur < 0)
    {
        cur = nf;
        for (int i = 0; i < users.size(); ++i)
            if (users[i].getFileNameWithoutExtension() == File::createLegalFileName (presetName)) cur = nf + i;
    }
    const int next = ((cur + delta) % total + total) % total;
    if (next < nf) loadFactoryPreset (next);
    else loadUserPreset (users[next - nf]);
}

void VenueVRProcessor::setParamFromUi (int index, float value)
{
    if (auto* prm = apvts.getParameter (vv::paramDefs()[index].id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (value));
        prm->endChangeGesture();
    }
}

// ---------------------------------------------------------------- state
void VenueVRProcessor::getStateInformation (MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    state.setProperty ("presetName", presetName, nullptr);
    state.setProperty ("uiScale", uiScale, nullptr);
    state.setProperty ("page", page, nullptr);
    state.setProperty ("immersive", immersive, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void VenueVRProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = ValueTree::fromXml (*xml);
            currentProgram = tree.getProperty ("program", 0);
            presetName = tree.getProperty ("presetName", presetName).toString();
            uiScale = (float) (double) tree.getProperty ("uiScale", 0.85);
            page = tree.getProperty ("page", 0);
            immersive = tree.getProperty ("immersive", false);
            // the saved session has its own lights
            venueSeen.store (roundToInt ((float) (double) tree.getChildWithProperty ("id", "venue").getProperty ("value", 0)));
            apvts.replaceState (tree);
            venueSeen.store (roundToInt (raw[vv::Venue]->load()));
            cancelPendingUpdate();
        }
}

AudioProcessorEditor* VenueVRProcessor::createEditor() { return new VenueVREditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VenueVRProcessor(); }
