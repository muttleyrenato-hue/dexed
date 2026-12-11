// Iroi M: involucro dell'effetto. Il DSP e' il codice originale di Befaco (GPLv3):
//   Fx/Iroi/*  = github.com/Befaco/Iroi (ramo "vcv") + le parti di OwlProgram che usa
// L'involucro riproduce Iroi.cpp del plugin Befaco per VCV Rack (IroiVCV::process,
// updatePatchParameters, processButtons, updateLights) con il V76 in uscita, senza le porte
// CV e senza i widget. Lo "slew" della randomizzazione e la cancellazione delle mappature
// scrivono i parametri e quindi stanno in IroiMessageThread.h (thread messaggi).
//
// UNITY BUILD: i .cpp / .c di Fx/Iroi vengono inclusi qui sotto. In Projucer si aggiungono SOLO
// IroiFx.h / IroiFx.cpp; i file in Fx/Iroi/ restano su disco ma NON vanno aggiunti al progetto
// (altrimenti simboli duplicati). Cosi' i nomi globali di Iroi / Owl restano in questo file.

#ifndef _USE_MATH_DEFINES
 #define _USE_MATH_DEFINES
#endif
#include <cmath>
#ifndef M_PI
 #define M_PI 3.14159265358979323846
#endif

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "IroiFx.h"
#include "V76TubeStage.h"

// Le intestazioni standard che usa il DSP si includono PRIMA di aprire il namespace: cosi' le
// include guard le rendono innocue li' dentro
#include <algorithm>
#include <array>
#include <cstddef>
#include <inttypes.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// message.h usa __PRETTY_FUNCTION__ (gcc/clang): MSVC ha __FUNCSIG__
#if defined(_MSC_VER) && ! defined(__PRETTY_FUNCTION__)
 #define __PRETTY_FUNCTION__ __FUNCSIG__
#endif

// exp10f e' POSIX: MSVC non ce l'ha (lo usano BiquadFilter, StateVariableFilter, FloatArray)
#if defined(_MSC_VER) && ! defined(exp10f)
 #define exp10f(x) powf(10.0f, (x))
#endif

// Come nella build VCV di Befaco: Ui/ParamController non leggono i potenziometri dell'hardware
#ifndef VCV
 #define VCV 1
#endif

#define kOwlBlockSize 32

// Tutto Iroi / OwlProgram vive in un namespace: classi come Oscillator, Patch, AudioBuffer o
// FloatArray hanno lo stesso nome di quelle di Surge e del resto del plugin (ODR / LNK2005)
namespace iroi_owl
{
#include "Iroi/Iroi_1_0_0Patch.hpp"
#include "Iroi/MemoryBuffer.hpp"
#include "Iroi/FastLogTable.h"
#include "Iroi/FastPowTable.h"

// Sorgenti di OwlProgram usate dal DSP (le C hanno gia' il linkage C dalle dichiarazioni)
#include "Iroi/FloatArray.cpp"
#include "Iroi/SmoothValue.cpp"
#include "Iroi/basicmaths.c"
#include "Iroi/fastlog.c"
#include "Iroi/fastpow.c"

//==============================================================================
// Supporto Owl al posto di OwlSDKIntegration.hpp di Befaco (che dipende da Rack)
//==============================================================================
namespace
{
    // La frequenza si legge solo nel costruttore della patch, nello stesso thread di prepare()
    thread_local float tlSampleRate = 48000.0f;
}

int errorcode = 0;

extern "C"
{
    void error(int8_t code, const char*)             { errorcode = code != 0 ? code : -1; }
    void assert_failed(const char*, const char*, int) { errorcode = -1; }
    void debugMessage(const char*) {}
}
void debugMessage(const char*, int) {}
void debugMessage(const char*, int, int) {}
void debugMessage(const char*, int, int, int) {}
void debugMessage(const char*, float) {}
void debugMessage(const char*, float, float) {}
void debugMessage(const char*, float, float, float) {}
void assert_failed(uint8_t*, uint32_t) { errorcode = -1; }

const uint16_t Patch::ON = 4095;
const uint16_t Patch::OFF = 0;

Patch::Patch() {}
Patch::~Patch() {}
void Patch::processMidi(MidiMessage) {}
void Patch::sendMidi(MidiMessage) {}
float Patch::getSampleRate() { return tlSampleRate; }
int Patch::getBlockSize() { return kOwlBlockSize; }
float Patch::getBlockRate() { return tlSampleRate / static_cast<float>(kOwlBlockSize); }

// Config / preset salvati sull'hardware: qui non ce ne sono, restano i valori predefiniti
Resource* Resource::load(const char*) { return nullptr; }
Resource* Resource::open(const char*) { return nullptr; }
void Resource::destroy(Resource*) {}

AudioBuffer::~AudioBuffer() {}
AudioBuffer* AudioBuffer::create(int channels, int samples) { return new ManagedMemoryBuffer(channels, samples); }
void AudioBuffer::destroy(AudioBuffer* buffer) { delete buffer; }

} // namespace iroi_owl

using namespace iroi_owl;

//==============================================================================
namespace pdfx
{
    namespace
    {
        constexpr int kBlockSize = kOwlBlockSize;      // 32, come il blocco del plugin
        constexpr float kV76OutputScale = 1.6f;    // calibrazione del V76 usata nel modulo Rack

        float clampf(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }

        // I tabelle fast log / pow di Owl: impostate una volta sola per processo
        void initOwlTables()
        {
            static const bool done = []
            {
                fast_log_set_table(fast_log_table, fast_log_table_size);
                fast_pow_set_table(fast_pow_table, fast_pow_table_size);
                return true;
            }();
            (void) done;
        }
    }

    struct IroiFx::Impl
    {
        std::unique_ptr<Iroi_1_0_0Patch> patch;
        AudioBuffer* bufferIn = nullptr;
        AudioBuffer* bufferOut = nullptr;
        int bufferIndex = kBlockSize;       // pieno: al primo campione "lento" parte un blocco
        float sampleRate = 48000.0f;
        Params params;
        tube::V76Stereo v76;

        // fronti dei tasti
        bool shiftWas = false, randomWas = false, mapWas = false, syncWas = false;

        ~Impl() { destroyBuffers(); }

        void destroyBuffers()
        {
            if (bufferIn != nullptr)  AudioBuffer::destroy(bufferIn);
            if (bufferOut != nullptr) AudioBuffer::destroy(bufferOut);
            bufferIn = bufferOut = nullptr;
        }

        void createPatch()
        {
            tlSampleRate = sampleRate;
            patch = std::make_unique<Iroi_1_0_0Patch>();
        }

        // --- IroiVCV::updatePatchParameters, senza ingressi CV (normalizzati a 5 V = 1) ---
        void updatePatchParameters(PatchCtrls* c, PatchCvs* cv, Ui* ui)
        {
            const Params& p = params;

            c->filterVol    = p.filterVca;
            c->resonatorVol = p.resonatorMix;
            c->echoVol      = p.echoMix;
            c->ambienceVol  = p.ambienceMix;

            ui->SetFilterCutoffMain(p.cutoff);
            c->filterResonance = p.resonance;
            c->filterMode      = static_cast<float>(p.filterMode) / 4.0f;
            c->filterPosition  = static_cast<float>(p.filterPosition - 1) / 3.0f;

            c->resonatorTune      = p.resonatorTune;
            c->resonatorFeedback  = p.resonatorFeedback;
            c->resonatorDissonance = p.dissonance;

            c->echoDensity = p.echoDensity;
            c->echoRepeats = p.echoRepeats;
            c->echoFilter  = p.echoFilter;

            c->ambienceSpacetime = p.ambienceSpacetime;
            c->ambienceDecay     = p.ambienceDecay;
            c->ambienceAutoPan   = p.autoPan;

            c->modSpeed = p.modSpeed;
            c->modLevel = p.modLevel;
            c->modLevelRndAmount = p.modLevelRndAmount;
            c->modSpeedRndAmount = p.modSpeedRndAmount;
            c->modType  = static_cast<float>(p.modType) / 6.0f;

            c->filterCutoffModAmount         = p.modAmount[cutoff];
            c->filterResonanceModAmount      = p.modAmount[resonance];
            c->resonatorTuneModAmount        = p.modAmount[tune];
            c->resonatorFeedbackModAmount    = p.modAmount[feedback];
            c->echoDensityModAmount          = p.modAmount[density];
            c->echoRepeatsModAmount          = p.modAmount[repeats];
            c->ambienceSpacetimeModAmount    = p.modAmount[spacetime];
            c->ambienceDecayModAmount        = p.modAmount[decay];

            c->filterCutoffCvAmount          = p.cvAmount[cutoff];
            c->filterResonanceCvAmount       = p.cvAmount[resonance];
            c->resonatorTuneCvAmount         = p.cvAmount[tune];
            c->resonatorFeedbackCvAmount     = p.cvAmount[feedback];
            c->echoDensityCvAmount           = p.cvAmount[density];
            c->echoRepeatsCvAmount           = p.cvAmount[repeats];
            c->ambienceSpacetimeCvAmount     = p.cvAmount[spacetime];
            c->ambienceDecayCvAmount         = p.cvAmount[decay];

            cv->filterCutoff = cv->filterResonance      = clampf(p.cvFilter, -0.5f, 1.0f);
            cv->resonatorTune = cv->resonatorFeedback   = clampf(p.cvResonator, -0.5f, 1.0f);
            cv->echoDensity = cv->echoRepeats           = clampf(p.cvEcho, -0.5f, 1.0f);
            cv->ambienceSpacetime = cv->ambienceDecay   = clampf(p.cvAmbience, -0.5f, 1.0f);

            c->filterCutoffRndAmount         = p.rndAmount[cutoff];
            c->filterResonanceRndAmount      = p.rndAmount[resonance];
            c->resonatorTuneRndAmount        = p.rndAmount[tune];
            c->resonatorFeedbackRndAmount    = p.rndAmount[feedback];
            c->echoDensityRndAmount          = p.rndAmount[density];
            c->echoRepeatsRndAmount          = p.rndAmount[repeats];
            c->ambienceSpacetimeRndAmount    = p.rndAmount[spacetime];
            c->ambienceDecayRndAmount        = p.rndAmount[decay];

            // Il firmware si aspetta CV = 0, RND = 0.33, MOD = 1
            switch (p.mapMode)
            {
                default:
                case 0: c->mapTarget = 0.33f; break;   // Random
                case 1: c->mapTarget = 0.0f;  break;   // CV
                case 2: c->mapTarget = 1.0f;  break;   // Mod
            }
        }

        // --- IroiVCV::processButtons (fronti dei tasti verso il firmware) ---
        void processButtons()
        {
            const Params& p = params;

            if (p.shift != shiftWas)
            {
                patch->buttonChanged(SHIFT_BUTTON, p.shift ? Patch::ON : Patch::OFF, 0);
                shiftWas = p.shift;
            }
            if (p.random != randomWas)
            {
                patch->buttonChanged(RANDOM_BUTTON, p.random ? Patch::ON : Patch::OFF, 0);
                randomWas = p.random;
            }
            if (p.map != mapWas)
            {
                patch->buttonChanged(MAP_BUTTON, p.map ? Patch::ON : Patch::OFF, 0);
                mapWas = p.map;
            }
        }

        void publishState(UiState& st)
        {
            Ui* ui = patch->getUi();
            PatchState* ps = patch->getPatchState();

            int mode = editNormal;
            if (params.shift)
                mode = editAlt;
            else if (ui->IsMapOn())
                mode = params.mapMode == 1 ? editCv : (params.mapMode == 2 ? editMod : editRnd);

            st.editMode.store(mode);
            st.mapOn.store(ui->IsMapOn());
            st.ledShift.store(ui->leds_[LED_SHIFT]->Get());
            st.ledRandom.store(ui->leds_[LED_RANDOM]->Get());
            st.ledSync.store(ui->leds_[LED_SYNC]->Get());
            const float peak = ui->leds_[LED_INPUT_PEAK]->Get();
            st.ledInputPeak.store(peak);
            st.ledInput.store(peak < 0.5f ? ui->leds_[LED_INPUT]->Get() : 0.0f);
            st.ledMod.store(clampf(0.5f * (ps->modValue + 1.0f), 0.0f, 1.0f));
        }

        // Un blocco di kBlockSize campioni: bufferIn -> bufferOut (IroiVCV::process, ramo "blocco pieno")
        void runBlock(UiState& st)
        {
            PatchCtrls* ctrls = patch->getPatchCtrls();
            PatchCvs* cvs = patch->getPatchCvs();
            Ui* ui = patch->getUi();

            processButtons();
            updatePatchParameters(ctrls, cvs, ui);

            bufferOut->copyFrom(*bufferIn);
            patch->processAudio(*bufferOut);

            // V76: parametri e stadio valvolare
            const Params& p = params;
            v76.setDrive(p.v76Drive);
            v76.setAsymmetry(p.v76Asymmetry);
            v76.setCharacter(p.v76Character);
            v76.setSagAmount(p.v76Sag);
            v76.setLowCut(p.v76LowCut);
            v76.setHFResonance(p.v76HfResonance);
            v76.setFeedbackAmount(p.v76Feedback);
            v76.setHysteresis(p.v76Hysteresis);
            v76.setAutoGain(p.v76AutoGain);
            v76.setOutputGainDb(p.v76OutputDb);
            v76.setBypass(p.v76Bypass);

            if (! p.v76Bypass)
            {
                float* l = bufferOut->getSamples(LEFT_CHANNEL).getData();
                float* r = bufferOut->getSamples(RIGHT_CHANNEL).getData();

                // ingresso del V76: guadagno d'ingresso (il modulo Rack lo teneva a 0 dB)
                if (p.v76InputDb != 0.0f)
                {
                    const float g = std::pow(10.0f, p.v76InputDb / 20.0f);
                    for (int i = 0; i < kBlockSize; ++i) { l[i] *= g; r[i] *= g; }
                }

                v76.process(l, r, kBlockSize);

                for (int i = 0; i < kBlockSize; ++i)
                {
                    l[i] *= kV76OutputScale;
                    r[i] *= kV76OutputScale;
                }
            }

            publishState(st);
        }
    };

    //==========================================================================
    IroiFx::IroiFx() : impl(std::make_unique<Impl>()) {}
    IroiFx::~IroiFx() = default;

    void IroiFx::prepare(double sampleRate)
    {
        auto& s = *impl;
        initOwlTables();

        s.sampleRate = static_cast<float>(sampleRate);
        s.destroyBuffers();
        s.bufferIn = AudioBuffer::create(2, kBlockSize);
        s.bufferOut = AudioBuffer::create(2, kBlockSize);
        s.bufferIndex = kBlockSize;

        s.patch.reset();
        s.createPatch();

        s.v76.prepare(sampleRate);
        s.shiftWas = s.randomWas = s.mapWas = s.syncWas = false;
    }

    void IroiFx::reset()
    {
        auto& s = *impl;
        if (s.bufferIn == nullptr)
            return;

        // Ricrea echo, riverbero, risonatore e clock (come onSampleRateChange del modulo):
        // cosi' le code vecchie non riemergono quando l'effetto torna in uno slot.
        // Ui, con le mappature e lo stato dei tasti, resta.
        tlSampleRate = s.sampleRate;
        s.patch->updateSampleRateBlockSize(s.sampleRate, kBlockSize);

        s.v76.reset();
        std::memset(s.bufferIn->getSamples(LEFT_CHANNEL).getData(), 0, sizeof(float) * kBlockSize);
        std::memset(s.bufferIn->getSamples(RIGHT_CHANNEL).getData(), 0, sizeof(float) * kBlockSize);
        s.bufferOut->clear();
        s.bufferIndex = kBlockSize;
    }

    void IroiFx::setParams(const Params& p)
    {
        impl->params = p;
    }

    void IroiFx::setSyncGate(bool high)
    {
        auto& s = *impl;
        if (s.patch == nullptr || high == s.syncWas)
            return;
        s.syncWas = high;
        s.patch->buttonChanged(SYNC_IN, high ? Patch::ON : Patch::OFF, 0);
    }

    void IroiFx::process(float* left, float* right, int numSamples)
    {
        auto& s = *impl;
        if (s.patch == nullptr || s.bufferIn == nullptr)
            return;

        float* inL = s.bufferIn->getSamples(LEFT_CHANNEL).getData();
        float* inR = s.bufferIn->getSamples(RIGHT_CHANNEL).getData();
        float* outL = s.bufferOut->getSamples(LEFT_CHANNEL).getData();
        float* outR = s.bufferOut->getSamples(RIGHT_CHANNEL).getData();

        int pos = 0;
        while (pos < numSamples)
        {
            // Percorso normale: blocchi interi da 32, sul posto, senza latenza
            if (s.bufferIndex == kBlockSize && numSamples - pos >= kBlockSize)
            {
                std::memcpy(inL, left + pos, sizeof(float) * kBlockSize);
                std::memcpy(inR, right + pos, sizeof(float) * kBlockSize);
                s.runBlock(uiState);
                std::memcpy(left + pos, outL, sizeof(float) * kBlockSize);
                std::memcpy(right + pos, outR, sizeof(float) * kBlockSize);
                pos += kBlockSize;
                continue;
            }

            // Blocchi parziali: come il modulo Rack, campione per campione, con un blocco di latenza
            if (s.bufferIndex == kBlockSize)
            {
                s.runBlock(uiState);
                s.bufferIndex = 0;
            }
            const float x = left[pos], y = right[pos];
            left[pos] = outL[s.bufferIndex];
            right[pos] = outR[s.bufferIndex];
            inL[s.bufferIndex] = x;
            inR[s.bufferIndex] = y;
            ++s.bufferIndex;
            ++pos;
        }
    }
}
