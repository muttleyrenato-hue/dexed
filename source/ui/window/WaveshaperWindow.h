#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

class DexedApvts;

class WaveshaperWindow final : public juce::DocumentWindow
{
public:
    explicit WaveshaperWindow(DexedApvts& parameters);
    void closeButtonPressed() override;
};
