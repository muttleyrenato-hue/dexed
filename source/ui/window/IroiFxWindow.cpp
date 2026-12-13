#include "IroiFxWindow.h"

#include "../../PluginProcessor.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <vector>

namespace
{
    constexpr int controlHeight = 92;
    constexpr int columnWidth = 126;
    const juce::Colour defaultKnobColour(0xff3f3f3f);
    const juce::Colour shiftKnobColour(0xffe34b4b);
    const juce::Colour mapKnobColour(0xff63cf78);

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
                slider.setColour(juce::Slider::rotarySliderFillColourId, defaultKnobColour);
                slider.setColour(juce::Slider::rotarySliderOutlineColourId, juce::Colour(0xff666666));
                addAndMakeVisible(slider);
                sliderAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                    state, parameterId, slider);
            }
        }

        void setKnobColour(juce::Colour colour)
        {
            if (! isChoice)
            {
                slider.setColour(juce::Slider::rotarySliderFillColourId, colour);
                slider.setColour(juce::Slider::thumbColourId, colour.brighter());
            }
        }

        void resized() override
        {
            auto area = getLocalBounds().reduced(3, 0);
            label.setBounds(area.removeFromTop(19));
            if (isChoice)
                combo.setBounds(area.reduced(5, 8).withHeight(26));
            else
                slider.setBounds(area.reduced(4, 0));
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
                          const juce::String& toggleTitle,
                          juce::Colour activeColour = defaultKnobColour)
            : title(toggleTitle)
        {
            button.setButtonText(title);
            button.setClickingTogglesState(true);
            button.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff353535));
            button.setColour(juce::TextButton::buttonOnColourId, activeColour);
            button.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
            button.setColour(juce::TextButton::textColourOnId, juce::Colours::white);
            button.onStateChange = [this] { updateButtonText(); };
            addAndMakeVisible(button);
            attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
                state, parameterId, button);
            updateButtonText();
        }

        void resized() override
        {
            auto bounds = getLocalBounds().reduced(3);
            button.setBounds(bounds.withSizeKeepingCentre(juce::jmin(104, bounds.getWidth()),
                                                           juce::jmin(32, bounds.getHeight())));
        }

    private:
        void updateButtonText()
        {
            button.setButtonText(title + (button.getToggleState() ? " On" : " Off"));
        }

        juce::String title;
        juce::TextButton button;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
    };

    class IroiActionControl final : public juce::Component
    {
    public:
        IroiActionControl(const juce::String& title, std::function<void()> action)
        {
            button.setButtonText(title);
            button.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff555555));
            button.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
            button.onClick = std::move(action);
            addAndMakeVisible(button);
        }

        void resized() override
        {
            auto bounds = getLocalBounds().reduced(3);
            button.setBounds(bounds.withSizeKeepingCentre(juce::jmin(104, bounds.getWidth()),
                                                           juce::jmin(32, bounds.getHeight())));
        }

    private:
        juce::TextButton button;
    };

    class IroiMomentaryControl final : public juce::Component, private juce::Timer
    {
    public:
        IroiMomentaryControl(juce::AudioProcessorValueTreeState& state,
                             const juce::String& parameterId,
                             const juce::String& title)
            : parameter(state.getParameter(parameterId))
        {
            jassert(parameter != nullptr);
            button.setButtonText(title);
            button.onClick = [this] { trigger(); };
            addAndMakeVisible(button);
        }

        ~IroiMomentaryControl() override
        {
            stopTimer();
            release();
        }

        void resized() override
        {
            auto bounds = getLocalBounds().reduced(3);
            button.setBounds(bounds.withSizeKeepingCentre(juce::jmin(104, bounds.getWidth()),
                                                           juce::jmin(32, bounds.getHeight())));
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
        juce::TextButton button;
        bool active = false;
    };

    class IroiFxSection final : public juce::Component
    {
    public:
        explicit IroiFxSection(const juce::String& title)
        {
            heading.setText(title, juce::dontSendNotification);
            heading.setColour(juce::Label::textColourId, juce::Colour(0xffb8b8b8));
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
            const auto visibleCount = static_cast<int>(std::count_if(
                controls.begin(), controls.end(), [](const auto& control) { return control->isVisible(); }));
            const int rows = (visibleCount + columns - 1) / columns;
            return 34 + rows * controlHeight + 6;
        }

        void resized() override
        {
            auto area = getLocalBounds().reduced(8, 0);
            heading.setBounds(area.removeFromTop(25));
            area.removeFromTop(3);
            const int columns = juce::jmax(1, area.getWidth() / columnWidth);
            const int cellWidth = area.getWidth() / columns;
            const int visibleCount = static_cast<int>(std::count_if(
                controls.begin(), controls.end(), [](const auto& control) { return control->isVisible(); }));
            const int rows = (visibleCount + columns - 1) / columns;
            const int cellHeight = rows > 0 ? area.getHeight() / rows : 0;

            int visibleIndex = 0;
            for (const auto& control : controls)
            {
                if (! control->isVisible())
                    continue;

                const int row = visibleIndex / columns;
                const int column = visibleIndex % columns;
                control->setBounds(area.getX() + column * cellWidth,
                                   area.getY() + row * cellHeight,
                                   cellWidth, cellHeight);
                ++visibleIndex;
            }
        }

        void paint(juce::Graphics& g) override
        {
            const auto bounds = getLocalBounds().toFloat();
            g.setColour(juce::Colour(0xff3f3f3f));
            g.fillRoundedRectangle(bounds, 5.0f);
            g.setColour(juce::Colour(0xff4a4a4a));
            g.drawRoundedRectangle(bounds, 5.0f, 1.0f);
        }

    private:
        juce::Label heading;
        std::vector<std::unique_ptr<juce::Component>> controls;
    };

    class IroiFxContent final : public juce::Component, private juce::Timer
    {
    public:
        explicit IroiFxContent(DexedAudioProcessor& processor,
                               std::function<void()> openV76 = {},
                               bool v76Only = false)
            : state(processor.parameters)
        {
            if (v76Only)
            {
                addV76Controls();
                return;
            }

            auto& main = addSection("Iroi controls");
            addToggle(main, "fx5_iroi_enabled", "FX");
            addToggle(main, "fx5_iroi_shift", "Shift", shiftKnobColour);
            addToggle(main, "fx5_iroi_map", "Map", mapKnobColour);
            addMomentary(main, "fx5_iroi_clear", "Clear");
            main.addControl(std::make_unique<IroiActionControl>(
                "Sync", [&processor] { processor.triggerIroiSync(); }));
            main.addControl(std::make_unique<IroiActionControl>("V76", std::move(openV76)));

            parameters = &addSection("Parameters");
            static const char* primaryIds[] = {
                "fx5_iroi_cutoff", "fx5_iroi_resonance", "fx5_iroi_tune", "fx5_iroi_res_feedback",
                "fx5_iroi_density", "fx5_iroi_repeats", "fx5_iroi_spacetime", "fx5_iroi_decay",
                "fx5_iroi_mod_level", "fx5_iroi_mod_speed"
            };
            static const char* primaryLabels[] = {
                "Filter Cutoff", "Filter Resonance", "Resonator Tune", "Resonator Feedback",
                "Echo Density", "Echo Repeats", "Ambience Space-Time", "Ambience Decay",
                "Modulation Level", "Modulation Speed"
            };
            for (size_t i = 0; i < std::size(primaryIds); ++i)
                primaryControls.push_back(addSlider(*parameters, primaryIds[i], primaryLabels[i]));

            static const char* alternateIds[] = {
                "fx5_iroi_mod_type", "fx5_iroi_filter_mode", "fx5_iroi_filter_position",
                "fx5_iroi_dissonance", "fx5_iroi_echo_filter", "fx5_iroi_auto_pan"
            };
            static const char* alternateLabels[] = {
                "Modulation Type", "Filter Mode", "Filter Position",
                "Resonator Dissonance", "Echo Filter", "Ambience Auto Pan"
            };
            for (size_t i = 0; i < std::size(alternateIds); ++i)
            {
                IroiParameterControl* control = nullptr;
                if (i == 0)
                    control = addChoice(*parameters, alternateIds[i], alternateLabels[i],
                                        { "Random", "Sine", "Ramp", "Inverse Ramp", "Square",
                                          "Sample & Hold", "Envelope Follower" });
                else if (i == 1)
                    control = addChoice(*parameters, alternateIds[i], alternateLabels[i],
                                        { "Low Pass", "High Pass", "Band Pass", "Comb" });
                else if (i == 2)
                    control = addChoice(*parameters, alternateIds[i], alternateLabels[i],
                                        { "Position 1", "Position 2", "Position 3", "Position 4" });
                else
                    control = addSlider(*parameters, alternateIds[i], alternateLabels[i]);
                control->setVisible(false);
                alternateControls.push_back(control);
            }

            auto& levels = addSection("Effect levels");
            addSlider(levels, "fx5_iroi_filter_vca", "Filter");
            addSlider(levels, "fx5_iroi_resonator_mix", "Resonator");
            addSlider(levels, "fx5_iroi_echo_mix", "Echo");
            addSlider(levels, "fx5_iroi_ambience_mix", "Ambience");

            mapping = &addSection("Modulation amounts");
            static const char* targets[] = {
                "cutoff", "resonance", "tune", "feedback", "density", "repeats", "spacetime", "decay"
            };
            static const char* labels[] = {
                "Cutoff", "Resonance", "Tune", "Feedback", "Density", "Repeats", "Space-Time", "Decay"
            };
            for (size_t i = 0; i < std::size(targets); ++i)
                mappingControls.push_back(addSlider(*mapping, "fx5_iroi_mod_" + juce::String(targets[i]),
                                                    labels[i]));
            mapping->setVisible(false);
            startTimerHz(15);
        }

        ~IroiFxContent() override { stopTimer(); }

        int heightForWidth(int width) const
        {
            int height = 0;
            for (const auto& section : sections)
                if (section->isVisible())
                    height += section->heightForWidth(width);
            return height;
        }

        void resized() override
        {
            int totalNaturalHeight = heightForWidth(getWidth());
            int y = 0;
            int visibleSections = 0;
            for (const auto& section : sections)
                if (section->isVisible())
                    ++visibleSections;

            int sectionIndex = 0;
            for (const auto& section : sections)
            {
                if (! section->isVisible())
                    continue;
                const int naturalHeight = section->heightForWidth(getWidth());
                const int height = ++sectionIndex == visibleSections
                    ? getHeight() - y
                    : static_cast<int>(std::round(
                          static_cast<double>(getHeight()) * naturalHeight / totalNaturalHeight));
                section->setBounds(0, y, getWidth(), height);
                y += height;
            }
        }

    private:
        void timerCallback() override
        {
            const auto* shiftParameter = state.getParameter("fx5_iroi_shift");
            const auto* mapParameter = state.getParameter("fx5_iroi_map");
            const bool shift = shiftParameter != nullptr && shiftParameter->getValue() >= 0.5f;
            const bool map = mapParameter != nullptr && mapParameter->getValue() >= 0.5f;
            if (shift == isShifted && map == isMapping)
                return;

            isShifted = shift;
            isMapping = map;
            for (auto* control : primaryControls)
            {
                control->setVisible(! shift);
                control->setKnobColour(shift ? shiftKnobColour : defaultKnobColour);
            }
            for (auto* control : alternateControls)
            {
                control->setVisible(shift);
                control->setKnobColour(shift ? shiftKnobColour : defaultKnobColour);
            }
            for (auto* control : mappingControls)
                control->setKnobColour(map ? mapKnobColour : defaultKnobColour);
            mapping->setVisible(map);
            setSize(getWidth(), heightForWidth(getWidth()));
        }

        IroiFxSection& addSection(const juce::String& title)
        {
            auto section = std::make_unique<IroiFxSection>(title);
            auto& result = *section;
            addAndMakeVisible(result);
            sections.push_back(std::move(section));
            return result;
        }

        IroiParameterControl* addSlider(IroiFxSection& section, const juce::String& id,
                                        const juce::String& title)
        {
            auto control = std::make_unique<IroiParameterControl>(state, id, title, juce::StringArray());
            auto* result = control.get();
            section.addControl(std::move(control));
            return result;
        }

        IroiParameterControl* addChoice(IroiFxSection& section, const juce::String& id,
                                        const juce::String& title,
                                        std::initializer_list<const char*> choiceNames)
        {
            juce::StringArray choices;
            for (const auto* choice : choiceNames)
                choices.add(choice);
            auto control = std::make_unique<IroiParameterControl>(state, id, title, std::move(choices));
            auto* result = control.get();
            section.addControl(std::move(control));
            return result;
        }

        void addToggle(IroiFxSection& section, const juce::String& id, const juce::String& title,
                       juce::Colour activeColour = defaultKnobColour)
        {
            section.addControl(std::make_unique<IroiToggleControl>(state, id, title, activeColour));
        }

        void addMomentary(IroiFxSection& section, const juce::String& id, const juce::String& title)
        {
            section.addControl(std::make_unique<IroiMomentaryControl>(state, id, title));
        }

        void addV76Controls()
        {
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

        juce::AudioProcessorValueTreeState& state;
        std::vector<std::unique_ptr<IroiFxSection>> sections;
        IroiFxSection* parameters = nullptr;
        IroiFxSection* mapping = nullptr;
        std::vector<IroiParameterControl*> primaryControls;
        std::vector<IroiParameterControl*> alternateControls;
        std::vector<IroiParameterControl*> mappingControls;
        bool isShifted = false;
        bool isMapping = false;
    };

    class IroiV76Window final : public juce::DocumentWindow
    {
    public:
        explicit IroiV76Window(DexedAudioProcessor& processor)
            : juce::DocumentWindow("Iroi V76", juce::Colour(0xff20262b),
                                   juce::DocumentWindow::allButtons, true)
        {
            setUsingNativeTitleBar(false);
            setResizable(true, true);
            setResizeLimits(560, 260, 1400, 900);
            getConstrainer()->setFixedAspectRatio(900.0 / 380.0);
            setContentOwned(new IroiFxContent(processor, {}, true), true);
            centreWithSize(900, 380);
        }

        void closeButtonPressed() override { setVisible(false); }
    };

    class IroiFxPanel final : public juce::Component
    {
    public:
        explicit IroiFxPanel(DexedAudioProcessor& processor)
            : content(std::make_unique<IroiFxContent>(
                  processor, [this, &processor] { showV76Window(processor); }))
        {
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
            g.fillAll(juce::Colour(0xff252525));
        }

        void resized() override
        {
            viewport.setBounds(getLocalBounds());
            const int contentWidth = viewport.getMaximumVisibleWidth();
            content->setSize(contentWidth, viewport.getHeight());
        }

    private:
        void showV76Window(DexedAudioProcessor& processor)
        {
            if (v76Window == nullptr)
                v76Window = std::make_unique<IroiV76Window>(processor);

            v76Window->setVisible(true);
            v76Window->toFront(true);
        }

        std::unique_ptr<IroiFxContent> content;
        juce::Viewport viewport;
        std::unique_ptr<IroiV76Window> v76Window;
    };
}

std::unique_ptr<juce::Component> makeIroiFxPanel(DexedAudioProcessor& processor)
{
    return std::make_unique<IroiFxPanel>(processor);
}

IroiFxWindow::IroiFxWindow(DexedAudioProcessor& processor)
    : juce::DocumentWindow("Iroi FX", juce::Colour(0xff20262b),
                           juce::DocumentWindow::allButtons, true)
{
    setUsingNativeTitleBar(false);
    setResizable(true, true);
    setResizeLimits(620, 356, 1600, 918);
    getConstrainer()->setFixedAspectRatio(900.0 / 516.0);
    setContentOwned(new IroiFxPanel(processor), true);
    centreWithSize(900, 516);
}

void IroiFxWindow::closeButtonPressed()
{
    setVisible(false);
}
