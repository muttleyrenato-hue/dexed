#include "FilterEditorComponent.h"
#include "DXLookNFeel.h"

#include <sst/filters/FilterConfiguration.h>
#include "../parameter/Model.h"
#include <algorithm>
#include <string>

namespace
{
constexpr auto filterTypeID = "surge_filter_type";
constexpr auto filterSubtypeID = "surge_filter_subtype";
constexpr auto filterDriveID = "surge_filter_drive";
constexpr auto filterKeytrackID = "surge_filter_keytrack";
constexpr auto filterEnvelopeDepthID = "surge_filter_env_depth";

std::string subtypeName(int type, int subtype)
{
    using namespace sst::filters;
    switch (static_cast<FilterType>(type)) {
    case fut_lpmoog:
    case fut_diode:
        return fut_ldr_subtypes[subtype];
    case fut_notch12:
    case fut_notch24:
    case fut_apf:
        return fut_notch_subtypes[subtype];
    case fut_comb_pos:
    case fut_comb_neg:
        return fut_comb_subtypes[subtype];
    case fut_vintageladder:
        return fut_vintageladder_subtypes[subtype];
    case fut_obxd_2pole_lp:
    case fut_obxd_2pole_hp:
    case fut_obxd_2pole_n:
    case fut_obxd_2pole_bp:
        return fut_obxd_2p_subtypes[subtype];
    case fut_obxd_4pole:
        return fut_obxd_4p_subtypes[subtype];
    case fut_k35_lp:
    case fut_k35_hp:
        return fut_k35_subtypes[subtype];
    case fut_cutoffwarp_lp:
    case fut_cutoffwarp_hp:
    case fut_cutoffwarp_n:
    case fut_cutoffwarp_bp:
    case fut_cutoffwarp_ap:
    case fut_resonancewarp_lp:
    case fut_resonancewarp_hp:
    case fut_resonancewarp_n:
    case fut_resonancewarp_bp:
    case fut_resonancewarp_ap:
        return std::string(fut_nlf_subtypes[subtype & 3]) + " " +
               fut_nlf_saturators[(subtype >> 2) & 3];
    case fut_tripole:
        return std::string(fut_tripole_subtypes[subtype & 3]) + " " +
               fut_tripole_output_stage[(subtype >> 2) & 3];
    case fut_cytomic_svf:
    case fut_obxd_xpander:
        return "t/k";
    case fut_cytomic_cascade_lp:
    case fut_cytomic_cascade_hp:
    case fut_cytomic_cascade_bp:
    case fut_cytomic_cascade_n:
    case fut_cytomic_cascade_pk:
    case fut_cytomic_cascade_ap:
        return fut_cytomic_cascade_subtypes[subtype];
    case fut_none:
        return "None";
    case fut_lp12:
    case fut_lp24:
    case fut_bp24:
    case fut_hp12:
    case fut_hp24:
    case fut_SNH:
        return fut_def_subtypes[subtype];
    case fut_bp12:
        return fut_bp12_subtypes[subtype];
    case num_filter_types:
        break;
    }
    return "None";
}

float normalizedCutoffToHz(float value)
{
    constexpr float minimum = 60.0f;
    constexpr float maximum = 19000.0f;
    constexpr float rolloff = 19.0f;
    const float normalized = std::clamp(value, 0.0f, 1.0f);
    return ((std::exp(normalized * std::log(rolloff + 1.0f)) - 1.0f) / rolloff) *
           (maximum - minimum) + minimum;
}

float hzToNormalizedCutoff(float value)
{
    constexpr float minimum = 60.0f;
    constexpr float maximum = 19000.0f;
    constexpr float rolloff = 19.0f;
    const float normalizedHz =
        (std::clamp(value, minimum, maximum) - minimum) / (maximum - minimum) * rolloff + 1.0f;
    return std::log(normalizedHz) / std::log(rolloff + 1.0f);
}
}

FilterEditorComponent::FilterEditorComponent(juce::AudioProcessorValueTreeState& state)
    : parameters(state)
{
    for (int type = 0; type < sst::filters::num_filter_types; ++type)
        filterType.addItem(sst::filters::filter_type_names[type], type + 1);
    addAndMakeVisible(filterType);
    addAndMakeVisible(filterSubtype);

    typeLabel.setText("Filter type", juce::dontSendNotification);
    subtypeLabel.setText("Subtype", juce::dontSendNotification);
    typeLabel.setJustificationType(juce::Justification::centred);
    subtypeLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(typeLabel);
    addAndMakeVisible(subtypeLabel);

    const std::array<juce::String, 5> names {
        "Cutoff", "Resonance", "Drive", "Keytrack", "Carrier Env"
    };
    for (size_t i = 0; i < sliders.size(); ++i) {
        sliderLabels[i].setText(names[i], juce::dontSendNotification);
        sliderLabels[i].setJustificationType(juce::Justification::centred);
        addAndMakeVisible(sliderLabels[i]);
        sliders[i].setSliderStyle(juce::Slider::RotaryVerticalDrag);
        sliders[i].setTextBoxStyle(juce::Slider::TextBoxBelow, false, 88, 20);
        addAndMakeVisible(sliders[i]);
    }
    sliders[0].textFromValueFunction = [](double value) {
        const auto hz = normalizedCutoffToHz(static_cast<float>(value));
        return hz >= 1000.0f ? juce::String(hz / 1000.0f, 2) + " kHz"
                              : juce::String(hz, 0) + " Hz";
    };
    sliders[0].valueFromTextFunction = [](const juce::String& text) {
        auto value = text.getFloatValue();
        if (text.endsWithIgnoreCase("kHz") || text.endsWithIgnoreCase("k"))
            value *= 1000.0f;
        return hzToNormalizedCutoff(value);
    };

    typeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        parameters, filterTypeID, filterType);
    updateSubtypeChoices(static_cast<int>(
        parameters.getRawParameterValue(filterTypeID)->load() + 0.5f));
    parameters.addParameterListener(filterTypeID, this);

    cutoffAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        parameters, IDs::cutoff.name, sliders[0]);
    resonanceAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        parameters, IDs::resonance.name, sliders[1]);
    driveAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        parameters, filterDriveID, sliders[2]);
    keytrackAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        parameters, filterKeytrackID, sliders[3]);
    envelopeDepthAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        parameters, filterEnvelopeDepthID, sliders[4]);
}

FilterEditorComponent::~FilterEditorComponent()
{
    cancelPendingUpdate();
    parameters.removeParameterListener(filterTypeID, this);
}

void FilterEditorComponent::paint(juce::Graphics& graphics)
{
    DXLookNFeel::drawHardwarePanel(graphics, getLocalBounds().toFloat(), 0x6300u);
    graphics.setColour(juce::Colour(0xff00e5a8));
    graphics.setFont(juce::Font(juce::FontOptions().withHeight(20.0f).withStyle("Bold")));
    graphics.drawText("SURGE XT FILTER", 20, 12, getWidth() - 40, 28,
                      juce::Justification::centred);
}

void FilterEditorComponent::resized()
{
    const auto width = getWidth();
    typeLabel.setBounds(40, 55, 330, 22);
    filterType.setBounds(40, 78, 330, 28);
    subtypeLabel.setBounds(width - 370, 55, 330, 22);
    filterSubtype.setBounds(width - 370, 78, 330, 28);

    const int sliderWidth = 138;
    const int gap = (width - 5 * sliderWidth) / 6;
    for (int i = 0; i < 5; ++i) {
        const int x = gap + i * (sliderWidth + gap);
        sliderLabels[i].setBounds(x, 152, sliderWidth, 24);
        sliders[i].setBounds(x, 178, sliderWidth, 148);
    }
}

void FilterEditorComponent::parameterChanged(const juce::String&, float newValue)
{
    pendingFilterType.store(static_cast<int>(newValue + 0.5f), std::memory_order_relaxed);
    triggerAsyncUpdate();
}

void FilterEditorComponent::handleAsyncUpdate()
{
    updateSubtypeChoices(pendingFilterType.load(std::memory_order_relaxed));
}

void FilterEditorComponent::updateSubtypeChoices(int selectedType)
{
    selectedType = std::clamp(selectedType, 0, static_cast<int>(sst::filters::num_filter_types) - 1);
    subtypeAttachment.reset();
    filterSubtype.clear(juce::dontSendNotification);

    const int count = sst::filters::fut_subcount[selectedType];
    const int itemCount = std::max(1, count);
    for (int subtype = 0; subtype < itemCount; ++subtype)
        filterSubtype.addItem(subtypeName(selectedType, subtype), subtype + 1);

    auto* parameter = parameters.getParameter(filterSubtypeID);
    const int maxSubtype = std::max(0, count - 1);
    const auto current = static_cast<int>(
        parameters.getRawParameterValue(filterSubtypeID)->load() + 0.5f);
    if (current > maxSubtype)
        parameter->setValueNotifyingHost(parameter->convertTo0to1(static_cast<float>(maxSubtype)));

    subtypeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        parameters, filterSubtypeID, filterSubtype);
}
