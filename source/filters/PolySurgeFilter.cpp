#include "PolySurgeFilter.h"

#include <algorithm>
#include <cmath>

namespace
{
float readParameter(const std::atomic<float>* parameter, float defaultValue)
{
    return parameter == nullptr ? defaultValue : parameter->load(std::memory_order_relaxed);
}

float cutoffHz(float normalized)
{
    constexpr float minimum = 60.0f;
    constexpr float maximum = 19000.0f;
    constexpr float rolloff = 19.0f;
    const float value = std::clamp(normalized, 0.0f, 1.0f);
    return ((std::exp(value * std::log(rolloff + 1.0f)) - 1.0f) / rolloff) *
           (maximum - minimum) + minimum;
}
}

void PolySurgeFilter::FilterUnit::reset()
{
    for (int lane = 0; lane < voicesPerUnit; ++lane)
        resetVoice(lane);

    std::fill(std::begin(state.R), std::end(state.R), SIMD_MM(setzero_ps)());
    std::fill(std::begin(state.C), std::end(state.C), SIMD_MM(setzero_ps)());
    std::fill(std::begin(state.dC), std::end(state.dC), SIMD_MM(setzero_ps)());
}

void PolySurgeFilter::FilterUnit::resetVoice(int lane)
{
    std::fill(delayBuffers[lane].begin(), delayBuffers[lane].end(), 0.0f);
    state.DB[lane] = delayBuffers[lane].data();
    state.active[lane] = 0;
    state.WP[lane] = 0;

    alignas(16) float registers[4];
    for (auto& reg : state.R) {
        SIMD_MM(store_ps)(registers, reg);
        registers[lane] = 0.0f;
        reg = SIMD_MM(load_ps)(registers);
    }
    for (auto& coeff : state.C) {
        SIMD_MM(store_ps)(registers, coeff);
        registers[lane] = 0.0f;
        coeff = SIMD_MM(load_ps)(registers);
    }
    for (auto& delta : state.dC) {
        SIMD_MM(store_ps)(registers, delta);
        registers[lane] = 0.0f;
        delta = SIMD_MM(load_ps)(registers);
    }
}

PolySurgeFilter::PolySurgeFilter()
{
    for (auto& unit : units)
        unit.reset();
}

void PolySurgeFilter::setParameters(std::atomic<float>* cutoffParameter,
                                    std::atomic<float>* resonanceParameter,
                                    std::atomic<float>* typeParameter,
                                    std::atomic<float>* subtypeParameter,
                                    std::atomic<float>* driveParameter,
                                    std::atomic<float>* keytrackParameter,
                                    std::atomic<float>* envelopeDepthParameter)
{
    cutoff = cutoffParameter;
    resonance = resonanceParameter;
    type = typeParameter;
    subtype = subtypeParameter;
    drive = driveParameter;
    keytrack = keytrackParameter;
    envelopeDepth = envelopeDepthParameter;
}

void PolySurgeFilter::prepareToPlay(double newSampleRate)
{
    sampleRate = static_cast<float>(newSampleRate);
    for (auto& maker : coefficientMakers) {
        maker.Reset();
        maker.setSampleRateAndBlockSize(sampleRate, N);
    }
    for (auto& unit : units)
        unit.reset();
    lastType = -1;
    lastSubtype = -1;
}

void PolySurgeFilter::resetVoice(int voice)
{
    if (voice < 0 || voice >= voiceCount)
        return;

    units[voice / voicesPerUnit].resetVoice(voice % voicesPerUnit);
    coefficientMakers[voice].Reset();
    coefficientMakers[voice].setSampleRateAndBlockSize(sampleRate, N);
}

void PolySurgeFilter::processBlock(float* const* voiceBuffers, const int* midiNotes,
                                  const float* carrierEnvelopes, const bool* activeVoices,
                                  int sampleCount)
{
    const auto typeValue = static_cast<int>(readParameter(type, sst::filters::fut_obxd_4pole) + 0.5f);
    const auto filterType = static_cast<sst::filters::FilterType>(
        std::clamp(typeValue, 0, static_cast<int>(sst::filters::num_filter_types) - 1));
    const auto subtypeCount = sst::filters::fut_subcount[filterType];
    const auto subtypeValue = static_cast<int>(readParameter(subtype, 0.0f) + 0.5f);
    const auto filterSubtype = static_cast<sst::filters::FilterSubType>(
        subtypeCount == 0 ? 0 : std::clamp(subtypeValue, 0, subtypeCount - 1));

    if (typeValue != lastType || static_cast<int>(filterSubtype) != lastSubtype) {
        for (auto& unit : units)
            unit.reset();
        for (auto& maker : coefficientMakers) {
            maker.Reset();
            maker.setSampleRateAndBlockSize(sampleRate, N);
        }
        lastType = typeValue;
        lastSubtype = static_cast<int>(filterSubtype);
    }

    const auto filter = sst::filters::GetQFPtrFilterUnit(filterType, filterSubtype);
    if (filter == nullptr)
        return;

    const float baseCutoff = cutoffHz(readParameter(cutoff, 1.0f));
    const float res = std::clamp(readParameter(resonance, 0.0f), 0.0f, 1.0f);
    const float inputDrive = std::clamp(readParameter(drive, 0.0f), 0.0f, 1.0f);
    const float keytrackAmount = std::clamp(readParameter(keytrack, 0.0f), 0.0f, 1.0f);
    const float envelopeAmount = std::clamp(readParameter(envelopeDepth, 0.0f), 0.0f, 1.0f);
    const float driveGain = 1.0f + inputDrive * 15.0f;
    const float driveNormalization = std::tanh(driveGain);

    for (int unitIndex = 0; unitIndex < unitCount; ++unitIndex) {
        auto& unit = units[unitIndex];

        for (int lane = 0; lane < voicesPerUnit; ++lane) {
            const int voice = unitIndex * voicesPerUnit + lane;
            const bool active = activeVoices[voice];
            unit.state.active[lane] = active ? -1 : 0;
            if (!active)
                continue;

            const float trackedSemitones =
                keytrackAmount * static_cast<float>(midiNotes[voice] - 69);
            const float envelopeSemitones =
                envelopeAmount * 48.0f * std::clamp(carrierEnvelopes[voice], 0.0f, 1.0f);
            const float voiceCutoff =
                baseCutoff * std::exp2((trackedSemitones + envelopeSemitones) / 12.0f);
            const float frequency = 12.0f * std::log2(voiceCutoff / 440.0f);
            auto& maker = coefficientMakers[voice];
            maker.MakeCoeffs(frequency, res, filterType, filterSubtype, nullptr, false);
            maker.updateState(unit.state, lane);
        }

        for (int sample = 0; sample < sampleCount; ++sample) {
            alignas(16) float inputLanes[4] {};
            alignas(16) float outputLanes[4] {};
            for (int lane = 0; lane < voicesPerUnit; ++lane) {
                const int voice = unitIndex * voicesPerUnit + lane;
                if (!activeVoices[voice])
                    continue;

                float input = voiceBuffers[voice][sample];
                if (inputDrive > 0.0f)
                    input = std::tanh(input * driveGain) / driveNormalization;
                inputLanes[lane] = input;
            }

            const auto output = filter(&unit.state, SIMD_MM(load_ps)(inputLanes));
            SIMD_MM(store_ps)(outputLanes, output);
            for (int lane = 0; lane < voicesPerUnit; ++lane) {
                const int voice = unitIndex * voicesPerUnit + lane;
                if (activeVoices[voice])
                    voiceBuffers[voice][sample] = outputLanes[lane];
            }
        }

        for (int lane = 0; lane < voicesPerUnit; ++lane) {
            const int voice = unitIndex * voicesPerUnit + lane;
            if (activeVoices[voice])
                coefficientMakers[voice].updateCoefficients(unit.state, lane);
        }
    }
}
