#pragma once
#include "SynthEngine.h"
#include "PresetManager.h"

struct Model
{
    std::array<std::array<float, sr::drawSize>, sr::numOsc> draw;
    std::array<std::array<float, sr::drawSize>, 2> shaper;
    std::array<sr::Curve, sr::numLfo> lfo;
    std::array<juce::String, sr::numOsc> samplePath;
    juce::String presetName, presetPath;

    void reset();
    juce::ValueTree toTree() const;
    void fromTree(const juce::ValueTree&);
};

class SpacialRunnerProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    SpacialRunnerProcessor();
    ~SpacialRunnerProcessor() override;

    void prepareToPlay(double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "SPACIAL RUNNER"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 5.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // ---- API para UI / presets (hilo de mensajes) ----
    juce::AudioProcessorValueTreeState apvts;
    PresetManager presets { *this };

    float getValue(const juce::String& id) const;
    void setValue(const juce::String& id, float realValue);

    juce::ValueTree getStateTree();
    bool setStateTree(juce::ValueTree);
    void resetToInit();
    void setPresetInfo(const juce::String& name, const juce::String& path);
    juce::String getPresetName() const;
    juce::String getPresetPath() const;

    Model getModel() const;
    void setDraw(int osc, const std::array<float, sr::drawSize>&);
    void setShaper(int which, const std::array<float, sr::drawSize>&);
    void setLfoCurve(int which, const sr::Curve&);
    bool loadSample(int osc, const juce::File&);
    std::shared_ptr<const sr::SynthData> getUiData() const;
    juce::String getWarning() const;
    void clearWarning();

    int getNumEffects() const;
    void addEffect(int type);
    void removeEffect(int index);
    void moveEffect(int from, int to);

    void addRoute(int source, int dest, float amount);

    void uiNote(int note, bool isDown);
    void uiController(int status, int data1, int data2);
    bool isNoteHeld(int note) const { return heldNotes[(size_t) note].load(); }

    std::atomic<float> cpuLoad { 0.f };
    int getActiveVoices() const { return engine.activeVoices.load(); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void timerCallback() override;
    void syncChain(bool forceNew);
    void publishData();
    void reloadSample(int osc);
    std::vector<std::array<float, 3 + sr::numFxKnobs>> readRack() const;
    void writeRack(const std::vector<std::array<float, 3 + sr::numFxKnobs>>&);

    sr::ParamRefs refs;
    sr::SynthEngine engine;
    sr::RealtimeSwap<sr::SynthData> dataSwap;
    sr::RealtimeSwap<sr::FxChain> chainSwap;

    mutable juce::CriticalSection modelLock; // nunca se toma en processBlock
    Model model;
    sr::SynthData master;                    // copia maestra de tablas
    std::shared_ptr<const sr::SynthData> uiData;
    std::array<std::shared_ptr<sr::FxUnit>, sr::numSlots> units;
    std::array<int, sr::numSlots> publishedTypes {};
    double currentRate = 44100.0;
    juce::String warning;

    juce::AbstractFifo uiFifo { 256 };
    std::array<std::array<juce::uint8, 3>, 256> uiEvents {};
    std::array<std::atomic<bool>, 128> heldNotes {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SpacialRunnerProcessor)
};