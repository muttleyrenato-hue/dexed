
#include "Model.h"
#include "PluginProcessor.h"
#include "../debugger/Logger.h"
#include <sst/waveshapers/WaveshaperConfiguration.h>
#include <sst/filters/FilterConfiguration.h>
#include <array>
#include <cmath>
#include <string>
#include <tuple>

class ParameterDx : public juce::AudioParameterInt {
public:
    ParameterDx(const MetaParameterID &paramID, int steps)
        : juce::AudioParameterInt(paramID.parameter(), paramID.displayName(),
                                  -paramID.displayOffset, steps - paramID.displayOffset, 0) {
    }
};

class ParameterCallback : public juce::AudioProcessorParameter::Listener {
    juce::RangedAudioParameter &parameter;
    const std::function<void(float)> func;

public:
    ParameterCallback(juce::RangedAudioParameter &parameter, const std::function<void(float)> funcIn) :
        parameter(parameter), func(funcIn) {
        parameter.addListener(this);
    }

    ~ParameterCallback() override {
        parameter.removeListener(this);
    }

    void parameterValueChanged (int parameterIndex, float newValue) override {
        func(parameter.convertFrom0to1(newValue));
    }

    void parameterGestureChanged (int parameterIndex, bool gestureIsStarting) override {
    }
};

juce::String getBreakpointLabel(int value) {
    juce::StringArray breakNames = {"A", "A#", "B", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#"};
    String ret;
    ret << breakNames[value%12] << (value+9) / 12 - 1;
    return ret;
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout params;

    params.add(std::make_unique<juce::AudioParameterFloat> (
        IDs::output.parameter(),
        "Output",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f),
        1.0f));

    params.add(std::make_unique<juce::AudioParameterFloat> (
        IDs::cutoff.parameter(),
        "Cutoff",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f),
        1.0f));

    params.add(std::make_unique<juce::AudioParameterFloat> (
        IDs::resonance.parameter(),
        "Resonance",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f),
        0.0f));

    juce::StringArray filterTypeChoices;
    for (const auto& name : sst::filters::filter_type_names)
        filterTypeChoices.add(name);
    params.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("surge_filter_type", 1), "Filter Type",
        filterTypeChoices, sst::filters::fut_obxd_4pole));
    params.add(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID("surge_filter_subtype", 1), "Filter Subtype",
        0, 14, sst::filters::st_obxd4pole_24dB));
    params.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("surge_filter_drive", 1), "Filter Drive",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f));
    params.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("surge_filter_keytrack", 1), "Filter Keytrack",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f));
    params.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("surge_filter_env_depth", 1), "Filter Envelope Depth",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f));

    // DX7 EMULATED PARAMETERS
    // --------------------------------------------------------------------------------------------------
    // GLOBAL PARAMETERS
    // -------------------------------------------

    params.add(std::make_unique<AudioParameterInt>(IDs::algorithm.parameter(), IDs::algorithm.displayName(), 1, 32, 1));
    params.add(std::make_unique<ParameterDx>(IDs::feedback, 7));
    params.add(std::make_unique<ParameterDx>(IDs::lfoRate, 99));
    params.add(std::make_unique<ParameterDx>(IDs::lfoDelay, 99));
    params.add(std::make_unique<ParameterDx>(IDs::lfoPmDepth, 99));
    params.add(std::make_unique<ParameterDx>(IDs::lfoAmpDepth, 99));
    params.add(std::make_unique<AudioParameterBool>(IDs::lfoKeySync.parameter(), IDs::lfoKeySync.displayName(), false));
    params.add(std::make_unique<AudioParameterBool>(IDs::oscKeySync.parameter(), IDs::oscKeySync.displayName(), false));

    juce::StringArray lfoWaveformChoices = { "TRIANGLE", "SAW DOWN", "SAW UP", "SQUARE", "SINE", "S&HOLD" };
    params.add(std::make_unique<AudioParameterChoice>(IDs::lfoWaveform.parameter(), IDs::lfoWaveform.displayName(), lfoWaveformChoices, 0));
    params.add(std::make_unique<ParameterDx>(IDs::transpose, 48));
    params.add(std::make_unique<ParameterDx>(IDs::pitchModSens, 7));

    params.add(std::make_unique<AudioParameterBool>(IDs::monoMode.parameter(), IDs::monoMode.displayName(), false));
    params.add(std::make_unique<juce::AudioParameterFloat> (
        IDs::masterTuneAdj.parameter(),
        "Master Tune Adj",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f),
        static_cast<float>(12.0 * std::log2(432.0 / 440.0))));

    for (int i=0;i<4;i++) {
        params.add(std::make_unique<ParameterDx>(IDs::pitchEgRate.idx(i), 99));
        params.add(std::make_unique<ParameterDx>(IDs::pitchEgLevel.idx(i), 99));
    }

    // OPERATOR PARAMETERS
    // -------------------------------------------

    for (int i=0;i<6;i++) {
        juce::String opName = "Op" + juce::String(i+1);
        auto group = std::make_unique<juce::AudioProcessorParameterGroup>(opName, opName, "|");
        int opTarget = (5-i) * 21;

        for (int j=0; j<4; j++) {
            group->addChild(std::make_unique<ParameterDx>(IDs::egRate.op(i).idx(j), 99));
            group->addChild(std::make_unique<ParameterDx>(IDs::egLevel.op(i).idx(j), 99));
        }

        group->addChild(std::make_unique<AudioParameterBool>(IDs::mode.op(i).parameter(), IDs::mode.op(i).displayName(), false));
        group->addChild(std::make_unique<ParameterDx>(IDs::frequencyCoarse.op(i), 31));
        group->addChild(std::make_unique<ParameterDx>(IDs::frequencyFine.op(i), 99));
        group->addChild(std::make_unique<ParameterDx>(IDs::detune.op(i), 14));
        group->addChild(std::make_unique<AudioParameterInt>(IDs::breakpoint.op(i).parameter(),
            IDs::breakpoint.op(i).displayName(), 0, 99, 0, "",
            [](int value, int maximumStringLength) {
                    return getBreakpointLabel(value);
            }, nullptr));
        group->addChild(std::make_unique<ParameterDx>(IDs::lScaleDepth.op(i), 99));
        group->addChild(std::make_unique<ParameterDx>(IDs::rScaleDepth.op(i), 99));

        juce::StringArray keyScaleChoices = { "-LN", "-EX", "+EX", "+LN" };
        group->addChild(std::make_unique<AudioParameterChoice>(IDs::lKeyScale.op(i).parameter(), IDs::lKeyScale.op(i).displayName(), keyScaleChoices, 0));
        group->addChild(std::make_unique<AudioParameterChoice>(IDs::rKeyScale.op(i).parameter(), IDs::rKeyScale.op(i).displayName(), keyScaleChoices, 0));

        group->addChild(std::make_unique<ParameterDx>(IDs::rateScaling.op(i), 7));
        group->addChild(std::make_unique<ParameterDx>(IDs::ampModeSens.op(i), 3));
        group->addChild(std::make_unique<ParameterDx>(IDs::keyVelocity.op(i), 7));
        group->addChild(std::make_unique<AudioParameterBool>(IDs::on.op(i).parameter(), opName + " switch", true));
        group->addChild(std::make_unique<ParameterDx>(IDs::outputLevel.op(i), 99));

        params.add(std::move(group));
    }

    params.add(std::make_unique<ParameterDx>(IDs::pitchBendUp, 48));
    params.add(std::make_unique<ParameterDx>(IDs::pitchBendDown, 48));
    params.add(std::make_unique<ParameterDx>(IDs::pitchBendStep, 12));

    // Modulation parameters (wheel, foot, breath, aftertouch)
    params.add(std::make_unique<ParameterDx>(IDs::modWheel, 99));
    params.add(std::make_unique<AudioParameterBool>(IDs::modWheelPitch.parameter(), IDs::modWheelPitch.displayName(), false));
    params.add(std::make_unique<AudioParameterBool>(IDs::modWheelAmp.parameter(), IDs::modWheelAmp.displayName(), false));
    params.add(std::make_unique<AudioParameterBool>(IDs::modWheelEgBias.parameter(), IDs::modWheelEgBias.displayName(), false));

    params.add(std::make_unique<ParameterDx>(IDs::modFoot, 99));
    params.add(std::make_unique<AudioParameterBool>(IDs::modFootPitch.parameter(), IDs::modFootPitch.displayName(), false));
    params.add(std::make_unique<AudioParameterBool>(IDs::modFootAmp.parameter(), IDs::modFootAmp.displayName(), false));
    params.add(std::make_unique<AudioParameterBool>(IDs::modFootEgBias.parameter(), IDs::modFootEgBias.displayName(), false));

    params.add(std::make_unique<ParameterDx>(IDs::modBreath, 99));
    params.add(std::make_unique<AudioParameterBool>(IDs::modBreathPitch.parameter(), IDs::modBreathPitch.displayName(), false));
    params.add(std::make_unique<AudioParameterBool>(IDs::modBreathAmp.parameter(), IDs::modBreathAmp.displayName(), false));
    params.add(std::make_unique<AudioParameterBool>(IDs::modBreathEgBias.parameter(), IDs::modBreathEgBias.displayName(), false));

    params.add(std::make_unique<ParameterDx>(IDs::modAftertouch, 99));
    params.add(std::make_unique<AudioParameterBool>(IDs::modAftertouchPitch.parameter(), IDs::modAftertouchPitch.displayName(), false));
    params.add(std::make_unique<AudioParameterBool>(IDs::modAftertouchAmp.parameter(), IDs::modAftertouchAmp.displayName(), false));
    params.add(std::make_unique<AudioParameterBool>(IDs::modAftertouchEgBias.parameter(), IDs::modAftertouchEgBias.displayName(), false));

    params.add(std::make_unique<AudioParameterBool>(IDs::transposeTuningScale.parameter(), IDs::transposeTuningScale.displayName(), false));
    params.add(std::make_unique<AudioParameterBool>(IDs::glissando.parameter(), IDs::glissando.displayName(), false));
    params.add(std::make_unique<ParameterDx>(IDs::portamentoTm, 99));

    juce::StringArray engineTypeChoices = { "Modern (24-bit)", "Mark I", "OPL Series" };
    params.add(std::make_unique<AudioParameterChoice>(IDs::engineType.parameter(), IDs::engineType.displayName(), engineTypeChoices, 0));

    juce::StringArray waveshaperChoices;
    for (int i = 0; i < static_cast<int>(sst::waveshapers::WaveshaperType::n_ws_types); ++i)
        waveshaperChoices.add(sst::waveshapers::wst_names[i]);
    params.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID(IDs::wsType.toString(), 1), "Waveshaper Type", waveshaperChoices, 1));
    params.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID(IDs::wsDrive.toString(), 1), "Waveshaper Drive",
        juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f), 1.0f));
    params.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID(IDs::wsModulation.toString(), 1), "Waveshaper Modulation",
        juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f), 1.0f));
    params.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID(IDs::wsBias.toString(), 1), "Waveshaper Bias",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f));
    juce::NormalisableRange<float> wsCutoffRange(20.0f, 20000.0f, 1.0f);
    wsCutoffRange.setSkewForCentre(1000.0f);
    params.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID(IDs::wsLowCut.toString(), 1), "Waveshaper Low Cut",
        wsCutoffRange, 20.0f));
    params.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID(IDs::wsHighCut.toString(), 1), "Waveshaper High Cut",
        wsCutoffRange, 20000.0f));

    params.add(std::make_unique<ParameterDx>(IDs::pitchRangeUp, 48));
    params.add(std::make_unique<ParameterDx>(IDs::pitchRangeDown, 48));
    params.add(std::make_unique<ParameterDx>(IDs::pitchStep, 12));

    auto addIroiFloat = [&params](const char* id, const char* name, float minimum, float maximum, float initial)
    {
        params.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID(id, 1), name,
            juce::NormalisableRange<float>(minimum, maximum, 0.001f), initial));
    };
    auto addIroiBool = [&params](const char* id, const char* name, bool initial)
    {
        params.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID(id, 1), name, initial));
    };
    auto addIroiChoice = [&params](const char* id, const char* name, juce::StringArray choices, int initial)
    {
        params.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID(id, 1), name, choices, initial));
    };

    addIroiBool("fx5_iroi_enabled", "Iroi Enabled", false);

    const std::array<std::tuple<const char*, const char*, float>, 10> iroiMainParams {{
        { "cutoff", "Iroi Filter Cutoff", 1.0f },
        { "resonance", "Iroi Filter Resonance", 0.0f },
        { "tune", "Iroi Resonator Tune", 0.5f },
        { "mod_level", "Iroi Modulation Level", 0.0f },
        { "res_feedback", "Iroi Resonator Feedback", 0.0f },
        { "mod_speed", "Iroi Modulation Speed", 0.5f },
        { "density", "Iroi Echo Density", 0.5f },
        { "spacetime", "Iroi Ambience Space-Time", 0.8f },
        { "repeats", "Iroi Echo Repeats", 0.0f },
        { "decay", "Iroi Ambience Decay", 0.5f }
    }};
    for (const auto& parameter : iroiMainParams)
    {
        const auto id = std::string("fx5_iroi_") + std::get<0>(parameter);
        addIroiFloat(id.c_str(), std::get<1>(parameter), 0.0f, 1.0f, std::get<2>(parameter));
    }

    const std::array<std::tuple<const char*, const char*, float>, 4> iroiMixParams {{
        { "filter_vca", "Iroi Filter Level", 1.0f },
        { "resonator_mix", "Iroi Resonator Level", 0.0f },
        { "echo_mix", "Iroi Echo Level", 0.0f },
        { "ambience_mix", "Iroi Ambience Level", 0.0f }
    }};
    for (const auto& parameter : iroiMixParams)
    {
        const auto id = std::string("fx5_iroi_") + std::get<0>(parameter);
        addIroiFloat(id.c_str(), std::get<1>(parameter), 0.0f, 1.0f, std::get<2>(parameter));
    }

    addIroiChoice("fx5_iroi_map_mode", "Iroi Mapping Mode",
                  { "Random", "CV", "Modulation" }, 2);
    addIroiBool("fx5_iroi_shift", "Iroi Shift", false);
    addIroiBool("fx5_iroi_random", "Iroi Random", false);
    addIroiBool("fx5_iroi_map", "Iroi Map", false);
    addIroiBool("fx5_iroi_clear", "Iroi Clear", false);
    addIroiFloat("fx5_iroi_slew", "Iroi Random Slew", 0.0f, 10.0f, 0.3f);

    addIroiChoice("fx5_iroi_mod_type", "Iroi Modulation Type",
                  { "Random", "Sine", "Ramp", "Inverse Ramp", "Square", "Sample & Hold", "Envelope Follower" }, 0);
    addIroiChoice("fx5_iroi_filter_mode", "Iroi Filter Mode",
                  { "Low Pass", "High Pass", "Band Pass", "Comb" }, 0);
    addIroiChoice("fx5_iroi_filter_position", "Iroi Filter Position",
                  { "Position 1", "Position 2", "Position 3", "Position 4" }, 0);
    addIroiFloat("fx5_iroi_dissonance", "Iroi Resonator Dissonance", 0.0f, 1.0f, 0.0f);
    addIroiFloat("fx5_iroi_echo_filter", "Iroi Echo Filter", 0.0f, 1.0f, 0.5f);
    addIroiFloat("fx5_iroi_auto_pan", "Iroi Ambience Auto Pan", 0.0f, 1.0f, 0.5f);

    static const char* iroiTargets[] = {
        "cutoff", "resonance", "tune", "feedback", "density", "repeats", "spacetime", "decay"
    };
    for (size_t index = 0; index < std::size(iroiTargets); ++index)
    {
        const char* target = iroiTargets[index];
        const float modDefault = index == 0 ? 0.5f : 0.0f;
        const float cvDefault = (index == 0 || index == 2 || index == 4 || index == 6) ? 1.0f : 0.0f;
        addIroiFloat((std::string("fx5_iroi_mod_") + target).c_str(),
                     (std::string("Iroi Mod Amount ") + target).c_str(), 0.0f, 1.0f, modDefault);
        addIroiFloat((std::string("fx5_iroi_cv_") + target).c_str(),
                     (std::string("Iroi CV Amount ") + target).c_str(), 0.0f, 1.0f, cvDefault);
        addIroiFloat((std::string("fx5_iroi_rnd_") + target).c_str(),
                     (std::string("Iroi Random Amount ") + target).c_str(), 0.0f, 1.0f, 0.5f);
    }
    addIroiFloat("fx5_iroi_rnd_mod_level", "Iroi Random Amount Modulation Level", 0.0f, 1.0f, 0.5f);
    addIroiFloat("fx5_iroi_rnd_mod_speed", "Iroi Random Amount Modulation Speed", 0.0f, 1.0f, 0.5f);

    static const char* iroiCvInputs[] = { "filter", "resonator", "echo", "ambience" };
    for (const char* input : iroiCvInputs)
        addIroiFloat((std::string("fx5_iroi_cv_input_") + input).c_str(),
                     (std::string("Iroi CV Input ") + input).c_str(), -0.5f, 1.0f, 0.0f);

    addIroiBool("fx5_iroi_v76_bypass", "Iroi V76 Bypass", false);
    addIroiFloat("fx5_iroi_v76_drive", "Iroi V76 Drive", 0.0f, 1.0f, 0.5f);
    addIroiFloat("fx5_iroi_v76_asymmetry", "Iroi V76 Asymmetry", 0.0f, 1.0f, 0.5f);
    addIroiFloat("fx5_iroi_v76_character", "Iroi V76 Character", 0.0f, 1.0f, 0.5f);
    addIroiFloat("fx5_iroi_v76_sag", "Iroi V76 Sag", 0.0f, 1.0f, 0.5f);
    addIroiFloat("fx5_iroi_v76_hf_resonance", "Iroi V76 HF Resonance", 0.0f, 1.0f, 0.5f);
    addIroiFloat("fx5_iroi_v76_feedback", "Iroi V76 Feedback", 0.0f, 1.0f, 0.5f);
    addIroiFloat("fx5_iroi_v76_hysteresis", "Iroi V76 Hysteresis", 0.0f, 1.0f, 0.5f);
    addIroiChoice("fx5_iroi_v76_low_cut", "Iroi V76 Low Cut", { "Off", "80 Hz", "300 Hz" }, 1);
    addIroiFloat("fx5_iroi_v76_input_db", "Iroi V76 Input Gain", -24.0f, 24.0f, 0.0f);
    addIroiFloat("fx5_iroi_v76_output_db", "Iroi V76 Output Gain", -24.0f, 24.0f, 0.0f);
    addIroiBool("fx5_iroi_v76_auto_gain", "Iroi V76 Auto Gain", true);

    return params;
}

DexedApvts::DexedApvts(juce::AudioProcessor& processorToConnectTo, juce::UndoManager* undoManagerToUse) :
 juce::AudioProcessorValueTreeState (processorToConnectTo, undoManagerToUse, IDs::parameters,
        createParameterLayout()) {
    rootVt = ValueTree(IDs::root);
    rootVt.addChild(state, -1, nullptr);
    rootVt.setProperty(IDs::version, "1.1.0", nullptr);

    juce::ValueTree profile { IDs::profile, {} };
    juce::ValueTree midiCCMappings { IDs::midiCCMappings, {} };
    profile.addChild(midiCCMappings, -1, nullptr);

    rootVt.addChild(profile, -1, nullptr);
}

void DexedApvts::mapTo(juce::String paramId, const std::function<void(float)> &func) {
    juce::RangedAudioParameter *parameter = getParameter(paramId);
    if ( parameter != nullptr ) {
        callbacks.push_back(std::make_unique<ParameterCallback>(*parameter, func));
    } else {
        // Parameter not found, should not happen
        jassert (false);
    }
}

