#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

#include <sst/waveshapers.h>

class DexedWaveshaperAdapter
{
public:
    void reset()
    {
        currentType = sst::waveshapers::WaveshaperType::n_ws_types;
    }

    void setType(sst::waveshapers::WaveshaperType type)
    {
        if (type == currentType)
            return;

        currentType = type;
        float registers[sst::waveshapers::n_waveshaper_registers] {};
        sst::waveshapers::initializeWaveshaperRegister(type, registers);
        for (int i = 0; i < sst::waveshapers::n_waveshaper_registers; ++i)
            state.R[i] = SIMD_MM(set1_ps)(registers[i]);
        state.init = SIMD_MM(cmpeq_ps)(SIMD_MM(setzero_ps)(), SIMD_MM(setzero_ps)());
    }

    void processBlock(const int32_t* carrier, const int32_t* modulator, int32_t* output,
                      std::size_t sampleCount, sst::waveshapers::WaveshaperType type,
                      float drive, float modulationAmount, float bias)
    {
        setType(type);
        const auto waveshaper = sst::waveshapers::GetQuadWaveshaper(type);
        if (waveshaper == nullptr)
        {
            std::copy_n(carrier, sampleCount, output);
            return;
        }

        constexpr float q24ToFloat = 1.0f / static_cast<float>(1 << 24);
        alignas(16) float inputLanes[4] {};
        alignas(16) float driveLanes[4] {};
        alignas(16) float outputLanes[4] {};

        for (std::size_t block = 0; block < sampleCount; block += 4)
        {
            const auto lanes = std::min<std::size_t>(4, sampleCount - block);
            for (std::size_t lane = 0; lane < lanes; ++lane)
            {
                const auto index = block + lane;
                inputLanes[lane] = static_cast<float>(carrier[index]) * q24ToFloat + bias;
                const float modulation = modulator == nullptr
                    ? 0.0f
                    : static_cast<float>(modulator[index]) * q24ToFloat;
                driveLanes[lane] = std::max(0.0f, drive + modulation * modulationAmount);
            }

            const auto shaped = waveshaper(
                &state, SIMD_MM(loadu_ps)(inputLanes), SIMD_MM(loadu_ps)(driveLanes));
            SIMD_MM(storeu_ps)(outputLanes, shaped);

            for (std::size_t lane = 0; lane < lanes; ++lane)
            {
                const double scaled = static_cast<double>(outputLanes[lane]) * (1 << 24);
                const double bounded = std::clamp(
                    scaled, static_cast<double>(std::numeric_limits<int32_t>::min()),
                    static_cast<double>(std::numeric_limits<int32_t>::max()));
                output[block + lane] = static_cast<int32_t>(std::lrint(bounded));
            }
        }
    }

private:
    sst::waveshapers::QuadWaveshaperState state {};
    sst::waveshapers::WaveshaperType currentType = sst::waveshapers::WaveshaperType::n_ws_types;
};
