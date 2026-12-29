#pragma once
#include <cmath>
#include <algorithm>

namespace sb
{
constexpr int kBands = 6;       // 0 = low shelf, 1-4 = peak, 5 = high shelf
constexpr int kEQs = 3;         // 0 = EQ Pre (antes de Clip Color), 1 = EQ 1, 2 = EQ 2
constexpr int kSlots = 4;       // movimientos capturados
constexpr int kMotionHz = 60;
constexpr int kMotionMax = 480; // 8 s a 60 Hz
constexpr int kChunk = 32;

struct Coeffs { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };

// RBJ cookbook. type: 0 low shelf, 1 peak, 2 high shelf
inline Coeffs makeBand (int type, double sr, double freq, double gainDb, double q)
{
    const double pi = 3.14159265358979323846;
    freq = std::clamp (freq, 10.0, sr * 0.49);
    q = (type == 1) ? std::clamp (q, 0.1, 18.0) : std::clamp (q, 0.3, 2.0);
    const double A = std::pow (10.0, gainDb / 40.0);
    const double w0 = 2.0 * pi * freq / sr;
    const double c = std::cos (w0), s = std::sin (w0);
    const double alpha = s / (2.0 * q);
    double b0, b1, b2, a0, a1, a2;

    if (type == 1)
    {
        b0 = 1 + alpha * A;  b1 = -2 * c;  b2 = 1 - alpha * A;
        a0 = 1 + alpha / A;  a1 = -2 * c;  a2 = 1 - alpha / A;
    }
    else
    {
        const double beta = 2.0 * std::sqrt (A) * alpha;
        if (type == 0)
        {
            b0 = A * ((A + 1) - (A - 1) * c + beta);
            b1 = 2 * A * ((A - 1) - (A + 1) * c);
            b2 = A * ((A + 1) - (A - 1) * c - beta);
            a0 = (A + 1) + (A - 1) * c + beta;
            a1 = -2 * ((A - 1) + (A + 1) * c);
            a2 = (A + 1) + (A - 1) * c - beta;
        }
        else
        {
            b0 = A * ((A + 1) + (A - 1) * c + beta);
            b1 = -2 * A * ((A - 1) + (A + 1) * c);
            b2 = A * ((A + 1) + (A - 1) * c - beta);
            a0 = (A + 1) - (A - 1) * c + beta;
            a1 = 2 * ((A - 1) - (A + 1) * c);
            a2 = (A + 1) - (A - 1) * c - beta;
        }
    }
    Coeffs k;
    k.b0 = b0 / a0; k.b1 = b1 / a0; k.b2 = b2 / a0; k.a1 = a1 / a0; k.a2 = a2 / a0;
    return k;
}

inline double magnitudeDb (const Coeffs& k, double f, double sr)
{
    const double w = 2.0 * 3.14159265358979323846 * f / sr;
    const double cw = std::cos (w), sw = std::sin (w), c2 = std::cos (2 * w), s2 = std::sin (2 * w);
    const double nr = k.b0 + k.b1 * cw + k.b2 * c2, ni = -(k.b1 * sw + k.b2 * s2);
    const double dr = 1 + k.a1 * cw + k.a2 * c2,   di = -(k.a1 * sw + k.a2 * s2);
    return 10.0 * std::log10 ((nr * nr + ni * ni) / (dr * dr + di * di + 1e-20) + 1e-20);
}

struct Biquad
{
    Coeffs c;
    double z1 = 0, z2 = 0;
    inline float process (float x)
    {
        const double xd = x;
        const double y = c.b0 * xd + z1;
        z1 = c.b1 * xd - c.a1 * y + z2;
        z2 = c.b2 * xd - c.a2 * y;
        return (float) y;
    }
    void reset() { z1 = z2 = 0; }
};

// ---------- Distorsiones ----------
// Pre-distorsiones: 0 Clip Color, 1 Tube, 2 Diode, 3 Fold
inline float preShape (int type, float x)
{
    switch (type)
    {
        case 0: { const float c = std::clamp (x, -1.0f, 1.0f); return (c + 0.18f * std::sin (c * 4.712f)) / 1.18f; }
        case 1: return std::tanh (x + 0.25f) - std::tanh (0.25f);
        case 2: return x >= 0 ? 1.0f - std::exp (-x) : -0.8f * (1.0f - std::exp (x * 0.7f));
        default: return std::sin (x * 1.5708f);
    }
}

// Waveshaper agresivo
inline float waveShape (float x, float amt)
{
    const float v = x * (1.0f + amt * 40.0f);
    const float y = std::tanh (v) + 0.35f * amt * std::sin (v * 2.3f) + 0.2f * amt * std::sin (v * 5.1f);
    return y / (1.0f + 0.55f * amt);
}

// Distorsiones finales: 0 Warm, 1 Fuzz, 2 Destroy
inline float finalShape (int type, float x, float amt)
{
    switch (type)
    {
        case 0: return std::tanh (x * (1.0f + amt * 8.0f)) * 0.9f;
        case 1: { const float v = x * (1.0f + amt * 50.0f);
                  return (v > 0 ? std::tanh (v) : std::tanh (v * 0.35f) * 1.4f) * 0.7f; }
        default: { const float v = x * (1.0f + amt * 20.0f);
                   return (v - 2.0f * std::floor ((v + 1.0f) * 0.5f)) * 0.8f; }
    }
}
}
