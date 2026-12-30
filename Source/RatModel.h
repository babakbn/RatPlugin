#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>

class RatModel
{
public:
    void prepare (double sampleRate, int maxBlockSize, int numChannels)
    {
        sr = sampleRate;
        oversampling = std::make_unique<juce::dsp::Oversampling<float>> (
            (size_t) juce::jmax (1, numChannels),
            2,                                              // 2^2 = 4x oversampling
            juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR,
            true,                                           // max quality
            true);                                          // integer latency
        oversampling->initProcessing ((size_t) maxBlockSize);
        osRate = sr * (double) (1 << 2);
        reset();
    }

    void reset()
    {
        for (auto& s : st) s = ChannelState{};
    }

    int getLatencySamples() const
    {
        return oversampling ? (int) std::round (oversampling->getLatencyInSamples()) : 0;
    }

    void processBlock (juce::AudioBuffer<float>& buffer,
                       float dist, float filt, float vol)
    {
        if (oversampling == nullptr) return;

        juce::dsp::AudioBlock<float> block (buffer);
        auto osBlock = oversampling->processSamplesUp (block);

        const int osNum = (int) osBlock.getNumSamples();
        const int numCh = juce::jmin (2, (int) osBlock.getNumChannels());

        for (int ch = 0; ch < numCh; ++ch)
        {
            auto* data = osBlock.getChannelPointer ((size_t) ch);
            for (int i = 0; i < osNum; ++i)
                data[i] = processSample (data[i], dist, filt, vol, ch);
        }

        oversampling->processSamplesDown (block);
    }

private:
    struct ChannelState
    {
        float hpfIn_x1 = 0.0f, hpfIn_y1 = 0.0f;
        float vc       = 0.0f;   // voltage on the 1 uF gain-reference cap
        float uPrev    = 0.0f;   // previous feedback voltage (Vout - Vp)
        float lastOut  = 0.0f;   // for slew limiting
        float hpfOut_x1 = 0.0f, hpfOut_y1 = 0.0f;
        float filt_z1  = 0.0f;

        float distSm = 0.5f, filtSm = 0.3f, volSm = 0.7f;
    };

    std::array<ChannelState, 2> st;
    double sr     = 44100.0;
    double osRate = 176400.0;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;

    // Solve  G*u + 2*Is*sinh(u/nVt) = rhs  by Newton–Raphson
    static float solveDiode (float rhs, float G, float Is, float nVt)
    {
        const float arg    = juce::jlimit (-1.0e7f, 1.0e7f, rhs / (2.0f * Is));
        const float linear = rhs / G;
        const float diode  = nVt * std::asinh (arg);

        // pick the better initial guess: linear for tiny currents, diode for large
        float u = (std::abs (linear) < std::abs (diode)) ? linear : diode;
        u = juce::jlimit (-2.0f, 2.0f, u);

        for (int i = 0; i < 12; ++i)
        {
            const float e  = juce::jlimit (-25.0f, 25.0f, u / nVt);
            const float sh = std::sinh (e);
            const float ch = std::cosh (e);
            const float f  = G * u + 2.0f * Is * sh - rhs;
            float df       = G + 2.0f * Is * ch / nVt;
            if (df < 1.0e-12f) df = 1.0e-12f;
            const float du = f / df;
            u -= du;
            if (std::abs (du) < 1.0e-6f) break;
        }
        return juce::jlimit (-6.0f, 6.0f, u);
    }

    float processSample (float x, float dist, float filt, float vol, int ch)
    {
        auto& s = st[(size_t) ch];
        const float Ts = 1.0f / (float) osRate;
        const float pi = 3.14159265358979323846f;

        x = juce::jlimit (-10.0f, 10.0f, x);   // safety clamp (volts)

        // --- parameter smoothing (per oversampled sample) ---
        const float sc = 1.0f - std::exp (-Ts / 0.02f);   // ~20 ms
        s.distSm += sc * (dist - s.distSm);
        s.filtSm += sc * (filt - s.filtSm);
        s.volSm  += sc * (vol  - s.volSm);
        dist = s.distSm; filt = s.filtSm; vol = s.volSm;

        // 1) Input coupling HPF: 100 nF into 1 M  ->  ~1.6 Hz
        {
            const float fc = 1.59f;
            const float k  = pi * fc * Ts;
            const float b  = (1.0f - k) / (1.0f + k);
            const float a  = 1.0f / (1.0f + k);
            const float y  = b * s.hpfIn_y1 + a * (x - s.hpfIn_x1);
            s.hpfIn_x1 = x; s.hpfIn_y1 = y;
            x = y;
        }

        const float Vp = x;   // non-inverting input of the gain op-amp

        // 2) Gain stage
        // Zg = 1 k + 1 uF to ground (backward Euler)
        const float Rg   = 1000.0f;
        const float Cg   = 1.0e-6f;
        const float a_zg = Ts / (Cg * Rg);
        const float vcNew = (s.vc + a_zg * Vp) / (1.0f + a_zg);
        const float i_g   = (Vp - vcNew) / Rg;
        s.vc = vcNew;

        // Feedback resistor from the 100 k linear distortion pot: 1 k .. 100 k
        const float Rf = 1000.0f + dist * 99000.0f;

        // Effective compensation capacitance. The physical LM308 uses a 30 pF
        // cap between its comp pins; in this virtual-short model an effective
        // ~150 pF feedback cap reproduces the ~1 MHz GBW rolloff.
        const float Ccomp = 150.0e-12f;

        const float G   = 1.0f / Rf + Ccomp / Ts;
        const float rhs = i_g + (Ccomp / Ts) * s.uPrev;

        // Anti-parallel 1N914 pair
        const float u = solveDiode (rhs, G, 2.5e-9f, 0.045f);

        float Vout = Vp + u;

        // LM308 slew rate ~0.3 V/us
        const float maxStep = 0.3e6f * Ts;
        Vout = juce::jlimit (s.lastOut - maxStep, s.lastOut + maxStep, Vout);
        Vout = juce::jlimit (-7.5f, 7.5f, Vout);          // approx. 9 V rails
        s.lastOut = Vout;
        s.uPrev   = Vout - Vp;

        float y = Vout;

        // 3) Output coupling HPF: 1 uF into ~100 k  ->  ~1.6 Hz
        {
            const float fc = 1.59f;
            const float k  = pi * fc * Ts;
            const float b  = (1.0f - k) / (1.0f + k);
            const float a  = 1.0f / (1.0f + k);
            const float o  = b * s.hpfOut_y1 + a * (y - s.hpfOut_x1);
            s.hpfOut_x1 = y; s.hpfOut_y1 = o;
            y = o;
        }

        // 4) Filter: 1-pole LP, R = 3.3 k + pot(100 k), C = 2.2 nF
        {
            const float Rfilt = 3300.0f + filt * 100000.0f;
            const float Cfilt = 2.2e-9f;
            const float fc    = 1.0f / (2.0f * pi * Rfilt * Cfilt);
            const float alpha = std::exp (-2.0f * pi * fc * Ts);
            const float o     = (1.0f - alpha) * y + alpha * s.filt_z1;
            s.filt_z1 = o;
            y = o;
        }

        // 5) Volume (square-law taper)
        y *= vol * vol;

        return y;
    }
};
