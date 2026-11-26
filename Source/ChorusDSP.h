#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include <vector>
#include <algorithm>

// Motor de chorus estilo BBD, modelado a partir del esquemático del Boss CH-1:
//
//   entrada -> IC1a (limitador con zeners D3/D4)
//           -> filtro pasa-bajos previo al BBD (Q3)
//           -> BBD MN3007 (1024 etapas) con reloj barrido por LFO triangular (IC4 + IC3 MN3101)
//           -> filtro pasa-bajos posterior al BBD (Q10)
//           -> EQ tipo "tilt" LO..HI solo sobre la señal del efecto (VR2 / IC5a)
//           -> E.LEVEL (VR1) -> se suma al directo
//
// Los valores de "tuning" son ESTIMADOS (no medidos): son lo primero que hay que
// ajustar de oído comparando con un CH-1 real.
namespace fc1
{
namespace tuning
{
    constexpr float centerDelayMs = 6.0f;    // retardo central del BBD
    constexpr float maxSweepMs    = 4.0f;    // barrido (+/-) con DEPTH al máximo
    constexpr float rateMinHz     = 0.1f;
    constexpr float rateMaxHz     = 13.0f;
    constexpr float rateCentreHz  = 1.5f;    // valor que cae en la posición de las 12 en punto
    constexpr float bbdCutoffHz   = 8000.0f; // pasa-bajos antes y después del BBD
    constexpr float eqPivotHz     = 1000.0f; // punto de giro del EQ
    constexpr float eqRangeDb     = 9.0f;    // +/- dB en los extremos LO / HI
    constexpr float wetMaxGain    = 1.0f;    // ganancia del efecto con E.LEVEL al máximo
    constexpr float clipThreshold = 0.7f;    // umbral del limitador de entrada (zeners)
}

// ---------------------------------------------------------------------------
struct OnePoleLP
{
    void setCutoff (double fs, float fc)
    {
        g = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * fc / (float) fs);
    }
    float process (float x) { z += g * (x - z); return z; }
    void reset() { z = 0.0f; }

    float g = 0.5f, z = 0.0f;
};

struct BiquadLP
{
    void set (double fs, float fc, float q)
    {
        fc = std::min (fc, 0.45f * (float) fs);
        const float w0    = juce::MathConstants<float>::twoPi * fc / (float) fs;
        const float cosw  = std::cos (w0);
        const float alpha = std::sin (w0) / (2.0f * q);
        const float a0    = 1.0f + alpha;
        b0 = (1.0f - cosw) * 0.5f / a0;
        b1 = (1.0f - cosw) / a0;
        b2 = b0;
        a1 = -2.0f * cosw / a0;
        a2 = (1.0f - alpha) / a0;
    }
    float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() { z1 = z2 = 0.0f; }

    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
};

// Pasa-bajos de 3er orden (biquad + 1 polo), como el filtro de 3 capacitores del CH-1
struct Lowpass3
{
    void set (double fs, float fc)
    {
        bq.set (fs, fc, 0.7071f);
        op.setCutoff (fs, std::min (fc * 1.8f, 0.45f * (float) fs));
    }
    float process (float x) { return op.process (bq.process (x)); }
    void reset() { bq.reset(); op.reset(); }

    BiquadLP bq;
    OnePoleLP op;
};

// Línea de retardo fraccional con interpolación Hermite (cúbica)
class FractionalDelay
{
public:
    void prepare (int maxDelaySamples)
    {
        int n = 1;
        while (n < maxDelaySamples + 8) n <<= 1;
        buf.assign ((size_t) n, 0.0f);
        mask = n - 1;
        w = 0;
    }
    void reset() { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }

    void push (float x) { buf[(size_t) w] = x; w = (w + 1) & mask; }

    // delaySamples >= 1; 1 = la muestra anterior a la última escrita
    float read (float delaySamples) const
    {
        const int   f    = (int) delaySamples;
        const float frac = delaySamples - (float) f;
        const float t    = 1.0f - frac;
        const int   latest = w - 1;
        const int   i1   = latest - f;
        const int   i0   = i1 - 1;

        const float xm1 = buf[(size_t) ((i0 - 1) & mask)];
        const float x0  = buf[(size_t) ((i0)     & mask)];
        const float x1  = buf[(size_t) ((i1)     & mask)];
        const float x2  = buf[(size_t) ((i1 + 1) & mask)];

        const float c0 = x0;
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + c0;
    }

private:
    std::vector<float> buf;
    int mask = 0, w = 0;
};

// ---------------------------------------------------------------------------
class BBDChorus
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        delay.prepare ((int) std::ceil (0.05 * fs));
        preLP.set (fs, tuning::bbdCutoffHz);
        postLP.set (fs, tuning::bbdCutoffHz);
        eqLP.setCutoff (fs, tuning::eqPivotHz);
        lfoSmooth.setCutoff (fs, 60.0f);
        reset();
    }

    void reset()
    {
        delay.reset();
        preLP.reset();
        postLP.reset();
        eqLP.reset();
        lfoSmooth.reset();
        phase = 0.0f;
    }

    // Devuelve SOLO la señal del efecto (ya con E.LEVEL aplicado).
    // depth, eq, level en 0..1 (eq: 0 = LO, 0.5 = plano, 1 = HI)
    float process (float in, float rateHz, float depth, float eq, float level)
    {
        // IC1a: limitador suave (zeners) antes del BBD
        float x = softClip (in);

        // Q3: filtro anti-aliasing previo al BBD
        x = preLP.process (x);

        // LFO triangular (IC4), suavizado por el RC del control de reloj
        phase += rateHz / (float) fs;
        phase -= std::floor (phase);
        const float tri = 4.0f * std::abs (phase - 0.5f) - 1.0f;   // -1..1
        const float lfo = lfoSmooth.process (tri);

        // MN3007: el retardo sigue al reloj, que lo barre el LFO
        const float delayMs = tuning::centerDelayMs + depth * tuning::maxSweepMs * lfo;
        const float delaySamples = std::max (2.0f, delayMs * 0.001f * (float) fs);

        delay.push (x);
        float wet = delay.read (delaySamples);

        // Q10: filtro de reconstrucción posterior al BBD
        wet = postLP.process (wet);

        // EQ tilt (LO..HI) solo sobre el efecto
        const float lo = eqLP.process (wet);
        const float hi = wet - lo;
        const float tiltDb = (eq * 2.0f - 1.0f) * tuning::eqRangeDb;
        const float gLo = juce::Decibels::decibelsToGain (-tiltDb);
        const float gHi = juce::Decibels::decibelsToGain (tiltDb);
        wet = lo * gLo + hi * gHi;

        return wet * level * tuning::wetMaxGain;
    }

private:
    static float softClip (float x)
    {
        const float t = tuning::clipThreshold;
        const float a = std::abs (x);
        if (a <= t) return x;
        const float y = t + (1.0f - t) * std::tanh ((a - t) / (1.0f - t));
        return x < 0.0f ? -y : y;
    }

    double fs = 44100.0;
    FractionalDelay delay;
    Lowpass3 preLP, postLP;
    OnePoleLP eqLP, lfoSmooth;
    float phase = 0.0f;
};

} // namespace fc1
