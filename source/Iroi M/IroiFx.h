#pragma once

#include <atomic>
#include <memory>

// Iroi M: effetti di Iroi (Befaco; filtro, risonatore, echo, ambience, modulazione) piu' lo stadio
// valvolare V76 in uscita, come effetto del plugin.
//
// Il DSP e' il codice originale di Befaco (GPLv3), ramo "vcv" di github.com/Befaco/Iroi, e la
// libreria OwlProgram su cui poggia: stanno nella cartella Fx/Iroi/. Qui c'e' solo l'involucro che
// prende il posto del modulo VCV Rack (Iroi.cpp di Befaco, con il V76 aggiunto): stessa logica
// dei pulsanti Shift / Map / Clear / Random e stessi parametri, senza le porte CV.
//
// Questo header non include nulla di Iroi / Owl ne' di JUCE, cosi' i nomi globali di quelle
// librerie restano confinati in IroiFx.cpp.
namespace pdfx
{
    class IroiFx
    {
    public:
        // Le otto destinazioni di mappatura, nell'ordine in cui compaiono negli array
        // modAmount / cvAmount / rndAmount
        enum Target { cutoff = 0, resonance, tune, feedback, density, repeats, spacetime, decay, numTargets };

        enum EditMode { editNormal = 0, editAlt, editMod, editCv, editRnd };

        // Valori nelle unita' dei controlli del modulo Rack (tutte le manopole 0..1)
        struct Params
        {
            // manopole principali
            float cutoff = 1.0f, resonatorTune = 0.5f, modLevel = 0.0f, resonance = 0.0f, resonatorFeedback = 0.0f,
                  modSpeed = 0.5f, echoDensity = 0.5f, ambienceSpacetime = 0.8f, echoRepeats = 0.0f,
                  ambienceDecay = 0.5f;

            // fader (come i quattro slider del modulo)
            float filterVca = 1.0f, resonatorMix = 0.0f, echoMix = 0.0f, ambienceMix = 0.0f;
            float modLevelRndAmount = 0.5f, modSpeedRndAmount = 0.5f;

            // selettore Mod/CV/Rnd: 0 = Random, 1 = CV, 2 = Mod (come MAP_MODE_PARAM)
            int mapMode = 0;
            bool shift = false;     // interruttore (nel modulo e' un tasto a scatto)
            bool random = false;    // tasti momentanei: il DSP guarda il fronte di salita
            bool map = false;
            bool clear = false;     // con Shift acceso azzera le mappature del modo corrente (lo fa il processor)

            // parametri ALT (Shift)
            int modType = 0;        // 0 Random, 1 Sine, 2 Ramp, 3 Inv Ramp, 4 Square, 5 S&H, 6 Env Follower
            int filterMode = 0;     // 0 LP, 1 HP, 2 BP, 3 Comb
            int filterPosition = 1; // 1..4
            float dissonance = 0.0f, echoFilter = 0.5f, autoPan = 0.5f;

            // quantita' di mappatura
            float modAmount[numTargets] = { 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
            float cvAmount[numTargets]  = { 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f };
            float rndAmount[numTargets] = { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f };

            // Ingressi CV virtuali (-0.5..1.0 = -5..+10 V), regolabili dalla finestra FX.
            float cvFilter = 0.0f, cvResonator = 0.0f, cvEcho = 0.0f, cvAmbience = 0.0f;

            // V76 (stadio valvolare in uscita)
            bool  v76Bypass = false;
            float v76Drive = 0.5f, v76Asymmetry = 0.5f, v76Character = 0.5f;
            float v76Sag = 0.5f, v76HfResonance = 0.5f, v76Feedback = 0.5f, v76Hysteresis = 0.5f;
            int   v76LowCut = 1;    // 0 off, 1 80 Hz, 2 300 Hz
            float v76InputDb = 0.0f, v76OutputDb = 0.0f;
            bool  v76AutoGain = true;
        };

        // Stato letto dalla GUI (thread messaggi) e scritto dal thread audio: solo atomici
        struct UiState
        {
            std::atomic<int>   editMode { editNormal };
            std::atomic<bool>  mapOn { false };
            std::atomic<float> ledShift { 0.0f }, ledRandom { 0.0f }, ledMod { 0.0f };
            std::atomic<float> ledSync { 0.0f }, ledInputPeak { 0.0f }, ledInput { 0.0f };
            std::atomic<float> randomSlewLed { 0.0f };   // lo scrive il randomizzatore (thread messaggi)
        };

        IroiFx();
        ~IroiFx();

        // Alloca (solo qui e in reset()): da chiamare da prepareToPlay
        void prepare(double sampleRate);

        // Azzera le code di echo / riverbero e risonatore. ATTENZIONE: ricrea i buffer
        // (alloca), quindi va chiamata solo quando l'effetto viene assegnato a uno slot
        void reset();

        void setParams(const Params& p);

        // Sul posto, stereo: all'uscita c'e' solo il segnale wet. Il DSP lavora a blocchi di
        // 32 campioni: con n multiplo di 32 non c'e' latenza; con altri n si aggiunge un blocco
        void process(float* left, float* right, int numSamples);

        // Impulso di sincronismo (ingresso Sync del modulo): quantizza il tempo dell'echo
        void setSyncGate(bool high);

        UiState& getUiState() { return uiState; }

    private:
        struct Impl;
        std::unique_ptr<Impl> impl;
        UiState uiState;
    };
}
