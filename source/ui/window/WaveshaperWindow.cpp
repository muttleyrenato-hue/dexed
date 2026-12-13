#include "WaveshaperWindow.h"

#include "../../parameter/Model.h"
#include "../../parameter/DexedApvts.h"
#include <sst/waveshapers/WaveshaperConfiguration.h>

namespace
{
    class WaveshaperControls final : public juce::Component
    {
    public:
        explicit WaveshaperControls(DexedApvts& parameters)
        {
            setSize(520, 265);

            typeLabel.setText("Algorithm", juce::dontSendNotification);
            driveLabel.setText("Base Drive", juce::dontSendNotification);
            modulationLabel.setText("Modulation Amount", juce::dontSendNotification);
            biasLabel.setText("Bias", juce::dontSendNotification);
            for (auto* label : { &typeLabel, &driveLabel, &modulationLabel, &biasLabel })
            {
                label->setJustificationType(juce::Justification::centred);
                label->setColour(juce::Label::textColourId, juce::Colours::white);
                addAndMakeVisible(*label);
            }

            for (int i = 0; i < static_cast<int>(sst::waveshapers::WaveshaperType::n_ws_types); ++i)
                type.addItem(sst::waveshapers::wst_names[i], i + 1);
            addAndMakeVisible(type);
            typeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
                parameters, IDs::wsType.toString(), type);

            configureSlider(drive);
            configureSlider(modulation);
            configureSlider(bias);
            addAndMakeVisible(drive);
            addAndMakeVisible(modulation);
            addAndMakeVisible(bias);
            driveAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                parameters, IDs::wsDrive.toString(), drive);
            modulationAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                parameters, IDs::wsModulation.toString(), modulation);
            biasAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                parameters, IDs::wsBias.toString(), bias);
        }

        void paint(juce::Graphics& graphics) override
        {
            graphics.fillAll(juce::Colour(0xff171b1f));
        }

        void resized() override
        {
            auto area = getLocalBounds().reduced(18);
            typeLabel.setBounds(area.removeFromTop(22));
            type.setBounds(area.removeFromTop(34).reduced(24, 2));
            area.removeFromTop(16);

            const int width = area.getWidth() / 3;
            auto driveArea = area.removeFromLeft(width).reduced(8, 0);
            auto modulationArea = area.removeFromLeft(width).reduced(8, 0);
            auto biasArea = area.reduced(8, 0);
            driveLabel.setBounds(driveArea.removeFromTop(22));
            modulationLabel.setBounds(modulationArea.removeFromTop(22));
            biasLabel.setBounds(biasArea.removeFromTop(22));
            drive.setBounds(driveArea);
            modulation.setBounds(modulationArea);
            bias.setBounds(biasArea);
        }

    private:
        static void configureSlider(juce::Slider& slider)
        {
            slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 82, 20);
            slider.setColour(juce::Slider::textBoxTextColourId, juce::Colours::white);
            slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
            slider.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xff47b8a4));
            slider.setColour(juce::Slider::rotarySliderOutlineColourId, juce::Colour(0xff4a535c));
        }

        juce::Label typeLabel, driveLabel, modulationLabel, biasLabel;
        juce::ComboBox type;
        juce::Slider drive, modulation, bias;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> typeAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> driveAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> modulationAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> biasAttachment;
    };
}

WaveshaperWindow::WaveshaperWindow(DexedApvts& parameters)
    : juce::DocumentWindow("Surge Waveshaper", juce::Colour(0xff20262b),
                           juce::DocumentWindow::allButtons, true)
{
    setUsingNativeTitleBar(false);
    setResizable(false, false);
    setContentOwned(new WaveshaperControls(parameters), true);
    centreWithSize(520, 265);
}

void WaveshaperWindow::closeButtonPressed()
{
    setVisible(false);
}
