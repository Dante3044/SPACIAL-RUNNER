#pragma once
#include "Common.h"

class SpacialRunnerProcessor;

class PresetManager
{
public:
    explicit PresetManager(SpacialRunnerProcessor& p);

    static juce::File getFolder();
    static constexpr const char* initName = "Nebula Runner [Init]";

    juce::Array<juce::File> getPresetFiles() const;
    void loadInit();
    bool load(const juce::File& file);
    bool save(const juce::String& name);
    bool saveTo(const juce::File& file);
    bool removeCurrent();
    void step(int delta);
    juce::File currentFile() const;

private:
    SpacialRunnerProcessor& processor;
};