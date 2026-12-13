#pragma once

#include "../PluginProcessor.h"

class FilterEditorComponent final : public juce::Component,
                                    private juce::AudioProcessorValueTreeState::Listener,
                                    private juce::AsyncUpdater
{
public:
    explicit FilterEditorComponent(juce::AudioProcessorValueTreeState& parameters);
    ~FilterEditorComponent() override;

    void paint(juce::Graphics& graphics) override;
    void resized() override;

private:
    void parameterChanged(const juce::String& parameterID, float newValue) override;
    void handleAsyncUpdate() override;
    void updateSubtypeChoices(int filterType);

    juce::AudioProcessorValueTreeState& parameters;
    juce::ComboBox filterType;
    juce::ComboBox filterSubtype;
    juce::Label typeLabel;
    juce::Label subtypeLabel;
    std::array<juce::Slider, 5> sliders;
    std::array<juce::Label, 5> sliderLabels;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> typeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> subtypeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> cutoffAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> resonanceAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> driveAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> keytrackAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> envelopeDepthAttachment;
    std::atomic<int> pendingFilterType { 12 };
};
