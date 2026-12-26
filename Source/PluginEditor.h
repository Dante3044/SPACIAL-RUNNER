#pragma once
#include "UI/Panels.h"

class SpacialRunnerEditor : public juce::AudioProcessorEditor,
                            public juce::DragAndDropContainer,
                            private juce::Timer
{
public:
    explicit SpacialRunnerEditor(SpacialRunnerProcessor&);
    ~SpacialRunnerEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    struct Canvas : juce::Component
    {
        std::function<void(juce::Graphics&)> painter;
        void paint(juce::Graphics& g) override { if (painter) painter(g); }
    };

    void timerCallback() override;
    void setTab(int);
    void paintCanvas(juce::Graphics&);
    void showPresetMenu();
    void showSaveDialog();
    void reloadViews();

    SpacialRunnerProcessor& proc;
    sr::SpacialLookAndFeel lnf;
    Canvas canvas;

    juce::TextButton presetBox, prevButton { "<" }, nextButton { ">" }, browseButton { "..." }, saveButton { "SAVE" };
    std::array<juce::TextButton, 5> tabs;
    sr::Knob masterKnob;
    juce::Label stats, warning;

    sr::SubPanel sub;
    std::array<std::unique_ptr<sr::OscPanel>, sr::numOsc> oscs;
    sr::DrawEditor draw;
    sr::RackView rackView;
    sr::MatrixView matrix;
    sr::GlobalView global;
    sr::FilterPanel filter;
    sr::ModPanel mods;
    sr::RackStrip strip;
    sr::Keyboard keyboard;
    sr::Toggle monoButton, legatoButton;
    juce::TextButton polyButton { "POLY" };
    sr::Knob glideKnob;
    juce::Slider pitchWheel, modWheel;

    int currentTab = 0;
    juce::String lastData;
};