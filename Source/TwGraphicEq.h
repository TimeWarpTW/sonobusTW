// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// TW266: a 10-band graphic EQ for the whole mix you hear (FX panel, under the Reverb).
// The sound part (Engine) runs on the audio thread; Params is what the sliders set and what is saved.

#pragma once

#include "JuceHeader.h"
#include <cmath>
#include <vector>
#include <complex>

namespace TwEq
{
    static constexpr int numBands = 10;
    static constexpr float maxDb = 12.0f;
    inline const float * bandFreqs() { static const float f[numBands] = { 31.25f, 62.5f, 125.0f, 250.0f, 500.0f, 1000.0f, 2000.0f, 4000.0f, 8000.0f, 16000.0f }; return f; }
    inline const char * bandName (int i) { static const char * n[numBands] = { "31", "63", "125", "250", "500", "1k", "2k", "4k", "8k", "16k" }; return n[jlimit(0, numBands - 1, i)]; }

    struct Params
    {
        bool enabled = false;
        float level = 0.0f;                 // dB, the "Level" slider (whole EQ louder/softer)
        float gains[numBands] = {};         // dB per band
        String preset = "Flat";             // the name shown on the preset button ("" = changed by hand)

        bool sameSound (const Params & o) const {
            if (level != o.level) return false;
            for (int i = 0; i < numBands; ++i) if (gains[i] != o.gains[i]) return false;
            return true;
        }
        void writeTo (ValueTree & t) const {
            t.setProperty("on", enabled, nullptr);
            t.setProperty("level", level, nullptr);
            for (int i = 0; i < numBands; ++i) t.setProperty("g" + String(i), gains[i], nullptr);
            t.setProperty("preset", preset, nullptr);
        }
        void readFrom (const ValueTree & t) {
            enabled = (bool) t.getProperty("on", enabled);
            level = jlimit(-maxDb, maxDb, (float) t.getProperty("level", level));
            for (int i = 0; i < numBands; ++i) gains[i] = jlimit(-maxDb, maxDb, (float) t.getProperty("g" + String(i), gains[i]));
            preset = t.getProperty("preset", preset).toString();
        }
    };

    // presets that come with the app (level, then 31 Hz .. 16 kHz)
    struct Preset { const char * name; float level; float g[numBands]; };
    inline const std::vector<Preset> & builtInPresets()
    {
        static const std::vector<Preset> p {
            { "Flat",            0, {  0,  0,  0,  0,  0,  0,  0,  0,  0,  0 } },
            { "Warm",            0, {  3,  3,  2,  1,  0, -1, -1, -2, -2, -3 } },
            { "Bright",          0, { -2, -1,  0,  0,  0,  1,  2,  3,  4,  4 } },
            { "Less boom",       0, { -6, -5, -4, -2,  0,  0,  0,  0,  0,  0 } },
            { "Less harsh",      0, {  0,  0,  0,  0,  0, -2, -4, -3, -1,  0 } },
            { "Voices up front", 0, { -3, -3, -2,  0,  3,  4,  3,  1,  0, -1 } },
            { "Laptop speakers", 0, { -6, -4, -2,  0,  1,  1,  0,  0,  0,  0 } },
            { "Earbuds",         0, {  2,  2,  1,  0,  0, -1, -2, -2, -1,  0 } },
            { "Jam room",        0, {  2,  1,  0, -1, -1,  0,  1,  2,  2,  1 } },
        };
        return p;
    }

    // one peaking filter (direct form 1: changing its settings while it plays doesn't pop)
    struct Peak
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        double x1[2] = {}, x2[2] = {}, y1[2] = {}, y2[2] = {};
        void set (double sr, double freq, double db, double q = 1.41)
        {
            freq = std::min(freq, sr * 0.45);
            const double A = std::pow(10.0, db / 40.0);
            const double w0 = MathConstants<double>::twoPi * freq / sr;
            const double alpha = std::sin(w0) / (2.0 * q);
            const double c = std::cos(w0);
            const double a0 = 1.0 + alpha / A;
            b0 = (1.0 + alpha * A) / a0; b1 = (-2.0 * c) / a0; b2 = (1.0 - alpha * A) / a0;
            a1 = (-2.0 * c) / a0;        a2 = (1.0 - alpha / A) / a0;
        }
        void reset() { for (int c = 0; c < 2; ++c) x1[c] = x2[c] = y1[c] = y2[c] = 0; }
        double magDb (double sr, double freq) const   // this filter's raise/lower at 'freq' (dB)
        {
            const std::complex<double> z = std::polar(1.0, MathConstants<double>::twoPi * freq / sr), zi = 1.0 / z;
            const auto h = (b0 + b1 * zi + b2 * zi * zi) / (1.0 + a1 * zi + a2 * zi * zi);
            return 20.0 * std::log10(std::max(1e-9, std::abs(h)));
        }
        inline float run (int ch, float x)
        {
            const double y = b0 * x + b1 * x1[ch] + b2 * x2[ch] - a1 * y1[ch] - a2 * y2[ch];
            x2[ch] = x1[ch]; x1[ch] = x; y2[ch] = y1[ch]; y1[ch] = (std::abs(y) < 1e-20 ? 0.0 : y);
            return (float) y;
        }
    };

    // the sound part: up to 2 channels. Settings glide (at most 0.5 dB per block) so moving a slider doesn't crackle.
    class Engine
    {
    public:
        void prepare (double sampleRate)
        {
            sr = sampleRate > 0 ? sampleRate : 48000.0;
            buildCorrection();
            for (int i = 0; i < numBands; ++i) { cur[i] = target[i]; bands[i].reset(); }
            applyGains();
            curLevel = targetLevel;
        }
        void setTarget (const Params & p) { for (int i = 0; i < numBands; ++i) target[i] = p.gains[i]; targetLevel = p.level; }
        void reset() { for (auto & b : bands) b.reset(); }

        void process (float * const * chans, int numChans, int numSamples)
        {
            bool moved = false;
            for (int i = 0; i < numBands; ++i) {
                if (cur[i] != target[i]) {
                    cur[i] = cur[i] < target[i] ? std::min(target[i], cur[i] + 0.5f) : std::max(target[i], cur[i] - 0.5f);
                    moved = true;
                }
            }
            if (moved) applyGains();
            const float startGain = Decibels::decibelsToGain(curLevel);
            if (curLevel != targetLevel) curLevel = curLevel < targetLevel ? std::min(targetLevel, curLevel + 0.5f) : std::max(targetLevel, curLevel - 0.5f);
            const float endGain = Decibels::decibelsToGain(curLevel);
            for (int ch = 0; ch < std::min(2, numChans); ++ch) {
                float * d = chans[ch];
                for (int n = 0; n < numSamples; ++n) {
                    float x = d[n];
                    for (int i = 0; i < numBands; ++i) if (inner[i] != 0.0) x = bands[i].run(ch, x);
                    d[n] = x * (startGain + (endGain - startGain) * (float) n / (float) numSamples);
                }
            }
        }

        // test copies: how much a steady tone at 'freq' is raised or lowered (dB) with these settings
        static float responseDb (const Params & p, double sampleRate, double freq)
        {
            Engine e; e.setTarget(p); e.prepare(sampleRate);
            const int n = (int) sampleRate;   // 1 second
            HeapBlock<float> buf(n);
            for (int i = 0; i < n; ++i) buf[i] = (float) std::sin(MathConstants<double>::twoPi * freq * i / sampleRate);
            float * chans[1] = { buf.get() };
            e.process(chans, 1, n);
            double in = 0, out = 0;
            for (int i = n / 2; i < n; ++i) { const double s = std::sin(MathConstants<double>::twoPi * freq * i / sampleRate); in += s * s; out += (double) buf[i] * buf[i]; }
            return (float) (10.0 * std::log10(out / in));
        }

    private:
        // Neighbouring bands overlap, so 10 sliders at -12 would add up to about -18 dB. Each filter's own gain
        // ('inner') is worked out so that at every slider's frequency the result is what that slider says.
        void buildCorrection()
        {
            const double proto = 12.0;
            double m[numBands][numBands];   // m[i][j]: dB at band i's frequency from band j's filter at +12 dB, per dB
            for (int j = 0; j < numBands; ++j) {
                Peak pk; pk.set(sr, bandFreqs()[j], proto);
                for (int i = 0; i < numBands; ++i) m[i][j] = pk.magDb(sr, std::min((double) bandFreqs()[i], sr * 0.45)) / proto;
            }
            // invert m (Gauss-Jordan)
            double a[numBands][2 * numBands];
            for (int i = 0; i < numBands; ++i) for (int j = 0; j < 2 * numBands; ++j) a[i][j] = j < numBands ? m[i][j] : (j - numBands == i ? 1.0 : 0.0);
            for (int c = 0; c < numBands; ++c) {
                int piv = c; for (int r = c + 1; r < numBands; ++r) if (std::abs(a[r][c]) > std::abs(a[piv][c])) piv = r;
                for (int j = 0; j < 2 * numBands; ++j) std::swap(a[c][j], a[piv][j]);
                const double d = a[c][c]; if (std::abs(d) < 1e-12) { corrOk = false; return; }
                for (int j = 0; j < 2 * numBands; ++j) a[c][j] /= d;
                for (int r = 0; r < numBands; ++r) if (r != c) { const double f = a[r][c]; for (int j = 0; j < 2 * numBands; ++j) a[r][j] -= f * a[c][j]; }
            }
            for (int i = 0; i < numBands; ++i) for (int j = 0; j < numBands; ++j) inv[i][j] = a[i][numBands + j];
            corrOk = true;
        }
        void applyGains()
        {
            for (int i = 0; i < numBands; ++i) {
                double g = cur[i];
                if (corrOk) { g = 0; for (int j = 0; j < numBands; ++j) g += inv[i][j] * cur[j]; }
                bool allZero = true; for (int j = 0; j < numBands; ++j) if (cur[j] != 0.0f) { allZero = false; break; }
                inner[i] = allZero ? 0.0 : jlimit(-30.0, 30.0, g);
                bands[i].set(sr, bandFreqs()[i], inner[i]);
            }
        }
        double inv[numBands][numBands] = {};
        double inner[numBands] = {};
        bool corrOk = false;
        double sr = 48000.0;
        Peak bands[numBands];
        float cur[numBands] = {}, target[numBands] = {};
        float curLevel = 0, targetLevel = 0;
    };
}
