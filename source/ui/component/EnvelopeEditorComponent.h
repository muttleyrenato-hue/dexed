#pragma once
#include "parameter/DexedApvts.h"
#include "../util/CachedParameter.h"

class EnvelopePanel : public juce::Component {
public:
    EnvelopePanel(DexedApvts &apvts, int opIndex);
    void paint(juce::Graphics &g) override;
private:
    int opIndex;
    CachedParameter<int> rates[4];
    CachedParameter<int> levels[4];
    CachedParameter<int> allRates[6][4];
    CachedParameter<int> allLevels[6][4];
};

class EnvelopeEditorComponent : public juce::Component {
public:
    EnvelopeEditorComponent(DexedApvts &apvts);
    void resized() override;
private:
    std::unique_ptr<EnvelopePanel> panels[6];
};