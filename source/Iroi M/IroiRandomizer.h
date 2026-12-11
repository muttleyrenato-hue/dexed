#pragma once

#include <JuceHeader.h>
#include <array>
#include <atomic>
#include "IroiFx.h"

// Parte di Iroi M che scrive i parametri e quindi gira nel thread messaggi (come il modulo Rack,
// dove lo faceva il widget / il thread UI):
//  - tasto Random: ogni parametro principale si sposta di un valore casuale (ampiezza = manopola
//    "Rnd" del bersaglio; 0.5 per Mod Level / Mod Speed), con slew esponenziale (tau = 0.3 * tempo)
//  - tasto Clear con Shift acceso: azzera le quantita' di mappatura Mod o CV, secondo il selettore
// Se l'utente muove una manopola durante lo slew, quella manopola si ferma dove e'.
class IroiRandomizer : private juce::Timer, private juce::AudioProcessorValueTreeState::Listener
{
public:
    IroiRandomizer(juce::AudioProcessorValueTreeState& s, pdfx::IroiFx::UiState& ui) : apvts(s), uiState(ui)
    {
        static const char* main[numSlewed] = { "cutoff", "resonance", "tune", "res_feedback", "density",
                                               "repeats", "spacetime", "decay", "mod_level", "mod_speed" };
        static const char* rnd[numSlewed] = { "rnd_cutoff", "rnd_resonance", "rnd_tune", "rnd_feedback",
                                              "rnd_density", "rnd_repeats", "rnd_spacetime", "rnd_decay",
                                              "rnd_mod_level", "rnd_mod_speed" };
        static const char* targets[8] = { "cutoff", "resonance", "tune", "feedback", "density",
                                          "repeats", "spacetime", "decay" };

        for (int i = 0; i < numSlewed; ++i)
        {
            slewed[(size_t) i].param = apvts.getParameter(juce::String("fx5_iroi_") + main[i]);
            slewed[(size_t) i].amount = rnd[i] != nullptr ? apvts.getParameter(juce::String("fx5_iroi_") + rnd[i]) : nullptr;
        }
        for (int i = 0; i < 8; ++i)
        {
            modParams[(size_t) i] = apvts.getParameter(juce::String("fx5_iroi_mod_") + targets[i]);
            cvParams[(size_t) i]  = apvts.getParameter(juce::String("fx5_iroi_cv_") + targets[i]);
        }
        slewParam = apvts.getParameter("fx5_iroi_slew");
        shiftParam = apvts.getParameter("fx5_iroi_shift");
        mapModeParam = apvts.getParameter("fx5_iroi_map_mode");

        apvts.addParameterListener("fx5_iroi_random", this);
        apvts.addParameterListener("fx5_iroi_clear", this);
        startTimerHz(60);
    }

    ~IroiRandomizer() override
    {
        stopTimer();
        apvts.removeParameterListener("fx5_iroi_random", this);
        apvts.removeParameterListener("fx5_iroi_clear", this);
        endGesture();
    }

private:
    static constexpr int numSlewed = 10;

    struct Slot
    {
        juce::RangedAudioParameter* param = nullptr;
        juce::RangedAudioParameter* amount = nullptr;
        float target = 0.0f, last = 0.0f, out = 0.0f;
        bool active = false;
    };

    // chiamata da qualunque thread: solo bandiere
    void parameterChanged(const juce::String& id, float value) override
    {
        const bool on = value > 0.5f;
        if (id == "fx5_iroi_random")
        {
            if (on && ! randomWas.exchange(true)) randomRequest.store(true);
            else if (! on) randomWas.store(false);
        }
        else if (id == "fx5_iroi_clear")
        {
            if (on && ! clearWas.exchange(true)) clearRequest.store(true);
            else if (! on) clearWas.store(false);
        }
    }

    float norm(juce::RangedAudioParameter* p) const { return p != nullptr ? p->getValue() : 0.0f; }

    void beginGesture()
    {
        if (gestureOpen) return;
        gestureOpen = true;
        for (auto& s : slewed) if (s.param != nullptr) s.param->beginChangeGesture();
    }
    void endGesture()
    {
        if (! gestureOpen) return;
        gestureOpen = false;
        for (auto& s : slewed) if (s.param != nullptr) s.param->endChangeGesture();
    }

    void randomize()
    {
        const float slewTime = slewParam != nullptr ? slewParam->convertFrom0to1(slewParam->getValue()) : 0.0f;
        beginGesture();
        for (auto& s : slewed)
        {
            if (s.param == nullptr) continue;
            const float value = s.param->getValue();
            const float amount = s.amount != nullptr ? s.amount->getValue() : 0.5f;
            const float r1 = rng.nextFloat(), r2 = rng.nextFloat();
            float sign = r2 < 0.5f ? 1.0f : -1.0f;
            if (sign < 0.0f && value <= 0.0f) sign = 1.0f;
            else if (sign > 0.0f && value >= 1.0f) sign = -1.0f;
            s.target = juce::jlimit(0.0f, 1.0f, value + r1 * amount * sign);

            if (slewTime > 0.0f)
            {
                s.out = s.last = value;
                s.active = true;
            }
            else
            {
                s.param->setValueNotifyingHost(s.target);
                s.last = s.param->getValue();
                s.active = false;
            }
        }
        if (slewTime > 0.0f)
            uiState.randomSlewLed.store(1.0f);
        else
            endGesture();
    }

    void clearMappings()
    {
        if (shiftParam == nullptr || shiftParam->getValue() < 0.5f) return;
        const int mode = mapModeParam != nullptr ? juce::roundToInt(mapModeParam->convertFrom0to1(mapModeParam->getValue())) : 0;
        if (mode == 0) return;     // Random: niente da cancellare
        auto& list = mode == 1 ? cvParams : modParams;
        for (auto* p : list)
            if (p != nullptr)
            {
                p->beginChangeGesture();
                p->setValueNotifyingHost(0.0f);
                p->endChangeGesture();
            }
    }

    void timerCallback() override
    {
        constexpr float dt = 1.0f / 60.0f;

        if (clearRequest.exchange(false)) clearMappings();
        if (randomRequest.exchange(false)) randomize();

        const float slewTime = slewParam != nullptr ? slewParam->convertFrom0to1(slewParam->getValue()) : 0.0f;
        const float tau = 0.3f * slewTime;
        bool any = false;

        for (auto& s : slewed)
        {
            if (! s.active || s.param == nullptr) continue;

            // l'utente ha mosso la manopola: lo slew si ferma su quel valore
            if (std::abs(s.param->getValue() - s.last) > 1.0e-5f)
            {
                s.active = false;
                continue;
            }

            s.out += (s.target - s.out) * (tau > 0.0f ? juce::jmin(dt / tau, 1.0f) : 1.0f);
            if (std::abs(s.target - s.out) < 1.0e-4f)
            {
                s.out = s.target;
                s.active = false;
            }
            s.param->setValueNotifyingHost(s.out);
            s.last = s.param->getValue();
            any = any || s.active;
        }
        if (! any) endGesture();

        // LED del tasto Random: si spegne con la stessa costante di tempo dello slew
        float led = uiState.randomSlewLed.load();
        if (led > 0.0f)
        {
            led *= juce::jmax(0.0f, 1.0f - dt / juce::jmax(tau, 0.01f));
            uiState.randomSlewLed.store(led < 0.01f ? 0.0f : led);
        }
    }

    juce::AudioProcessorValueTreeState& apvts;
    pdfx::IroiFx::UiState& uiState;
    std::array<Slot, numSlewed> slewed;
    std::array<juce::RangedAudioParameter*, 8> modParams{}, cvParams{};
    juce::RangedAudioParameter *slewParam = nullptr, *shiftParam = nullptr, *mapModeParam = nullptr;
    std::atomic<bool> randomRequest { false }, clearRequest { false }, randomWas { false }, clearWas { false };
    bool gestureOpen = false;
    juce::Random rng;
};
