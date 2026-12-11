#pragma once
// =============================================================================
//  V76TubeStage.h — Stadio valvolare due stadi, modulo DSP autonomo
//
//  A   : gain staging, ADAA double, curva asimmetrica C2
//  P3  : sag / bias shift dinamico
//  P5a : low-cut 80/300 Hz, risonanza HF del trasformatore
//  P5b : NFB variabile col gain
//  P4  : isteresi Bouc-Wen sul ramo LF del nucleo
//
//  Dipendenze: solo <cmath>, <algorithm>. Nessun JUCE.
//  Real-time safe: zero allocazioni nel path audio, tutto noexcept.
//  API float, internals double. Oversampling-agnostico.
// =============================================================================

#include <cmath>
#include <algorithm>

namespace tube {
    namespace detail {

        constexpr double kPi = 3.14159265358979323846;
        constexpr double kTwoPi = 6.28318530717958647692;

        // Soglia del ramo Taylor dell'ADAA. In double la cancellazione su
        // (F(x)-F(xPrev)) a d=1e-6 vale ~1e-10 (-200 dBFS). Il ramo Taylor
        // sotto soglia ha errore O(d^4): transizione continua.
        constexpr double kADAAEps = 1.0e-6;

        // -----------------------------------------------------------------------------
        //  Filtro passa-basso TPT / ZDF (double)
        // -----------------------------------------------------------------------------
        struct TPTLowPass
        {
            double g = 1.0, R2 = 0.5, s = 0.0;

            void setup(double fc, double fs) noexcept
            {
                const double safeFc = std::clamp(fc, 5.0, fs * 0.45);
                g = std::tan(kPi * safeFc / fs);
                R2 = 1.0 / (1.0 + g);
            }
            inline double process(double x) noexcept
            {
                const double v = (x - s) * g * R2;
                const double y = v + s;
                s = y + v;
                return y;
            }
            void reset() noexcept { s = 0.0; }
        };

        // -----------------------------------------------------------------------------
        //  SVF TPT del 2° ordine — risonanza HF del trasformatore
        // -----------------------------------------------------------------------------
        struct TPTSVF
        {
            double g = 0.0, R = 0.5, ic1 = 0.0, ic2 = 0.0;

            void setup(double fc, double fs, double Q) noexcept
            {
                const double safeFc = std::clamp(fc, 20.0, fs * 0.45);
                g = std::tan(kPi * safeFc / fs);
                R = 1.0 / (2.0 * std::max(Q, 0.5));
            }
            inline double processLowPass(double x) noexcept
            {
                const double denom = 1.0 + 2.0 * R * g + g * g;
                const double hp = (x - (2.0 * R + g) * ic1 - ic2) / denom;
                const double bp = g * hp + ic1;
                const double lp = g * bp + ic2;
                ic1 = 2.0 * bp - ic1;
                ic2 = 2.0 * lp - ic2;
                return lp;
            }
            void reset() noexcept { ic1 = ic2 = 0.0; }
        };

        // -----------------------------------------------------------------------------
        //  Bouc-Wen (n=1) — isteresi magnetica
        //      dz/dt = A*du - beta*|du|*z - gamma*du*|z|
        //      out   = alpha*u + (1-alpha)*z
        //  u = curva anhisteretica (tanh del nucleo), bounded +-1.
        //  Semi-implicito sul termine beta: incondizionatamente stabile.
        // -----------------------------------------------------------------------------
        struct BoucWen
        {
            double z = 0.0, uPrev = 0.0, leak = 0.0;
            double A = 1.0, beta = 0.60, gamma = 0.30, alpha = 0.25;

            void prepare(double fs) noexcept
            {
                leak = 1.0 - std::exp(-1.0 / (1.0 * fs));   // rilascio remanenza 1 s
            }
            void reset() noexcept { z = 0.0; uPrev = 0.0; }

            inline double process(double u) noexcept
            {
                const double du = u - uPrev;
                const double adu = std::abs(du);
                double zn = (z + A * du - gamma * du * std::abs(z)) / (1.0 + beta * adu);
                zn = std::clamp(zn, -1.0, 1.0);
                zn -= leak * zn;

                // Pinning fisico: sotto ~-80 dBFS le pareti di dominio non si sganciano.
                // Blend smooth verso il comportamento puramente reversibile: elimina
                // il rumore numerico dell'accumulatore a livelli microscopici.
                const double amp = std::abs(u) + std::abs(z);
                const double t = amp * 1.0e4;
                const double rev = 1.0 / (1.0 + t * t);
                z = rev * u + (1.0 - rev) * zn;
                uPrev = u;
                return rev * u + (1.0 - rev) * (alpha * u + (1.0 - alpha) * z);
            }
        };

        // -----------------------------------------------------------------------------
        //  Passa-alto a un polo — costanti di tempo derivate da fs
        // -----------------------------------------------------------------------------
        struct OnePoleHighPass
        {
            double a = 0.999, x1 = 0.0, y1 = 0.0;

            void setup(double fc, double fs) noexcept
            {
                a = 1.0 / (1.0 + kTwoPi * std::max(fc, 0.1) / fs);
            }
            inline double process(double x) noexcept
            {
                const double y = a * (y1 + x - x1);
                x1 = x; y1 = y;
                return y;
            }
            void reset() noexcept { x1 = y1 = 0.0; }
        };

        // -----------------------------------------------------------------------------
        //  DC blocker, guadagno HF unitario
        // -----------------------------------------------------------------------------
        struct DCBlocker
        {
            double R = 0.999, x1 = 0.0, y1 = 0.0;

            void setup(double fc, double fs) noexcept
            {
                R = std::exp(-kTwoPi * std::max(fc, 0.1) / fs);
            }
            inline double process(double x) noexcept
            {
                const double y = x - x1 + R * y1;
                x1 = x; y1 = y;
                return y;
            }
            void reset() noexcept { x1 = y1 = 0.0; }
        };

        // -----------------------------------------------------------------------------
        //  Smoother a un polo, target in dominio lineare
        // -----------------------------------------------------------------------------
        struct Smoother
        {
            double cur = 0.0, tgt = 0.0, k = 0.02;

            void prepare(double fs, double tauSeconds, double initial) noexcept
            {
                k = 1.0 - std::exp(-1.0 / (std::max(tauSeconds, 1.0e-6) * fs));
                cur = tgt = initial;
            }
            void setTarget(double v) noexcept { tgt = v; }
            void snap(double v) noexcept { cur = tgt = v; }
            inline double tick() noexcept { cur += k * (tgt - cur); return cur; }
        };

        // -----------------------------------------------------------------------------
        //  Curva valvolare asimmetrica con antiderivata analitica esatta
        //
        //    x < xn : g = -N + An*exp((x-xn)/sn)     cut-off, asintoto morbido
        //    xn..xp : quintica di Hermite            raccordo C2
        //    x > xp : g =  P - Ap*exp(-(x-xp)/sp)    grid conduction, clamp rapido
        //
        //  Normalizzazione affine: g(0)=0, g'(0)=1.
        //  Primitive valutate come differenze dal bordo, con expm1.
        // -----------------------------------------------------------------------------
        class TubeCurve
        {
        public:
            struct Shape
            {
                double negKnee = -2.25;
                double posKnee = 2.25;
                double negFloor = 3.00;
                double posCeil = 2.70;
                double negSlope = 0.65;
                double posSlope = 0.35;
                double negScale = 2.10;
                double posScale = 0.78;
            };

            void build(const Shape& s) noexcept
            {
                xn = s.negKnee;  xp = s.posKnee;
                N = s.negFloor; P = s.posCeil;
                sn = std::max(s.negScale, 0.05);
                sp = std::max(s.posScale, 0.05);
                An = s.negSlope * sn;
                Ap = s.posSlope * sp;
                h = std::max(xp - xn, 1.0e-3);

                const double vn = -N + An;
                const double vp = P - Ap;
                const double d0 = s.negSlope * h;
                const double d1 = s.posSlope * h;
                double e0 = (s.negSlope / sn) * h * h;
                double e1 = (-s.posSlope / sp) * h * h;

                for (int attempt = 0; attempt < 4; ++attempt)
                {
                    setHermite(vn, vp, d0, d1, e0, e1);
                    if (isMonotone(d0, d1)) break;
                    e0 *= 0.5; e1 *= 0.5;
                }

                t0 = (0.0 - xn) / h;
                off = poly(t0);
                invSlope = h / dpoly(t0);

                Qt0 = Qpoly(t0);
                FnAtKnee = (-h * Qt0 - off * xn) * invSlope;
                FpAtKnee = (h * (Qpoly(1.0) - Qt0) - off * xp) * invSlope;
            }

            inline double f(double x) const noexcept
            {
                if (x < xn) return (-N + An * std::exp((x - xn) / sn) - off) * invSlope;
                if (x > xp) return (P - Ap * std::exp(-(x - xp) / sp) - off) * invSlope;
                return (poly((x - xn) / h) - off) * invSlope;
            }

            inline double df(double x) const noexcept
            {
                if (x < xn) return (An / sn) * std::exp((x - xn) / sn) * invSlope;
                if (x > xp) return (Ap / sp) * std::exp(-(x - xp) / sp) * invSlope;
                return dpoly((x - xn) / h) * invSlope / h;
            }

            inline double f2(double x) const noexcept
            {
                if (x < xn) return (An / (sn * sn)) * std::exp((x - xn) / sn) * invSlope;
                if (x > xp) return (-Ap / (sp * sp)) * std::exp(-(x - xp) / sp) * invSlope;
                return d2poly((x - xn) / h) * invSlope / (h * h);
            }

            inline double F(double x) const noexcept
            {
                if (x < xn)
                {
                    const double d = x - xn;
                    const double I = -N * d + An * sn * std::expm1(d / sn);
                    return FnAtKnee + (I - off * d) * invSlope;
                }
                if (x > xp)
                {
                    const double d = x - xp;
                    const double I = P * d + Ap * sp * std::expm1(-d / sp);
                    return FpAtKnee + (I - off * d) * invSlope;
                }
                const double t = (x - xn) / h;
                return (h * (Qpoly(t) - Qt0) - off * x) * invSlope;
            }

            double ceiling() const noexcept { return (P - off) * invSlope; }
            double floor()   const noexcept { return (-N - off) * invSlope; }
            double kneeNeg() const noexcept { return xn; }
            double kneePos() const noexcept { return xp; }

        private:
            double xn = -2.25, xp = 2.25, h = 4.5;
            double N = 3.0, P = 2.7, sn = 2.1, sp = 0.78, An = 1.365, Ap = 0.273;
            double c0 = 0, c1 = 0, c2 = 0, c3 = 0, c4 = 0, c5 = 0;
            double off = 0.0, invSlope = 1.0, t0 = 0.5, Qt0 = 0.0;
            double FnAtKnee = 0.0, FpAtKnee = 0.0;

            void setHermite(double vn, double vp, double d0, double d1,
                double e0, double e1) noexcept
            {
                c0 = vn;
                c1 = d0;
                c2 = 0.5 * e0;
                c3 = -10.0 * vn - 6.0 * d0 - 1.5 * e0 + 10.0 * vp - 4.0 * d1 + 0.5 * e1;
                c4 = 15.0 * vn + 8.0 * d0 + 1.5 * e0 - 15.0 * vp + 7.0 * d1 - e1;
                c5 = -6.0 * vn - 3.0 * d0 - 0.5 * e0 + 6.0 * vp - 3.0 * d1 + 0.5 * e1;
            }

            inline double poly(double t) const noexcept
            {
                return c0 + t * (c1 + t * (c2 + t * (c3 + t * (c4 + t * c5))));
            }

            inline double dpoly(double t) const noexcept
            {
                return c1 + t * (2.0 * c2 + t * (3.0 * c3 + t * (4.0 * c4 + t * 5.0 * c5)));
            }

            inline double d2poly(double t) const noexcept
            {
                return 2.0 * c2 + t * (6.0 * c3 + t * (12.0 * c4 + t * 20.0 * c5));
            }

            inline double Qpoly(double t) const noexcept
            {
                return t * (c0 + t * (c1 * 0.5 + t * (c2 / 3.0
                    + t * (c3 * 0.25 + t * (c4 * 0.2 + t * (c5 / 6.0))))));
            }

            bool isMonotone(double d0, double d1) const noexcept
            {
                if (d0 <= 0.0 || d1 <= 0.0) return false;
                for (int i = 1; i < 24; ++i)
                    if (dpoly(static_cast<double>(i) / 24.0) <= 1.0e-3) return false;
                return true;
            }
        };

        // -----------------------------------------------------------------------------
        //  ADAA primo ordine, double, ramo Taylor al punto medio
        // -----------------------------------------------------------------------------
        class ADAA1
        {
        public:
            void reset() noexcept { xPrev = 0.0; FPrev = 0.0; stale = false; }
            void invalidate() noexcept { stale = true; }

            inline double process(const TubeCurve& c, double x) noexcept
            {
                const double d = x - xPrev;
                double y;
                if (std::abs(d) < kADAAEps)
                {
                    const double m = 0.5 * (x + xPrev);
                    y = c.f(m) + (d * d * (1.0 / 24.0)) * c.f2(m);
                    xPrev = x;
                    stale = true;
                }
                else
                {
                    if (stale) { FPrev = c.F(xPrev); stale = false; }
                    const double Fx = c.F(x);
                    y = (Fx - FPrev) / d;
                    xPrev = x; FPrev = Fx;
                }
                return y;
            }

        private:
            double xPrev = 0.0, FPrev = 0.0;
            bool   stale = false;
        };

    } // namespace detail

    // =============================================================================
    //  V76Stage
    // =============================================================================
    class V76Stage
    {
    public:
        V76Stage() noexcept { rebuildCurves(0.5, 0.5); }

        void prepare(double sampleRate) noexcept
        {
            fs = (sampleRate > 1000.0) ? sampleRate : 44100.0;

            interstageHPF.setup(20.0, fs);
            transformerHPF.setup(28.0, fs);
            dcBlock.setup(6.0, fs);
            miller1.setup(15000.0, fs);
            miller2.setup(15000.0, fs);
            transDynLPF.setup(18000.0, fs);
            hystLPF.setup(250.0, fs);
            boucWen.prepare(fs);

            const double d = driveNorm;
            smInGain.prepare(fs, 0.015, inGainLin);
            smDrive1.prepare(fs, 0.015, driveScale1(d));
            smDrive2.prepare(fs, 0.015, driveScale2(d));
            smOutGain.prepare(fs, 0.015, outGainLin);
            smBias1.prepare(fs, 0.015, biasBase1);
            smBias2.prepare(fs, 0.015, biasBase2);
            smAsym.prepare(fs, 0.030, asymmetry);
            smChar.prepare(fs, 0.030, character);
            smDriveNorm.prepare(fs, 0.015, driveNorm);
            smSag.prepare(fs, 0.030, sagAmount);
            smLowCutFreq.prepare(fs, 0.030, (lowCutMode == 2 ? 300.0 : 80.0));
            smLowCutMix.prepare(fs, 0.030, (lowCutMode == 0 ? 0.0 : 1.0));
            smHFRes.prepare(fs, 0.030, hfResonanceAmount);
            smFeedback.prepare(fs, 0.030, feedbackAmount);
            smHyst.prepare(fs, 0.030, hysteresisAmount);

            envK = 1.0 - std::exp(-1.0 / (0.022 * fs));
            sagAttackK = 1.0 - std::exp(-1.0 / (0.003 * fs));
            sagReleaseK = 1.0 - std::exp(-1.0 / (0.250 * fs));
            ctrlInterval = std::max(1, static_cast<int>(std::lround(0.00036 * fs)));
            ctrlCounter = 0;
            fsDerivScale = 44100.0 / fs;

            updateControlRate(true);
            reset();
        }

        void reset() noexcept
        {
            interstageHPF.reset(); transformerHPF.reset(); dcBlock.reset();
            lowCut1.reset(); lowCut2.reset(); hfResonance.reset();
            hystLPF.reset(); boucWen.reset();
            miller1.reset(); miller2.reset(); transDynLPF.reset();
            adaa1.reset(); adaa2.reset();
            env = 0.0; sagEnv = 0.0; lastH = 0.0; fbPrev = 0.0;
            ctrlCounter = 0;
        }

        // --- API legacy (drop-in EMT140) ---
        void setParameters(float driveNorm_, float gainDb) noexcept
        {
            setDrive(driveNorm_);
            setInputGainDb(gainDb);
        }

        // --- API estesa ---
        void setDrive(float v) noexcept
        {
            driveNorm = std::clamp(static_cast<double>(v), 0.0, 1.0);
            smDrive1.setTarget(driveScale1(driveNorm));
            smDrive2.setTarget(driveScale2(driveNorm));
            smDriveNorm.setTarget(driveNorm);
        }
        void setInputGainDb(float db) noexcept
        {
            inGainLin = std::pow(10.0, std::clamp(static_cast<double>(db), -24.0, 24.0) / 20.0);
            smInGain.setTarget(inGainLin);
        }
        void setOutputGainDb(float db) noexcept
        {
            outGainLin = std::pow(10.0, std::clamp(static_cast<double>(db), -24.0, 24.0) / 20.0);
            smOutGain.setTarget(outGainLin);
        }
        void setAsymmetry(float v) noexcept
        {
            asymmetry = std::clamp(static_cast<double>(v), 0.0, 1.0); smAsym.setTarget(asymmetry);
        }

        void setCharacter(float v) noexcept
        {
            character = std::clamp(static_cast<double>(v), 0.0, 1.0); smChar.setTarget(character);
        }

        void setBiasTrim(float v) noexcept
        {
            const double t = std::clamp(static_cast<double>(v), -1.0, 1.0);
            smBias1.setTarget(biasBase1 + t * 0.12);
            smBias2.setTarget(biasBase2 + t * 0.10);
        }
        void setSagAmount(float v) noexcept
        {
            sagAmount = std::clamp(static_cast<double>(v), 0.0, 1.0); smSag.setTarget(sagAmount);
        }

        void setLowCut(int mode) noexcept
        {
            lowCutMode = std::clamp(mode, 0, 2);
            smLowCutFreq.setTarget(lowCutMode == 2 ? 300.0 : 80.0);
            smLowCutMix.setTarget(lowCutMode == 0 ? 0.0 : 1.0);
        }
        void setHFResonance(float v) noexcept
        {
            hfResonanceAmount = std::clamp(static_cast<double>(v), 0.0, 1.0); smHFRes.setTarget(hfResonanceAmount);
        }

        void setFeedbackAmount(float v) noexcept
        {
            feedbackAmount = std::clamp(static_cast<double>(v), 0.0, 1.0); smFeedback.setTarget(feedbackAmount);
        }

        void setHysteresis(float v) noexcept
        {
            hysteresisAmount = std::clamp(static_cast<double>(v), 0.0, 1.0); smHyst.setTarget(hysteresisAmount);
        }

        void setAutoGain(bool on) noexcept { autoGain = on; }
        void setBypass(bool on) noexcept { bypassed = on; }
        void setADAADisabled(bool on) noexcept { adaaOff = on; }

        int    getLatencySamples() const noexcept { return 0; }
        double getEnvelope() const noexcept { return env; }
        double getSagEnvelope() const noexcept { return sagEnv; }
        double getFeedbackBeta() const noexcept { return beta; }
        double getHysteresisState() const noexcept { return boucWen.z; }

        const detail::TubeCurve& getCurve1() const noexcept { return curve1; }
        const detail::TubeCurve& getCurve2() const noexcept { return curve2; }
        void rebuildCurvesForTest(double a, double c) noexcept { rebuildCurves(a, c); }

        // --- Processing ---
        inline float processSample(float input) noexcept
        {
            if (!std::isfinite(input)) { reset(); return 0.0f; }
            const double x = std::clamp(static_cast<double>(input), -32.0, 32.0);

            const double ig = smInGain.tick();
            const double d1 = smDrive1.tick();
            const double d2 = smDrive2.tick();
            const double og = smOutGain.tick();
            const double b1 = smBias1.tick();
            const double b2 = smBias2.tick();
            smAsym.tick();
            smChar.tick();
            smDriveNorm.tick();
            const double sagAmt = smSag.tick();
            smLowCutFreq.tick();
            const double lcMix = smLowCutMix.tick();
            const double hfAmt = smHFRes.tick();
            const double hystAmt = smHyst.tick();
            smFeedback.tick();

            if (--ctrlCounter <= 0) { ctrlCounter = ctrlInterval; updateControlRate(false); }

            if (bypassed) return static_cast<float>(x * ig * og);

            // --- P5a: passa-alto storico commutabile ---
            const double lc = lowCut2.process(lowCut1.process(x));
            const double xl = x + lcMix * (lc - x);

            // --- P3: sag / bias shift (stato del campione precedente) ---
            const double sag = sagEnv * sagAmt * smDriveNorm.cur;
            const double b1d = b1 - 0.18 * sag;
            const double b2d = b2 - 0.60 * sag;
            const double sagMul1 = 1.0 / (1.0 + 0.25 * sag);
            const double sagMul2 = 1.0 / (1.0 + 0.80 * sag);

            // --- P5b: NFB con ritardo di 1 campione ---
            const double fb = beta * fbPrev;

            // --- Stadio 1 ---
            double u1 = (xl * ig * fbComp - fb) * d1 * sagMul1 + b1d;
            u1 = miller1.process(u1);
            if (std::abs(b1d - lastB1d) > 1.0e-7) { lastB1d = b1d; cachedDf1 = curve1.df(b1d); }
            const double n1 = d1 * cachedDf1;
            double s1 = adaaOff ? curve1.f(u1) : adaa1.process(curve1, u1);
            s1 /= n1;
            s1 = interstageHPF.process(s1);

            // --- Stadio 2 ---
            double u2 = s1 * d2 * sagMul2 + b2d;
            u2 = miller2.process(u2);
            if (std::abs(b2d - lastB2d) > 1.0e-7) { lastB2d = b2d; cachedDf2 = curve2.df(b2d); cachedF2q = curve2.f(b2d); }
            const double n2 = d2 * cachedDf2;
            double s2 = adaaOff ? curve2.f(u2) : adaa2.process(curve2, u2);
            s2 /= n2;

            // --- Inviluppo senza il DC quiescente ---
            const double s2q = cachedF2q / n2;
            env += envK * (std::abs(s2 - s2q) - env);

            const double s2ac = s2 - s2q;
            fbPrev = std::clamp(s2ac, -8.0, 8.0);

            const double sagTarget = std::abs(s2ac);
            const double sagK = (sagTarget > sagEnv) ? sagAttackK : sagReleaseK;
            sagEnv += sagK * (sagTarget - sagEnv);

            // --- Trasformatore d'uscita ---
            const double dH = (s2ac - lastH) * fsDerivScale;
            lastH = s2ac;
            const double core = s2ac + kDeriv * dH;

            // --- P4: Bouc-Wen sul ramo LF del nucleo ---
            // Un solo tanh: backbone anhisteretico sul segnale pieno, poi split
            // LF/HF. L'isteresi agisce solo sul ramo LF; la saturazione HF resta.
            double B = std::tanh(trK * core);
            {
                const double lfB = hystLPF.process(B);
                const double hfB = B - lfB;
                const double bLf = boucWen.process(lfB);
                const double Bhyst = bLf + hfB;
                B += hystAmt * (Bhyst - B);
            }
            B = (B - trOffset) * trInvK;
            B = transDynLPF.process(B);
            const double hfLp = hfResonance.processLowPass(B);
            B += hfAmt * (hfLp - B);
            B = transformerHPF.process(B);

            double y = dcBlock.process(B) * og;
            if (autoGain) y *= autoGainLin;

            if (!std::isfinite(y)) { reset(); return 0.0f; }
            return static_cast<float>(std::clamp(y, -8.0, 8.0));
        }

        void processBlock(float* data, int numSamples) noexcept
        {
            for (int i = 0; i < numSamples; ++i) data[i] = processSample(data[i]);
        }

    private:
        double fs = 44100.0;

        detail::OnePoleHighPass interstageHPF, transformerHPF;
        detail::OnePoleHighPass lowCut1, lowCut2;
        detail::DCBlocker       dcBlock;
        detail::TPTLowPass      miller1, miller2, transDynLPF;
        detail::TPTLowPass      hystLPF;
        detail::TPTSVF          hfResonance;
        detail::BoucWen         boucWen;
        detail::TubeCurve       curve1, curve2;
        detail::ADAA1           adaa1, adaa2;

        detail::Smoother smInGain, smDrive1, smDrive2, smOutGain, smBias1, smBias2, smAsym, smChar;
        detail::Smoother smDriveNorm, smSag;
        detail::Smoother smLowCutFreq, smLowCutMix, smHFRes;
        detail::Smoother smFeedback, smHyst;

        double driveNorm = 0.3, inGainLin = 1.0, outGainLin = 1.0;
        double asymmetry = 0.5, character = 0.5;
        double biasBase1 = 0.04, biasBase2 = 0.03;
        double sagAmount = 0.5;
        int    lowCutMode = 0;
        double hfResonanceAmount = 0.5;
        double feedbackAmount = 0.5;
        double hysteresisAmount = 0.5;
        double beta = 0.0, fbComp = 1.0, fbPrev = 0.0;
        double lastB1d = -1e9, lastB2d = -1e9, cachedDf1 = 1.0, cachedDf2 = 1.0, cachedF2q = 0.0;
        double env = 0.0, envK = 0.001, lastH = 0.0, fsDerivScale = 1.0;
        double sagEnv = 0.0, sagAttackK = 0.01, sagReleaseK = 0.0001;
        double autoGainLin = 1.0;
        double lastAsym = -1.0, lastChar = -1.0;
        double lastMillerD1 = -1e9, lastMillerD2 = -1e9, lastMillerIg = -1e9;
        double lastFcT = -1e9, lastLowCutFreq = -1e9, lastHFRes = -1e9;
        double lastFeedbackIg = -1e9, lastFeedbackAmt = -1e9, lastDriveNormCtrl = -1e9;
        double trK = 1.0, trInvK = 1.0, trOffset = 0.0;
        int    ctrlInterval = 16, ctrlCounter = 0;
        bool   autoGain = true, bypassed = false, adaaOff = false;

        static constexpr double kDeriv = 0.02;
        static constexpr double trReman = 0.03;
        static constexpr double kCurveScale = 3.0;

        static double driveScale1(double d) noexcept
        {
            return 0.10 + 8.90 * d * d * d;
        }

        static double driveScale2(double d) noexcept
        {
            return 0.13 + 6.47 * d * d * d;
        }

        static detail::TubeCurve::Shape shape1(double a, double c) noexcept
        {
            detail::TubeCurve::Shape s;
            const double S = kCurveScale;
            s.negKnee = -S * (0.70 + 0.20 * a);
            s.posKnee = S * (0.74 - 0.24 * a);
            s.negFloor = S * (0.97 + 0.16 * a);
            s.posCeil = S * (0.93 - 0.16 * a);
            s.negSlope = 0.60 + 0.10 * a;
            s.posSlope = 0.45 - 0.20 * a;
            s.negScale = S * (0.60 + 0.30 * c);
            s.posScale = S * (0.34 - 0.16 * c);
            return s;
        }
        static detail::TubeCurve::Shape shape2(double a, double c) noexcept
        {
            detail::TubeCurve::Shape s;
            const double S = kCurveScale;
            s.negKnee = -S * (0.66 + 0.18 * a);
            s.posKnee = S * (0.68 - 0.22 * a);
            s.negFloor = S * (0.98 + 0.16 * a);
            s.posCeil = S * (0.88 - 0.16 * a);
            s.negSlope = 0.58 + 0.10 * a;
            s.posSlope = 0.40 - 0.18 * a;
            s.negScale = S * (0.55 + 0.26 * c);
            s.posScale = S * (0.30 - 0.14 * c);
            return s;
        }

        void rebuildCurves(double a, double c) noexcept
        {
            curve1.build(shape1(a, c));
            curve2.build(shape2(a, c));
            lastAsym = a; lastChar = c;
            adaa1.invalidate();
            adaa2.invalidate();
        }

        void updateControlRate(bool force) noexcept
        {
            const double a = smAsym.cur, c = smChar.cur;
            if (force || std::abs(a - lastAsym) > 1.0e-4 || std::abs(c - lastChar) > 1.0e-4)
                rebuildCurves(a, c);

            const double d1 = smDrive1.cur, d2 = smDrive2.cur, ig = smInGain.cur;

            if (force || std::abs(d1 - lastMillerD1) > 1.0e-5 ||
                std::abs(d2 - lastMillerD2) > 1.0e-5 || std::abs(ig - lastMillerIg) > 1.0e-5)
            {
                const double fc1 = 18000.0 / (1.0 + 0.35 * ig + 0.18 * (d1 - 0.10));
                const double fc2 = 18000.0 / (1.0 + 0.25 * ig + 0.20 * (d2 - 0.13));
                miller1.setup(std::clamp(fc1, 4000.0, 20000.0), fs);
                miller2.setup(std::clamp(fc2, 4000.0, 20000.0), fs);
                lastMillerD1 = d1; lastMillerD2 = d2; lastMillerIg = ig;
            }

            const double fcT = std::clamp(18000.0 / (1.0 + env * 3.0), 3000.0, 18000.0);
            if (force || std::abs(fcT - lastFcT) > 1.0)
            {
                transDynLPF.setup(fcT, fs);
                lastFcT = fcT;
            }

            const double lcf = smLowCutFreq.cur;
            if (force || std::abs(lcf - lastLowCutFreq) > 1.0e-3)
            {
                lowCut1.setup(lcf, fs);
                lowCut2.setup(lcf, fs);
                lastLowCutFreq = lcf;
            }

            const double hf = smHFRes.cur;
            if (force || std::abs(hf - lastHFRes) > 1.0e-5)
            {
                hfResonance.setup(14000.0, fs, 0.7 + 0.9 * hf);
                lastHFRes = hf;
            }

            const double fb = smFeedback.cur;
            if (force || std::abs(ig - lastFeedbackIg) > 1.0e-5 || std::abs(fb - lastFeedbackAmt) > 1.0e-5)
            {
                const double gainDbNow = 20.0 * std::log10(std::max(ig, 1.0e-9));
                const double normGain = std::clamp((gainDbNow + 12.0) / 24.0, 0.0, 1.0);
                beta = 0.35 * (1.0 - normGain) * fb;
                fbComp = 1.0 + beta;
                lastFeedbackIg = ig; lastFeedbackAmt = fb;
            }

            const double dn = smDriveNorm.cur;
            if (force || std::abs(dn - lastDriveNormCtrl) > 1.0e-5)
            {
                trK = 0.60 + 0.80 * dn;
                trInvK = 1.0 / trK;
                trOffset = std::tanh(trK * trReman);
                autoGainLin = std::pow(10.0, (2.5 * dn) / 20.0);
                lastDriveNormCtrl = dn;
            }
        }
    };

    // -----------------------------------------------------------------------------
    //  Coppia stereo
    // -----------------------------------------------------------------------------
    class V76Stereo
    {
    public:
        void prepare(double fs) noexcept { L.prepare(fs); R.prepare(fs); }
        void reset() noexcept { L.reset(); R.reset(); }
        void setParameters(float d, float g) noexcept { L.setParameters(d, g); R.setParameters(d, g); }
        void setDrive(float v) noexcept { L.setDrive(v); R.setDrive(v); }
        void setOutputGainDb(float v) noexcept { L.setOutputGainDb(v); R.setOutputGainDb(v); }
        void setAsymmetry(float v) noexcept { L.setAsymmetry(v); R.setAsymmetry(v); }
        void setCharacter(float v) noexcept { L.setCharacter(v); R.setCharacter(v); }
        void setSagAmount(float v) noexcept { L.setSagAmount(v); R.setSagAmount(v); }
        void setLowCut(int m) noexcept { L.setLowCut(m); R.setLowCut(m); }
        void setHFResonance(float v) noexcept { L.setHFResonance(v); R.setHFResonance(v); }
        void setFeedbackAmount(float v) noexcept { L.setFeedbackAmount(v); R.setFeedbackAmount(v); }
        void setHysteresis(float v) noexcept { L.setHysteresis(v); R.setHysteresis(v); }
        void setAutoGain(bool b) noexcept { L.setAutoGain(b); R.setAutoGain(b); }
        void setBypass(bool b) noexcept { L.setBypass(b); R.setBypass(b); }
        void process(float* l, float* r, int n) noexcept
        {
            for (int i = 0; i < n; ++i) { l[i] = L.processSample(l[i]); r[i] = R.processSample(r[i]); }
        }
        V76Stage L, R;
    };

} // namespace tube

using V76TubeStage = tube::V76Stage;