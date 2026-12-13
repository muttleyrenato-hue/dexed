#pragma once

#include <memory>
#include <juce_gui_basics/juce_gui_basics.h>

class DexedAudioProcessor;

std::unique_ptr<juce::Component> makeIroiFxPanel(DexedAudioProcessor& processor);

class IroiFxWindow final : public juce::DocumentWindow
{
public:
    explicit IroiFxWindow(DexedAudioProcessor& processor);

    void closeButtonPressed() override;
};
