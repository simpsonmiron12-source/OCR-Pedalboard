// FxSuite shared DSP core - linear-phase halfband oversampling (2x / 4x / 8x).
// Kaiser-windowed halfband FIR stages, polyphase, zero taps skipped.
// Latency is a whole number of base-rate samples so the host can compensate exactly.
#pragma once

#include "Common.h"

namespace fx {

class HalfbandStage
{
public:
    void design(int numTaps, double kaiserBeta)
    {
        N = numTaps | 1;
        const int c = (N - 1) / 2;
        h.assign((size_t) N, 0.0);
        auto bessel0 = [](double x) {
            double sum = 1.0, term = 1.0;
            for (int k = 1; k < 50; ++k) { term *= (x / (2.0 * k)) * (x / (2.0 * k)); sum += term; }
            return sum;
        };
        const double i0b = bessel0(kaiserBeta);
        double sum = 0.0;
        for (int n = 0; n < N; ++n)
        {
            const int m = n - c;
            const double sinc = m == 0 ? 0.5 : std::sin(kPi * 0.5 * m) / (kPi * m);
            const double r = (double) m / c;
            const double w = bessel0(kaiserBeta * std::sqrt(std::max(0.0, 1.0 - r * r))) / i0b;
            h[(size_t) n] = sinc * w;
            sum += h[(size_t) n];
        }
        for (auto& v : h) v /= sum; // unity DC gain
        // polyphase split (skipping exact zeros)
        for (int p = 0; p < 2; ++p)
        {
            phase[p].clear(); phaseIdx[p].clear();
            for (int n = p; n < N; n += 2)
                if (std::fabs(h[(size_t) n]) > 1e-12) { phase[p].push_back((float) h[(size_t) n]); phaseIdx[p].push_back(n / 2); }
        }
        dnCoef.clear(); dnIdx.clear();
        for (int n = 0; n < N; ++n)
            if (std::fabs(h[(size_t) n]) > 1e-12) { dnCoef.push_back((float) h[(size_t) n]); dnIdx.push_back(n); }
        histLen = 1;
        while (histLen < N + 2) histLen <<= 1;
        for (int ch = 0; ch < kMaxChannels; ++ch) { upHist[ch].assign((size_t) histLen * 2, 0.0f); dnHist[ch].assign((size_t) histLen * 2, 0.0f); }
        reset();
    }
    void reset()
    {
        for (int ch = 0; ch < kMaxChannels; ++ch)
        {
            std::fill(upHist[ch].begin(), upHist[ch].end(), 0.0f);
            std::fill(dnHist[ch].begin(), dnHist[ch].end(), 0.0f);
            upPos[ch] = dnPos[ch] = 0;
        }
    }
    int taps() const { return N; }

    // in: n samples, out: 2n samples
    void up(const float* in, float* out, int n, int ch)
    {
        auto& hist = upHist[ch];
        const int mask = histLen - 1;
        for (int i = 0; i < n; ++i)
        {
            upPos[ch] = (upPos[ch] + 1) & mask;
            hist[(size_t) upPos[ch]] = hist[(size_t) (upPos[ch] + histLen)] = in[i];
            const float* x = &hist[(size_t) (upPos[ch] + histLen)];
            for (int p = 0; p < 2; ++p)
            {
                float acc = 0.0f;
                const auto& co = phase[p];
                const auto& ix = phaseIdx[p];
                for (size_t k = 0; k < co.size(); ++k) acc += co[k] * x[-ix[k]];
                out[2 * i + p] = 2.0f * acc;
            }
        }
    }
    // in: 2n samples, out: n samples. Output is aligned to the even input sample so the
    // round-trip latency is a whole number of base-rate samples.
    void down(const float* in, float* out, int n, int ch)
    {
        auto& hist = dnHist[ch];
        const int mask = histLen - 1;
        for (int i = 0; i < n; ++i)
        {
            dnPos[ch] = (dnPos[ch] + 1) & mask;
            hist[(size_t) dnPos[ch]] = hist[(size_t) (dnPos[ch] + histLen)] = in[2 * i];
            const float* x = &hist[(size_t) (dnPos[ch] + histLen)];
            float acc = 0.0f;
            for (size_t k = 0; k < dnCoef.size(); ++k) acc += dnCoef[k] * x[-dnIdx[k]];
            out[i] = acc;
            dnPos[ch] = (dnPos[ch] + 1) & mask;
            hist[(size_t) dnPos[ch]] = hist[(size_t) (dnPos[ch] + histLen)] = in[2 * i + 1];
        }
    }

private:
    int N = 31, histLen = 64;
    std::vector<double> h;
    std::vector<float> phase[2];
    std::vector<int> phaseIdx[2];
    std::vector<float> dnCoef;
    std::vector<int> dnIdx;
    std::vector<float> upHist[kMaxChannels], dnHist[kMaxChannels];
    int upPos[kMaxChannels] {}, dnPos[kMaxChannels] {};
};

class Oversampler
{
public:
    // factorLog2: 0 = 1x, 1 = 2x, 2 = 4x, 3 = 8x
    void prepare(int factorLog2, int maxBlock)
    {
        stagesCount = clampv(factorLog2, 0, 3);
        static const int tapsPerStage[3] = { 47, 33, 17 }; // (taps-1) divisible by 2^(stage+1)
        for (int s = 0; s < stagesCount; ++s) stages[s].design(tapsPerStage[s], 8.0);
        const size_t big = (size_t) maxBlock << stagesCount;
        for (int ch = 0; ch < kMaxChannels; ++ch)
            for (int b = 0; b < 2; ++b) buf[ch][b].assign(big + 16, 0.0f);
        // latency in base-rate samples: stage s contributes (taps-1) samples at rate 2^(s+1), up+down
        double lat = 0.0;
        for (int s = 0; s < stagesCount; ++s) lat += (double) (tapsPerStage[s] - 1) / (double) (1 << (s + 1));
        latency = (int) std::lround(lat);
    }
    void reset() { for (int s = 0; s < stagesCount; ++s) stages[s].reset(); }
    int factor() const { return 1 << stagesCount; }
    int latencySamples() const { return latency; }

    // Returns pointer to oversampled buffer (n * factor samples).
    float* upsample(const float* in, int n, int ch)
    {
        if (stagesCount == 0)
        {
            std::copy(in, in + n, buf[ch][0].begin());
            return buf[ch][0].data();
        }
        const float* src = in;
        int len = n;
        int which = 0;
        for (int s = 0; s < stagesCount; ++s)
        {
            float* dst = buf[ch][which].data();
            stages[s].up(src, dst, len, ch);
            src = dst; len *= 2; which ^= 1;
        }
        lastUp[ch] = which ^ 1;
        return buf[ch][lastUp[ch]].data();
    }
    // Takes the oversampled buffer returned by upsample() (processed in place) back to base rate.
    void downsample(float* out, int n, int ch)
    {
        if (stagesCount == 0)
        {
            std::copy(buf[ch][0].begin(), buf[ch][0].begin() + n, out);
            return;
        }
        int which = lastUp[ch];
        int len = n << stagesCount;
        for (int s = stagesCount - 1; s >= 0; --s)
        {
            float* src = buf[ch][which].data();
            len /= 2;
            float* dst = s == 0 ? out : buf[ch][which ^ 1].data();
            stages[s].down(src, dst, len, ch);
            which ^= 1;
        }
    }

private:
    HalfbandStage stages[3];
    int stagesCount = 0, latency = 0;
    std::vector<float> buf[kMaxChannels][2];
    int lastUp[kMaxChannels] {};
};

} // namespace fx
