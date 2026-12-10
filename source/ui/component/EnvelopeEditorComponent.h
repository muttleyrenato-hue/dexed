#pragma once
#include "parameter/DexedApvts.h"
#include "../util/CachedParameter.h"
#include "../util/AudioComponentContainer.h"
#include "DXComponents.h"

class DexedAudioProcessor;

class EnvelopePanel : public juce::Component {
public:
    EnvelopePanel(DexedAudioProcessor &processor, int opIndex);
    void paint(juce::Graphics &g) override;
    void resized() override;
    ~EnvelopePanel() override;
private:
    DexedAudioProcessor &processor;
    int opIndex;
    CachedParameter<int> rates[4];
    CachedParameter<int> levels[4];
    CachedParameter<int> allRates[6][4];
    CachedParameter<int> allLevels[6][4];
    std::unique_ptr<juce::TextButton> copyButton, pasteButton;
    std::unique_ptr<AudioComponentContainer> binder;
    DXSlider* envSliders[8];
};

class EnvelopeEditorComponent : public juce::Component, public juce::Timer {
public:
    EnvelopeEditorComponent(DexedAudioProcessor &processor);
    ~EnvelopeEditorComponent() override;
    void resized() override;
    void timerCallback() override;
private:
    std::unique_ptr<EnvelopePanel> panels[6];
};