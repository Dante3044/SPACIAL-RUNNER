#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace sr;

// ===================== Modelo =====================
static juce::String arrayToString(const std::array<float, drawSize>& a)
{
    juce::StringArray s;
    for (float v : a) s.add(juce::String(v, 4));
    return s.joinIntoString(" ");
}
static void stringToArray(const juce::String& text, std::array<float, drawSize>& a)
{
    const auto t = juce::StringArray::fromTokens(text, " ", "");
    if (t.size() != drawSize) return;
    for (int i = 0; i < drawSize; ++i) a[(size_t) i] = juce::jlimit(-1.f, 1.f, t[i].getFloatValue());
}

void Model::reset()
{
    for (auto& d : draw)
        for (int i = 0; i < drawSize; ++i)
        {
            const float p = (float) i / drawSize;
            d[(size_t) i] = 0.8f * std::sin(2.f * pi * p) + 0.2f * std::sin(6.f * pi * p);
        }
    for (int w = 0; w < 2; ++w)
        for (int i = 0; i < drawSize; ++i)
        {
            const float x = (float) i / (drawSize - 1) * 2.f - 1.f;
            shaper[(size_t) w][(size_t) i] = w == 0 ? std::tanh(2.f * x) : std::sin(x * pi * 1.5f);
        }
    for (auto& c : lfo) c = defaultCurve();
    for (auto& s : samplePath) s.clear();
    presetName = PresetManager::initName;
    presetPath.clear();
}

juce::ValueTree Model::toTree() const
{
    juce::ValueTree t("DATA");
    for (int i = 0; i < numOsc; ++i)
    {
        t.setProperty("draw" + juce::String(i), arrayToString(draw[(size_t) i]), nullptr);
        t.setProperty("sampleFilePath" + juce::String(i), samplePath[(size_t) i], nullptr);
        t.setProperty("lfo" + juce::String(i), curveToString(lfo[(size_t) i]), nullptr);
    }
    for (int i = 0; i < 2; ++i) t.setProperty("shaper" + juce::String(i), arrayToString(shaper[(size_t) i]), nullptr);
    t.setProperty("presetName", presetName, nullptr);
    t.setProperty("presetPath", presetPath, nullptr);
    return t;
}

void Model::fromTree(const juce::ValueTree& t)
{
    reset();
    if (! t.isValid()) return;
    for (int i = 0; i < numOsc; ++i)
    {
        stringToArray(t["draw" + juce::String(i)].toString(), draw[(size_t) i]);
        samplePath[(size_t) i] = t["sampleFilePath" + juce::String(i)].toString();
        lfo[(size_t) i] = curveFromString(t["lfo" + juce::String(i)].toString());
    }
    for (int i = 0; i < 2; ++i) stringToArray(t["shaper" + juce::String(i)].toString(), shaper[(size_t) i]);
    presetName = t.getProperty("presetName", PresetManager::initName).toString();
    presetPath = t["presetPath"].toString();
}

// ===================== Parametros =====================
juce::AudioProcessorValueTreeState::ParameterLayout SpacialRunnerProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    using ID = juce::ParameterID;

    auto flt = [&layout](const juce::String& id, float def, float lo = 0.f, float hi = 1.f)
    {
        layout.add(std::make_unique<juce::AudioParameterFloat>(ID { id, 1 }, id, juce::NormalisableRange<float>(lo, hi), def,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) { return juce::String(v, 2); })));
    };
    auto integer = [&layout](const juce::String& id, int lo, int hi, int def, bool automatable = true)
    {
        layout.add(std::make_unique<juce::AudioParameterInt>(ID { id, 1 }, id, lo, hi, def,
            juce::AudioParameterIntAttributes().withAutomatable(automatable)));
    };
    auto boolean = [&layout](const juce::String& id, bool def)
    {
        layout.add(std::make_unique<juce::AudioParameterBool>(ID { id, 1 }, id, def));
    };
    auto choice = [&layout](const juce::String& id, const juce::StringArray& items, int def)
    {
        layout.add(std::make_unique<juce::AudioParameterChoice>(ID { id, 1 }, id, items, def));
    };

    const int waves[] { wBasic, wDigital, wNebula }, warps[] { 1, 3, 6 }, unis[] { 3, 5, 2 };
    for (int i = 0; i < numOsc; ++i)
    {
        boolean(oscId(i, "on"), true);
        choice(oscId(i, "wave"), waveNames(), waves[i]);
        choice(oscId(i, "warp"), warpNames(), warps[i]);
        integer(oscId(i, "oct"), -4, 4, i == 2 ? 1 : 0);
        integer(oscId(i, "semi"), -12, 12, 0);
        integer(oscId(i, "unison"), 1, maxUnison, unis[i]);
        flt(oscId(i, "phase"), 0.f);
        const float defs[] { i == 0 ? .7f : .4f, .5f, i == 0 ? 0.f : .3f, i == 0 ? 0.f : .15f, .5f, .3f, .7f, i == 0 ? 0.f : 1.f };
        for (int k = 0; k < numOscKnobs; ++k) flt(oscId(i, oscKnobId(k)), defs[k]);
    }
    boolean("sub_on", false);
    choice("sub_wave", { "Sine", "Triangle", "Saw", "Square" }, 0);
    integer("sub_oct", -3, 1, -1);
    flt("sub_pan", .5f);
    flt("sub_level", .6f);

    boolean("flt_on", true);
    choice("flt_type", filterNames(), 3);
    const float fdefs[] { .75f, .2f, .1f, .3f, .5f, 1.f };
    for (int k = 0; k < numFltKnobs; ++k) flt(fltKnobId(k), fdefs[k]);

    for (int i = 0; i < numEnv; ++i)
    {
        flt(envId(i, "a"), .1f); flt(envId(i, "h"), 0.f); flt(envId(i, "d"), .4f);
        flt(envId(i, "s"), .7f); flt(envId(i, "r"), .35f);
        flt(envId(i, "ac"), 0.f, -1.f, 1.f); flt(envId(i, "dc"), -.5f, -1.f, 1.f); flt(envId(i, "rc"), -.5f, -1.f, 1.f);
    }
    for (int i = 0; i < numLfo; ++i)
    {
        flt(lfoId(i, "rate"), .5f); flt(lfoId(i, "smooth"), 0.f);
        boolean(lfoId(i, "sync"), true);
        choice(lfoId(i, "div"), divNames(), i == 0 ? 4 : 6);
        choice(lfoId(i, "mode"), { "Free", "Trig", "Env" }, 1);
    }
    const int initFx[] { fxDist, fxFilter, fxFlanger, fxDelay, fxReverb };
    for (int i = 0; i < numSlots; ++i)
    {
        const int type = i < 5 ? initFx[i] : fxEmpty;
        integer(fxId(i, "type"), 0, numFxTypes - 1, type, false);
        boolean(fxId(i, "on"), i != 2); // flanger apagado en el Init
        integer(fxId(i, "mode"), 0, 127, i == 1 ? 3 : 0, false);
        const auto d = fxDefaults(type);
        for (int k = 0; k < numFxKnobs; ++k) flt(fxId(i, "p" + juce::String(k + 1)), d[(size_t) k]);
    }
    for (int i = 0; i < numRoutes; ++i)
    {
        choice(modId(i, "src"), sourceNames(), i == 0 ? sEnv2 : 0);
        integer(modId(i, "dst"), 0, numDests - 1, i == 0 ? destFilter + fCut : 0, false);
        flt(modId(i, "amt"), i == 0 ? .15f : 0.f, -1.f, 1.f);
    }
    boolean("mono", false);
    boolean("legato", false);
    flt("glide", 0.f);
    integer("voices", 1, maxVoices, 16);
    integer("bend", 0, 24, 2);
    flt("pitch", 0.f, -24.f, 24.f);
    flt("master", .6f);
    return layout;
}

// ===================== Processor =====================
SpacialRunnerProcessor::SpacialRunnerProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "SPACIALRUNNER", createLayout())
{
    refs.bind(apvts);
    model.reset();
    master.factory = std::make_shared<FactoryTables>();
    publishData();
    syncChain(true);
    startTimerHz(30);
}

SpacialRunnerProcessor::~SpacialRunnerProcessor() { stopTimer(); }

void SpacialRunnerProcessor::prepareToPlay(double sampleRate, int)
{
    currentRate = sampleRate;
    engine.prepare(sampleRate);
    syncChain(true);
}

bool SpacialRunnerProcessor::isBusesLayoutSupported(const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void SpacialRunnerProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const auto startTicks = juce::Time::getHighResolutionTicks();
    buffer.clear();
    const int total = buffer.getNumSamples();
    if (total == 0 || buffer.getNumChannels() < 2) return;

    double bpm = 120.0;
    if (auto* head = getPlayHead())
        if (auto pos = head->getPosition())
            if (auto t = pos->getBpm()) bpm = *t;

    auto* data = dataSwap.acquire();
    auto* chain = chainSwap.acquire();
    if (data == nullptr) return;
    engine.update(refs, bpm);

    const int ready = uiFifo.getNumReady();
    {
        const auto scope = uiFifo.read(ready);
        scope.forEach([this](int i) { engine.midi(uiEvents[(size_t) i].data(), 3); });
    }

    auto* left = buffer.getWritePointer(0);
    auto* right = buffer.getWritePointer(1);
    auto event = midi.cbegin();
    int pos = 0;
    while (pos < total)
    {
        while (event != midi.cend() && (*event).samplePosition <= pos)
        {
            const auto m = *event;
            engine.midi(m.data, m.numBytes);
            if (m.numBytes >= 2)
            {
                const int status = m.data[0] & 0xf0;
                if (status == 0x90 || status == 0x80)
                    heldNotes[(size_t) (m.data[1] & 127)].store(status == 0x90 && m.numBytes > 2 && m.data[2] > 0);
            }
            ++event;
        }
        int len = juce::jmin(ctrlBlock, total - pos);
        if (event != midi.cend()) len = juce::jlimit(1, len, (*event).samplePosition - pos);
        engine.update(refs, bpm);
        engine.render(left + pos, right + pos, len, *data, chain, refs);
        pos += len;
    }

    const double used = juce::Time::highResolutionTicksToSeconds(juce::Time::getHighResolutionTicks() - startTicks);
    const float load = (float) (used * currentRate / total);
    cpuLoad.store(cpuLoad.load() * 0.95f + load * 0.05f);
}

void SpacialRunnerProcessor::timerCallback()
{
    syncChain(false);
    dataSwap.collect();
    chainSwap.collect();
}

// Construye la cadena de efectos fuera del hilo de audio
void SpacialRunnerProcessor::syncChain(bool forceNew)
{
    const juce::ScopedLock sl(modelLock);
    std::array<int, numSlots> types {};
    for (int i = 0; i < numSlots; ++i) types[(size_t) i] = juce::roundToInt(refs.fx[i].type->load());
    if (! forceNew && types == publishedTypes) return;

    auto chain = std::make_unique<FxChain>();
    for (int i = 0; i < numSlots; ++i)
    {
        auto& unit = units[(size_t) i];
        const int type = types[(size_t) i];
        if (type == fxEmpty) { unit.reset(); continue; }
        if (forceNew || unit == nullptr || unit->type != type) unit = createFx(type, currentRate);
        if (unit != nullptr) chain->items.push_back({ i, unit });
    }
    publishedTypes = types;
    chainSwap.publish(std::move(chain));
}

void SpacialRunnerProcessor::publishData()
{
    const juce::ScopedLock sl(modelLock);
    for (int i = 0; i < numOsc; ++i)
    {
        std::vector<std::vector<float>> frame(1, std::vector<float>((size_t) Wavetable::size));
        for (int n = 0; n < Wavetable::size; ++n)
        {
            const float x = (float) n * drawSize / Wavetable::size;
            const int a = (int) x;
            const float va = model.draw[(size_t) i][(size_t) a], vb = model.draw[(size_t) i][(size_t) ((a + 1) % drawSize)];
            frame[0][(size_t) n] = va + (vb - va) * (x - (float) a);
        }
        master.draw[(size_t) i] = Wavetable::build(frame);
        for (int n = 0; n <= curveSize; ++n)
            master.lfo[(size_t) i][(size_t) n] = curveValue(model.lfo[(size_t) i], (float) n / curveSize);
    }
    for (int w = 0; w < 2; ++w)
        for (int n = 0; n <= curveSize; ++n)
            master.shaper[(size_t) w][(size_t) n] = model.shaper[(size_t) w][(size_t) juce::jmin(n, drawSize - 1)] * 0.5f + 0.5f;

    uiData = std::make_shared<const SynthData>(master);
    dataSwap.publish(std::make_unique<SynthData>(master));
}

void SpacialRunnerProcessor::reloadSample(int osc)
{
    master.sample[(size_t) osc].reset();
    master.sampleWt[(size_t) osc].reset();
    const auto path = model.samplePath[(size_t) osc];
    if (path.isEmpty()) return;

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    const juce::File file(path);
    std::unique_ptr<juce::AudioFormatReader> reader(file.existsAsFile() ? formats.createReaderFor(file) : nullptr);
    if (reader == nullptr || reader->lengthInSamples < 2)
    {
        warning = "Sample no encontrado o ilegible (OSC " + juce::String(osc + 1) + "): " + path;
        return;
    }
    auto s = std::make_shared<Sample>();
    s->rate = reader->sampleRate;
    s->length = (int) juce::jmin<juce::int64>(reader->lengthInSamples, (juce::int64) (reader->sampleRate * 30.0));
    s->audio.setSize(2, s->length + 1);
    s->audio.clear();
    reader->read(&s->audio, 0, s->length, 0, true, true);
    for (int c = 0; c < 2; ++c) s->audio.setSample(c, s->length, s->audio.getSample(c, 0));
    master.sampleWt[(size_t) osc] = tableFromSample(*s);
    master.sample[(size_t) osc] = s;
}

bool SpacialRunnerProcessor::loadSample(int osc, const juce::File& file)
{
    const juce::ScopedLock sl(modelLock);
    model.samplePath[(size_t) osc] = file.getFullPathName();
    reloadSample(osc);
    publishData();
    if (master.sample[(size_t) osc] == nullptr) return false;
    const int wave = juce::roundToInt(getValue(oscId(osc, "wave")));
    if (wave != wSampleWt) setValue(oscId(osc, "wave"), (float) wSample);
    setValue(oscId(osc, "on"), 1.f);
    return true;
}

// ---------- Estado ----------
juce::ValueTree SpacialRunnerProcessor::getStateTree()
{
    auto tree = apvts.copyState();
    tree.removeChild(tree.getChildWithName("DATA"), nullptr);
    const juce::ScopedLock sl(modelLock);
    tree.appendChild(model.toTree(), nullptr);
    return tree;
}

bool SpacialRunnerProcessor::setStateTree(juce::ValueTree tree)
{
    if (! tree.hasType(apvts.state.getType())) return false;
    auto dataTree = tree.getChildWithName("DATA");
    tree.removeChild(dataTree, nullptr);
    for (auto* p : getParameters()) p->setValueNotifyingHost(p->getDefaultValue());
    apvts.replaceState(tree);
    {
        const juce::ScopedLock sl(modelLock);
        model.fromTree(dataTree);
        warning.clear();
        for (int i = 0; i < numOsc; ++i) reloadSample(i);
        publishData();
    }
    syncChain(true);
    return true;
}

void SpacialRunnerProcessor::resetToInit()
{
    for (auto* p : getParameters()) p->setValueNotifyingHost(p->getDefaultValue());
    {
        const juce::ScopedLock sl(modelLock);
        model.reset();
        warning.clear();
        for (int i = 0; i < numOsc; ++i) reloadSample(i);
        publishData();
    }
    syncChain(true);
}

void SpacialRunnerProcessor::getStateInformation(juce::MemoryBlock& dest)
{
    if (auto xml = getStateTree().createXml()) copyXmlToBinary(*xml, dest);
}
void SpacialRunnerProcessor::setStateInformation(const void* data, int size)
{
    if (auto xml = getXmlFromBinary(data, size)) setStateTree(juce::ValueTree::fromXml(*xml));
}

// ---------- API UI ----------
float SpacialRunnerProcessor::getValue(const juce::String& id) const { return apvts.getRawParameterValue(id)->load(); }
void SpacialRunnerProcessor::setValue(const juce::String& id, float v)
{
    if (auto* p = apvts.getParameter(id)) p->setValueNotifyingHost(p->convertTo0to1(v));
}
void SpacialRunnerProcessor::setPresetInfo(const juce::String& n, const juce::String& p)
{
    const juce::ScopedLock sl(modelLock);
    model.presetName = n;
    model.presetPath = p;
}
juce::String SpacialRunnerProcessor::getPresetName() const { const juce::ScopedLock sl(modelLock); return model.presetName; }
juce::String SpacialRunnerProcessor::getPresetPath() const { const juce::ScopedLock sl(modelLock); return model.presetPath; }
Model SpacialRunnerProcessor::getModel() const { const juce::ScopedLock sl(modelLock); return model; }
std::shared_ptr<const SynthData> SpacialRunnerProcessor::getUiData() const { const juce::ScopedLock sl(modelLock); return uiData; }
juce::String SpacialRunnerProcessor::getWarning() const { const juce::ScopedLock sl(modelLock); return warning; }
void SpacialRunnerProcessor::clearWarning() { const juce::ScopedLock sl(modelLock); warning.clear(); }

void SpacialRunnerProcessor::setDraw(int osc, const std::array<float, drawSize>& d)
{
    const juce::ScopedLock sl(modelLock);
    model.draw[(size_t) osc] = d;
    publishData();
}
void SpacialRunnerProcessor::setShaper(int which, const std::array<float, drawSize>& d)
{
    const juce::ScopedLock sl(modelLock);
    model.shaper[(size_t) which] = d;
    publishData();
}
void SpacialRunnerProcessor::setLfoCurve(int which, const Curve& c)
{
    const juce::ScopedLock sl(modelLock);
    model.lfo[(size_t) which] = c;
    publishData();
}

// ---------- Rack ----------
int SpacialRunnerProcessor::getNumEffects() const
{
    int n = 0;
    while (n < numSlots && juce::roundToInt(refs.fx[n].type->load()) != fxEmpty) ++n;
    return n;
}

std::vector<std::array<float, 3 + numFxKnobs>> SpacialRunnerProcessor::readRack() const
{
    std::vector<std::array<float, 3 + numFxKnobs>> rack((size_t) getNumEffects());
    for (size_t i = 0; i < rack.size(); ++i)
    {
        const auto& f = refs.fx[i];
        rack[i][0] = f.type->load(); rack[i][1] = f.on->load(); rack[i][2] = f.mode->load();
        for (int k = 0; k < numFxKnobs; ++k) rack[i][(size_t) (3 + k)] = f.knob[k]->load();
    }
    return rack;
}

void SpacialRunnerProcessor::writeRack(const std::vector<std::array<float, 3 + numFxKnobs>>& rack)
{
    const int oldCount = getNumEffects();
    const int count = juce::jmax(oldCount, (int) rack.size());
    for (int i = 0; i < count; ++i)
    {
        const bool used = i < (int) rack.size();
        setValue(fxId(i, "type"), used ? rack[(size_t) i][0] : 0.f);
        setValue(fxId(i, "on"), used ? rack[(size_t) i][1] : 1.f);
        setValue(fxId(i, "mode"), used ? rack[(size_t) i][2] : 0.f);
        for (int k = 0; k < numFxKnobs; ++k)
            setValue(fxId(i, "p" + juce::String(k + 1)), used ? rack[(size_t) i][(size_t) (3 + k)] : 0.f);
    }
    syncChain(false);
}

void SpacialRunnerProcessor::addEffect(int type)
{
    auto rack = readRack();
    if ((int) rack.size() >= numSlots || type <= fxEmpty || type >= numFxTypes) return;
    std::array<float, 3 + numFxKnobs> e {};
    e[0] = (float) type; e[1] = 1.f; e[2] = type == fxFilter ? 3.f : 0.f;
    const auto d = fxDefaults(type);
    for (int k = 0; k < numFxKnobs; ++k) e[(size_t) (3 + k)] = d[(size_t) k];
    rack.push_back(e);
    writeRack(rack);
}

void SpacialRunnerProcessor::removeEffect(int index)
{
    auto rack = readRack();
    if (index < 0 || index >= (int) rack.size()) return;
    rack.erase(rack.begin() + index);
    for (int r = 0; r < numRoutes; ++r)
    {
        const int dst = juce::roundToInt(refs.mod[r].dst->load());
        if (dst < destFx) continue;
        const int slot = (dst - destFx) / numFxKnobs;
        if (slot == index) { setValue(modId(r, "src"), 0.f); setValue(modId(r, "amt"), 0.f); }
        else if (slot > index) setValue(modId(r, "dst"), (float) (dst - numFxKnobs));
    }
    writeRack(rack);
}

void SpacialRunnerProcessor::moveEffect(int from, int to)
{
    auto rack = readRack();
    const int n = (int) rack.size();
    if (from < 0 || from >= n || to < 0 || to >= n || from == to) return;
    const auto moved = rack[(size_t) from];
    rack.erase(rack.begin() + from);
    rack.insert(rack.begin() + to, moved);
    for (int r = 0; r < numRoutes; ++r)
    {
        const int dst = juce::roundToInt(refs.mod[r].dst->load());
        if (dst < destFx) continue;
        const int slot = (dst - destFx) / numFxKnobs;
        int next = slot;
        if (slot == from) next = to;
        else if (from < to && slot > from && slot <= to) --next;
        else if (to < from && slot >= to && slot < from) ++next;
        if (next != slot) setValue(modId(r, "dst"), (float) (dst + (next - slot) * numFxKnobs));
    }
    writeRack(rack);
}

void SpacialRunnerProcessor::addRoute(int source, int dest, float amount)
{
    int freeIndex = -1;
    for (int r = 0; r < numRoutes; ++r)
    {
        const int src = juce::roundToInt(refs.mod[r].src->load());
        if (src == source && juce::roundToInt(refs.mod[r].dst->load()) == dest) return;
        if (src == 0 && freeIndex < 0) freeIndex = r;
    }
    if (freeIndex < 0) return;
    setValue(modId(freeIndex, "dst"), (float) dest);
    setValue(modId(freeIndex, "amt"), amount);
    setValue(modId(freeIndex, "src"), (float) source);
}

// ---------- Teclado UI (FIFO sin locks) ----------
void SpacialRunnerProcessor::uiController(int status, int d1, int d2)
{
    const auto scope = uiFifo.write(1);
    scope.forEach([&](int i) { uiEvents[(size_t) i] = { (juce::uint8) status, (juce::uint8) d1, (juce::uint8) d2 }; });
}
void SpacialRunnerProcessor::uiNote(int note, bool isDown)
{
    heldNotes[(size_t) note].store(isDown);
    uiController(isDown ? 0x90 : 0x80, note, isDown ? 100 : 0);
}

juce::AudioProcessorEditor* SpacialRunnerProcessor::createEditor() { return new SpacialRunnerEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SpacialRunnerProcessor(); }