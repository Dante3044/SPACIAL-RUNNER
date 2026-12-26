#include "PresetManager.h"
#include "PluginProcessor.h"

PresetManager::PresetManager(SpacialRunnerProcessor& p) : processor(p) {}

juce::File PresetManager::getFolder()
{
    auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                   .getChildFile("AUDIO RX LABS").getChildFile("SPACIAL RUNNER").getChildFile("Presets");
    dir.createDirectory();
    return dir;
}

juce::Array<juce::File> PresetManager::getPresetFiles() const
{
    auto files = getFolder().findChildFiles(juce::File::findFiles, true, "*.srpreset");
    files.sort();
    return files;
}

void PresetManager::loadInit() { processor.resetToInit(); }

bool PresetManager::load(const juce::File& file)
{
    auto xml = juce::XmlDocument::parse(file);
    if (xml == nullptr) return false;
    auto tree = juce::ValueTree::fromXml(*xml);
    if (! processor.setStateTree(tree)) return false;
    processor.setPresetInfo(file.getFileNameWithoutExtension(), file.getFullPathName());
    return true;
}

bool PresetManager::save(const juce::String& name)
{
    const auto safe = juce::File::createLegalFileName(name.trim());
    if (safe.isEmpty()) return false;
    return saveTo(getFolder().getChildFile(safe + ".srpreset"));
}

bool PresetManager::saveTo(const juce::File& file)
{
    processor.setPresetInfo(file.getFileNameWithoutExtension(), file.getFullPathName());
    auto xml = processor.getStateTree().createXml();
    return xml != nullptr && xml->writeTo(file);
}

juce::File PresetManager::currentFile() const
{
    const auto path = processor.getPresetPath();
    return path.isNotEmpty() ? juce::File(path) : juce::File();
}

bool PresetManager::removeCurrent()
{
    const auto f = currentFile();
    if (! f.existsAsFile() || ! f.isAChildOf(getFolder())) return false;
    if (! f.moveToTrash()) return false;
    loadInit();
    return true;
}

void PresetManager::step(int delta)
{
    const auto files = getPresetFiles();
    const int total = files.size() + 1; // 0 = Init
    int index = files.indexOf(currentFile()) + 1;
    index = (index + delta + total) % total;
    if (index == 0) loadInit();
    else load(files[index - 1]);
}