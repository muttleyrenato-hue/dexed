#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

class DexedAudioProcessor;

class IroiFxWindow final : public juce::DocumentWindow
{
public:
    explicit IroiFxWindow(DexedAudioProcessor& processor);

    void closeButtonPressed() override;
};
