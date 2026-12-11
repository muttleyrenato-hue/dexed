#include "IroiFxWindow.h"

#include "../../PluginProcessor.h"
#include <initializer_list>
#include <iterator>
#include <memory>
#include <vector>

namespace
{
    constexpr int controlHeight = 128;
    constexpr int columnWidth = 154;

    class IroiParameterControl final : public juce::Component
    {
    public:
        IroiParameterControl(juce::AudioProcessorValueTreeState& state,
                             const juce::String& parameterId,
                             const juce::String& title,
                             juce::StringArray choices)
            : isChoice(choices.size() > 0)
        {
            label.setText(title, juce::dontSendNotification);
            label.setJustificationType(juce::Justification::centred);
            label.setColour(juce::Label::textColourId, juce::Colours::white);
            addAndMakeVisible(label);

            if (isChoice)
            {
                for (int i = 0; i < choices.size(); ++i)
                    combo.addItem(choices[i], i + 1);
                addAndMakeVisible(combo);
                comboAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
                    state, parameterId, combo);
            }
            else
            {
                slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
                slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 72, 18);
                slider.setColour(juce::Slider::textBoxTextColourId, juce::Colours::white);
                slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
                slider.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xff47b8a4));
                slider.setColour(juce::Slider::rotarySliderOutlineColourId, juce::Colour(0xff4a535c));
                addAndMakeVisible(slider);
                sliderAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                    state, parameterId, slider);
            }
        }

        void resized() override
        {
            auto area = getLocalBounds().reduced(5, 2);
            label.setBounds(area.removeFromTop(22));
            if (isChoice)
                combo.setBounds(area.reduced(8, 15).withHeight(28));
            else
                slider.setBounds(area);
        }

    private:
        bool isChoice;
        juce::Label label;
        juce::Slider slider;
        juce::ComboBox combo;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAttachment;
    };

    class IroiToggleControl final : public juce::Component
    {
    public:
        IroiToggleControl(juce::AudioProcessorValueTreeState& state,
                          const juce::String& parameterId,
                          const juce::String& title)
        {
            button.setButtonText(title);
            button.setColour(juce::ToggleButton::textColourId, juce::Colours::white);
            addAndMakeVisible(button);
            attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
                state, parameterId, button);
        }

        void resized() override
        {
            button.setBounds(getLocalBounds().reduced(5, 32));
        }

    private:
        juce::ToggleButton button;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
    };

    class IroiMomentaryControl final : public juce::TextButton, private juce::Timer
    {
    public:
        IroiMomentaryControl(juce::AudioProcessorValueTreeState& state,
                             const juce::String& parameterId,
                             const juce::String& title)
            : parameter(state.getParameter(parameterId))
        {
            jassert(parameter != nullptr);
            setButtonText(title);
            setClickingTogglesState(false);
            onClick = [this] { trigger(); };
        }

        ~IroiMomentaryControl() override
        {
            stopTimer();
            release();
        }

    private:
        void trigger()
        {
            if (parameter == nullptr || active)
                return;

            active = true;
            parameter->beginChangeGesture();
            parameter->setValueNotifyingHost(1.0f);
            startTimer(80);
        }

        void timerCallback() override
        {
            stopTimer();
            release();
        }

        void release()
        {
            if (! active || parameter == nullptr)
                return;

            parameter->setValueNotifyingHost(0.0f);
            parameter->endChangeGesture();
            active = false;
        }

        juce::RangedAudioParameter* parameter = nullptr;
        bool active = false;
    };

    class IroiFxSection final : public juce::Component
    {
    public:
        explicit IroiFxSection(const juce::String& title)
        {
            heading.setText(title, juce::dontSendNotification);
            heading.setColour(juce::Label::textColourId, juce::Colour(0xff66d6c1));
            heading.setFont(juce::Font(16.0f, juce::Font::bold));
            addAndMakeVisible(heading);
        }

        void addControl(std::unique_ptr<juce::Component> control)
        {
            addAndMakeVisible(control.get());
            controls.push_back(std::move(control));
        }

        int heightForWidth(int width) const
        {
            const int columns = juce::jmax(1, (width - 16) / columnWidth);
            const int rows = (static_cast<int>(controls.size()) + columns - 1) / columns;
            return 38 + rows * controlHeight + 8;
        }

        void resized() override
        {
            auto area = getLocalBounds().reduced(8, 0);
            heading.setBounds(area.removeFromTop(30));
            area.removeFromTop(4);
            const int columns = juce::jmax(1, area.getWidth() / columnWidth);
            const int cellWidth = area.getWidth() / columns;

            for (size_t i = 0; i < controls.size(); ++i)
            {
                const int row = static_cast<int>(i) / columns;
                const int column = static_cast<int>(i) % columns;
                controls[i]->setBounds(area.getX() + column * cellWidth,
                                       area.getY() + row * controlHeight,
                                       cellWidth, controlHeight);
            }
        }

        void paint(juce::Graphics& g) override
        {
            g.setColour(juce::Colour(0xff252b31));
            g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(1.0f), 5.0f);
            g.setColour(juce::Colour(0xff3d464f));
            g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1.0f), 5.0f, 1.0f);
        }

    private:
        juce::Label heading;
        std::vector<std::unique_ptr<juce::Component>> controls;
    };

    class IroiFxContent final : public juce::Component
    {
    public:
        explicit IroiFxContent(DexedAudioProcessor& processor)
            : state(processor.parameters)
        {
            auto& main = addSection("Iroi controls");
            addToggle(main, "fx5_iroi_enabled", "FX On");
            addToggle(main, "fx5_iroi_shift", "Shift / Alt");
            addToggle(main, "fx5_iroi_map", "Map");
            addChoice(main, "fx5_iroi_map_mode", "Map Mode", { "Random", "CV", "Modulation" });
            addMomentary(main, "fx5_iroi_random", "Random");
            addMomentary(main, "fx5_iroi_clear", "Clear");
            addSlider(main, "fx5_iroi_slew", "Random Slew");
            auto sync = std::make_unique<juce::TextButton>("Sync");
            sync->onClick = [&processor] { processor.triggerIroiSync(); };
            main.addControl(std::move(sync));

            auto& primary = addSection("Primary parameters");
            addSlider(primary, "fx5_iroi_cutoff", "Filter Cutoff");
            addSlider(primary, "fx5_iroi_resonance", "Filter Resonance");
            addSlider(primary, "fx5_iroi_tune", "Resonator Tune");
            addSlider(primary, "fx5_iroi_res_feedback", "Resonator Feedback");
            addSlider(primary, "fx5_iroi_density", "Echo Density");
            addSlider(primary, "fx5_iroi_repeats", "Echo Repeats");
            addSlider(primary, "fx5_iroi_spacetime", "Ambience Space-Time");
            addSlider(primary, "fx5_iroi_decay", "Ambience Decay");
            addSlider(primary, "fx5_iroi_mod_level", "Modulation Level");
            addSlider(primary, "fx5_iroi_mod_speed", "Modulation Speed");

            auto& levels = addSection("Effect levels");
            addSlider(levels, "fx5_iroi_filter_vca", "Filter");
            addSlider(levels, "fx5_iroi_resonator_mix", "Resonator");
            addSlider(levels, "fx5_iroi_echo_mix", "Echo");
            addSlider(levels, "fx5_iroi_ambience_mix", "Ambience");

            auto& alternate = addSection("Shift / Alt parameters");
            addChoice(alternate, "fx5_iroi_mod_type", "Modulation Type",
                      { "Random", "Sine", "Ramp", "Inverse Ramp", "Square", "Sample & Hold", "Envelope Follower" });
            addChoice(alternate, "fx5_iroi_filter_mode", "Filter Mode",
                      { "Low Pass", "High Pass", "Band Pass", "Comb" });
            addChoice(alternate, "fx5_iroi_filter_position", "Filter Position",
                      { "Position 1", "Position 2", "Position 3", "Position 4" });
            addSlider(alternate, "fx5_iroi_dissonance", "Resonator Dissonance");
            addSlider(alternate, "fx5_iroi_echo_filter", "Echo Filter");
            addSlider(alternate, "fx5_iroi_auto_pan", "Ambience Auto Pan");

            auto& mapping = addSection("Mod / CV / Random mapping amounts");
            static const char* targets[] = {
                "cutoff", "resonance", "tune", "feedback", "density", "repeats", "spacetime", "decay"
            };
            static const char* labels[] = {
                "Cutoff", "Resonance", "Tune", "Feedback", "Density", "Repeats", "Space-Time", "Decay"
            };
            for (size_t i = 0; i < std::size(targets); ++i)
            {
                const juce::String target(targets[i]);
                const juce::String label(labels[i]);
                addSlider(mapping, "fx5_iroi_mod_" + target, "Mod " + label);
                addSlider(mapping, "fx5_iroi_cv_" + target, "CV " + label);
                addSlider(mapping, "fx5_iroi_rnd_" + target, "Random " + label);
            }
            addSlider(mapping, "fx5_iroi_rnd_mod_level", "Random Mod Level");
            addSlider(mapping, "fx5_iroi_rnd_mod_speed", "Random Mod Speed");

            auto& cvInputs = addSection("CV input values");
            addSlider(cvInputs, "fx5_iroi_cv_input_filter", "Filter CV");
            addSlider(cvInputs, "fx5_iroi_cv_input_resonator", "Resonator CV");
            addSlider(cvInputs, "fx5_iroi_cv_input_echo", "Echo CV");
            addSlider(cvInputs, "fx5_iroi_cv_input_ambience", "Ambience CV");

            auto& v76 = addSection("V76 output stage");
            addToggle(v76, "fx5_iroi_v76_bypass", "Bypass");
            addSlider(v76, "fx5_iroi_v76_drive", "Drive");
            addSlider(v76, "fx5_iroi_v76_asymmetry", "Asymmetry");
            addSlider(v76, "fx5_iroi_v76_character", "Character");
            addSlider(v76, "fx5_iroi_v76_sag", "Sag");
            addSlider(v76, "fx5_iroi_v76_hf_resonance", "HF Resonance");
            addSlider(v76, "fx5_iroi_v76_feedback", "Feedback");
            addSlider(v76, "fx5_iroi_v76_hysteresis", "Hysteresis");
            addChoice(v76, "fx5_iroi_v76_low_cut", "Low Cut", { "Off", "80 Hz", "300 Hz" });
            addSlider(v76, "fx5_iroi_v76_input_db", "Input Gain (dB)");
            addSlider(v76, "fx5_iroi_v76_output_db", "Output Gain (dB)");
            addToggle(v76, "fx5_iroi_v76_auto_gain", "Auto Gain");
        }

        int heightForWidth(int width) const
        {
            int height = 8;
            for (const auto& section : sections)
                height += section->heightForWidth(width - 16) + 8;
            return height;
        }

        void resized() override
        {
            int y = 8;
            for (const auto& section : sections)
            {
                const int height = section->heightForWidth(getWidth() - 16);
                section->setBounds(8, y, getWidth() - 16, height);
                y += height + 8;
            }
        }

    private:
        IroiFxSection& addSection(const juce::String& title)
        {
            auto section = std::make_unique<IroiFxSection>(title);
            auto& result = *section;
            addAndMakeVisible(result);
            sections.push_back(std::move(section));
            return result;
        }

        void addSlider(IroiFxSection& section, const juce::String& id, const juce::String& title)
        {
            section.addControl(std::make_unique<IroiParameterControl>(state, id, title, juce::StringArray()));
        }

        void addChoice(IroiFxSection& section, const juce::String& id, const juce::String& title,
                       std::initializer_list<const char*> choiceNames)
        {
            juce::StringArray choices;
            for (const auto* choice : choiceNames)
                choices.add(choice);
            section.addControl(std::make_unique<IroiParameterControl>(state, id, title, std::move(choices)));
        }

        void addToggle(IroiFxSection& section, const juce::String& id, const juce::String& title)
        {
            section.addControl(std::make_unique<IroiToggleControl>(state, id, title));
        }

        void addMomentary(IroiFxSection& section, const juce::String& id, const juce::String& title)
        {
            section.addControl(std::make_unique<IroiMomentaryControl>(state, id, title));
        }

        juce::AudioProcessorValueTreeState& state;
        std::vector<std::unique_ptr<IroiFxSection>> sections;
    };

    class IroiStatusLight final : public juce::Component
    {
    public:
        explicit IroiStatusLight(const juce::String& name) : title(name) {}

        void setLevel(float newLevel)
        {
            level = juce::jlimit(0.0f, 1.0f, newLevel);
            repaint();
        }

        void paint(juce::Graphics& g) override
        {
            const auto bounds = getLocalBounds().toFloat();
            const auto diameter = juce::jmin(18.0f, bounds.getHeight() - 20.0f);
            const auto x = bounds.getCentreX() - diameter * 0.5f;
            const auto y = bounds.getY() + 2.0f;
            g.setColour(juce::Colour(0xff15191d));
            g.fillEllipse(x - 1.0f, y - 1.0f, diameter + 2.0f, diameter + 2.0f);
            g.setColour(juce::Colour(0xff49d6aa).withAlpha(level));
            g.fillEllipse(x, y, diameter, diameter);
            g.setColour(juce::Colours::white.withAlpha(0.75f));
            g.setFont(11.0f);
            g.drawFittedText(title, getLocalBounds().withTrimmedTop(19),
                             juce::Justification::centred, 1);
        }

    private:
        juce::String title;
        float level = 0.0f;
    };

    class IroiFxStatusBar final : public juce::Component, private juce::Timer
    {
    public:
        explicit IroiFxStatusBar(pdfx::IroiFx::UiState& state) : uiState(state)
        {
            static const char* labels[] = { "SHIFT", "RANDOM", "MAP", "MOD", "SYNC", "INPUT", "PEAK" };
            for (const auto* label : labels)
            {
                auto light = std::make_unique<IroiStatusLight>(label);
                addAndMakeVisible(light.get());
                lights.push_back(std::move(light));
            }
            startTimerHz(30);
        }

        void resized() override
        {
            auto area = getLocalBounds().reduced(12, 4);
            const int width = area.getWidth() / static_cast<int>(lights.size());
            for (size_t i = 0; i < lights.size(); ++i)
                lights[i]->setBounds(area.getX() + static_cast<int>(i) * width, area.getY(), width, area.getHeight());
        }

    private:
        void timerCallback() override
        {
            lights[0]->setLevel(uiState.ledShift.load());
            lights[1]->setLevel(juce::jmax(uiState.ledRandom.load(), uiState.randomSlewLed.load()));
            lights[2]->setLevel(uiState.mapOn.load() ? 1.0f : 0.0f);
            lights[3]->setLevel(uiState.ledMod.load());
            lights[4]->setLevel(uiState.ledSync.load());
            lights[5]->setLevel(uiState.ledInput.load());
            lights[6]->setLevel(uiState.ledInputPeak.load());
        }

        pdfx::IroiFx::UiState& uiState;
        std::vector<std::unique_ptr<IroiStatusLight>> lights;
    };

    class IroiFxPanel final : public juce::Component
    {
    public:
        explicit IroiFxPanel(DexedAudioProcessor& processor)
            : status(processor.getIroiUiState()),
              content(std::make_unique<IroiFxContent>(processor))
        {
            addAndMakeVisible(status);
            viewport.setViewedComponent(content.get(), false);
            viewport.setScrollBarsShown(true, false);
            viewport.setScrollOnDragEnabled(true);
            addAndMakeVisible(viewport);
        }

        ~IroiFxPanel() override
        {
            viewport.setViewedComponent(nullptr, false);
        }

        void paint(juce::Graphics& g) override
        {
            g.fillAll(juce::Colour(0xff171b1f));
        }

        void resized() override
        {
            auto area = getLocalBounds().reduced(8);
            status.setBounds(area.removeFromTop(52));
            area.removeFromTop(6);
            viewport.setBounds(area);
            content->setSize(viewport.getMaximumVisibleWidth(),
                             content->heightForWidth(viewport.getMaximumVisibleWidth()));
        }

    private:
        IroiFxStatusBar status;
        std::unique_ptr<IroiFxContent> content;
        juce::Viewport viewport;
    };
}

IroiFxWindow::IroiFxWindow(DexedAudioProcessor& processor)
    : juce::DocumentWindow("Iroi FX", juce::Colour(0xff20262b),
                           juce::DocumentWindow::allButtons, true)
{
    setUsingNativeTitleBar(false);
    setResizable(true, true);
    setResizeLimits(760, 620, 2000, 1600);
    setContentOwned(new IroiFxPanel(processor), true);
    centreWithSize(1120, 820);
}

void IroiFxWindow::closeButtonPressed()
{
    setVisible(false);
}
