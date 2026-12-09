// OCR Pedalboard - tuner pitch detection (YIN, de Cheveigne & Kawahara 2002) with a guard against locking onto
// a strong upper harmonic: instead of the first dip under a fixed threshold, it takes the first dip that comes
// close to the deepest one, so a loud 12th harmonic can't pull the reading sharp. Pure C++, unit-tested.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace fx::pedal {

class PitchDetector
{
public:
    // x: n samples at rate fs. Returns the fundamental in Hz, or 0 if there's no clear pitch.
    float detect(const float* x, int n, double fs, float minHz = 55.0f, float maxHz = 1400.0f)
    {
        const int W = n / 2;
        const int tauMax = std::min(W - 2, (int) (fs / minHz));
        const int tauMin = std::max(2, (int) (fs / maxHz));
        if (tauMax <= tauMin + 2) return 0.0f;
        double energy = 0.0;
        for (int j = 0; j < n; ++j) energy += (double) x[j] * x[j];
        if (std::sqrt(energy / n) < 0.002) return 0.0f;
        d.assign((size_t) tauMax + 2, 1.0f);
        double run = 0.0;
        for (int tau = 1; tau <= tauMax + 1; ++tau)
        {
            double s = 0.0;
            for (int j = 0; j < W; ++j) { const double v = (double) x[j] - x[j + tau]; s += v * v; }
            run += s;
            d[(size_t) tau] = (float) (run > 0.0 ? s * tau / run : 1.0);
        }
        float gmin = 1.0f;
        for (int tau = tauMin; tau <= tauMax; ++tau) gmin = std::min(gmin, d[(size_t) tau]);
        if (gmin > 0.35f) return 0.0f;                         // nothing periodic enough
        const float thr = gmin + 0.08f;
        int best = -1;
        for (int tau = tauMin; tau <= tauMax; ++tau)
            if (d[(size_t) tau] <= thr)
            {
                while (tau + 1 <= tauMax && d[(size_t) (tau + 1)] < d[(size_t) tau]) ++tau;
                best = tau;
                break;
            }
        if (best < 1) return 0.0f;
        const float a = d[(size_t) best - 1], b = d[(size_t) best], c = d[(size_t) best + 1];
        const float den = a - 2.0f * b + c;
        const float shift = std::fabs(den) > 1.0e-9f ? 0.5f * (a - c) / den : 0.0f;
        return (float) (fs / (best + std::max(-1.0f, std::min(1.0f, shift))));
    }

private:
    std::vector<float> d;
};

} // namespace fx::pedal
