#pragma once
#include "../../PluginProcessor.h"

class EnvelopePanel : public juce::Component, public juce::Timer {
public:
    EnvelopePanel(DexedAudioProcessor &proc, int opIndex);
    ~EnvelopePanel() override;
    void paint(juce::Graphics &g) override;
    void resized() override;
    void timerCallback() override;
private:
    DexedAudioProcessor &proc;
    int opIndex;
    juce::Slider knobs[8];
    juce::Label rateLabel;
    juce::Label levelLabel;
    juce::TextButton copyBtn{"C"};
    juce::TextButton pasteBtn{"P"};
    int  readParam(const juce::String &name) const;
    void writeParam(const juce::String &name, int value);
    juce::String pname(bool rate, int i) const;
    void readEnv(int op, int r[4], int l[4]) const;
    void points(const int r[4], const int l[4], float *xs, float *ys) const;
};

class EnvelopeEditorComponent : public juce::Component {
public:
    EnvelopeEditorComponent(DexedAudioProcessor &proc);
    void resized() override;
private:
    std::unique_ptr<EnvelopePanel> panels[6];
};