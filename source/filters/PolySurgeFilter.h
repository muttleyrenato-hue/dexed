#pragma once

#include "../msfa/synth.h"
#include <array>
#include <atomic>
#include <sst/filters.h>

class PolySurgeFilter
{
public:
    static constexpr int voiceCount = 16;

    PolySurgeFilter();
    void setParameters(std::atomic<float>* cutoff, std::atomic<float>* resonance,
                       std::atomic<float>* type, std::atomic<float>* subtype,
                       std::atomic<float>* drive, std::atomic<float>* keytrack,
                       std::atomic<float>* envelopeDepth);
    void prepareToPlay(double sampleRate);
    void resetVoice(int voice);
    void processBlock(float* const* voiceBuffers, const int* midiNotes,
                      const float* carrierEnvelopes, const bool* activeVoices,
                      int sampleCount);

private:
    using CoefficientMaker = sst::filters::FilterCoefficientMaker<>;
    static constexpr int voicesPerUnit = 4;
    static constexpr int unitCount = voiceCount / voicesPerUnit;

    struct FilterUnit
    {
        static constexpr int delayBufferLength =
            sst::filters::utilities::MAX_FB_COMB + sst::filters::utilities::SincTable::FIRipol_N;
        sst::filters::QuadFilterUnitState state {};
        std::array<std::array<float, delayBufferLength>, voicesPerUnit> delayBuffers {};

        void reset();
        void resetVoice(int lane);
    };

    std::array<FilterUnit, unitCount> units;
    std::array<CoefficientMaker, voiceCount> coefficientMakers;
    std::atomic<float>* cutoff = nullptr;
    std::atomic<float>* resonance = nullptr;
    std::atomic<float>* type = nullptr;
    std::atomic<float>* subtype = nullptr;
    std::atomic<float>* drive = nullptr;
    std::atomic<float>* keytrack = nullptr;
    std::atomic<float>* envelopeDepth = nullptr;
    float sampleRate = 44100.0f;
    int lastType = -1;
    int lastSubtype = -1;
};
