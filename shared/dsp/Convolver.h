// FxSuite shared DSP core - uniformly partitioned overlap-save FFT convolution.
// Used by the Convolution Reverb and the Linear Phase EQ.
// Latency = partition size. IR changes crossfade over one partition (no clicks).
#pragma once

#include "FFT.h"
#include <atomic>

namespace fx {

struct IRSet
{
    int numChannels = 0, numParts = 0, B = 0, length = 0;
    std::vector<std::vector<std::vector<cfloat>>> parts; // [ch][part][B+1]

    void build(const std::vector<std::vector<float>>& ir, int partitionSize, int maxParts)
    {
        B = partitionSize;
        numChannels = std::max(1, (int) std::min<size_t>(ir.size(), 2));
        length = 0;
        for (auto& c : ir) length = std::max(length, (int) c.size());
        numParts = std::max(1, std::min(maxParts, (length + B - 1) / B));
        FFT fft(nextPow2Order(2 * B));
        std::vector<cfloat> tmp((size_t) (2 * B));
        parts.assign((size_t) numChannels, std::vector<std::vector<cfloat>>((size_t) numParts, std::vector<cfloat>((size_t) B + 1)));
        for (int c = 0; c < numChannels; ++c)
        {
            const auto& src = ir.empty() ? std::vector<float>() : ir[(size_t) std::min(c, (int) ir.size() - 1)];
            for (int p = 0; p < numParts; ++p)
            {
                std::fill(tmp.begin(), tmp.end(), cfloat());
                for (int i = 0; i < B; ++i)
                {
                    const size_t idx = (size_t) (p * B + i);
                    if (idx < src.size()) tmp[(size_t) i] = src[idx];
                }
                fft.transform(tmp.data(), false);
                std::copy(tmp.begin(), tmp.begin() + B + 1, parts[(size_t) c][(size_t) p].begin());
            }
        }
    }
};

class Convolver
{
public:
    void prepare(int partitionSize, int maxParts)
    {
        B = partitionSize;
        P = std::max(1, maxParts);
        fft.init(nextPow2Order(2 * B));
        for (int c = 0; c < kMaxChannels; ++c)
        {
            fdl[c].assign((size_t) P, std::vector<cfloat>((size_t) B + 1));
            inBuf[c].assign((size_t) (2 * B), 0.0f);
            outBuf[c].assign((size_t) B, 0.0f);
        }
        work.assign((size_t) (2 * B), cfloat());
        acc.assign((size_t) B + 1, cfloat());
        tmpOld.assign((size_t) B, 0.0f);
        reset();
    }
    void reset()
    {
        for (int c = 0; c < kMaxChannels; ++c)
        {
            for (auto& v : fdl[c]) std::fill(v.begin(), v.end(), cfloat());
            std::fill(inBuf[c].begin(), inBuf[c].end(), 0.0f);
            std::fill(outBuf[c].begin(), outBuf[c].end(), 0.0f);
        }
        fill = 0; pos = 0;
        oldSet = nullptr;
    }
    int latencySamples() const { return B; }
    int partitionSize() const { return B; }
    int maxPartitions() const { return P; }

    // Audio thread. The set must stay alive until the crossfade has finished (one partition later).
    void setIR(const IRSet* s)
    {
        if (s == current) return;
        oldSet = current;
        current = s;
        fadePending = true;
    }
    const IRSet* currentIR() const { return current; }
    bool isFading() const { return oldSet != nullptr; }
    const IRSet* fadingFrom() const { return oldSet; }

    void process(float* const* io, int numCh, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            for (int c = 0; c < numCh; ++c)
            {
                inBuf[c][(size_t) (B + fill)] = io[c][i];
                io[c][i] = outBuf[c][(size_t) fill];
            }
            if (++fill == B)
            {
                fill = 0;
                const bool fading = fadePending;
                fadePending = false;
                for (int c = 0; c < numCh; ++c) processBlock(c, fading);
                if (!fading) oldSet = nullptr;
                pos = (pos + 1) % P;
            }
        }
    }

private:
    void convolveWith(const IRSet* s, int c, float* out)
    {
        if (s == nullptr) { std::fill(out, out + B, 0.0f); return; }
        std::fill(acc.begin(), acc.end(), cfloat());
        const auto& irc = s->parts[(size_t) std::min(c, s->numChannels - 1)];
        const int parts = std::min(s->numParts, P);
        for (int p = 0; p < parts; ++p)
        {
            const auto& X = fdl[c][(size_t) ((pos - p + P) % P)];
            const auto& H = irc[(size_t) p];
            // plain real arithmetic: std::complex '*' goes through the slow NaN-checking __mulsc3 path
            const float* x = reinterpret_cast<const float*>(X.data());
            const float* h = reinterpret_cast<const float*>(H.data());
            float* a = reinterpret_cast<float*>(acc.data());
            for (int k = 0; k <= B; ++k)
            {
                const float xr = x[2 * k], xi = x[2 * k + 1], hr = h[2 * k], hi = h[2 * k + 1];
                a[2 * k]     += xr * hr - xi * hi;
                a[2 * k + 1] += xr * hi + xi * hr;
            }
        }
        for (int k = 0; k <= B; ++k) work[(size_t) k] = acc[(size_t) k];
        for (int k = 1; k < B; ++k) work[(size_t) (2 * B - k)] = std::conj(acc[(size_t) k]);
        fft.transform(work.data(), true);
        const float scale = 1.0f / (float) (2 * B);
        for (int k = 0; k < B; ++k) out[k] = work[(size_t) (B + k)].real() * scale;
    }

    void processBlock(int c, bool fading)
    {
        for (int k = 0; k < 2 * B; ++k) work[(size_t) k] = inBuf[c][(size_t) k];
        fft.transform(work.data(), false);
        std::copy(work.begin(), work.begin() + B + 1, fdl[c][(size_t) pos].begin());
        std::copy(inBuf[c].begin() + B, inBuf[c].end(), inBuf[c].begin());

        convolveWith(current, c, outBuf[c].data());
        if (fading)
        {
            convolveWith(oldSet, c, tmpOld.data());
            for (int k = 0; k < B; ++k)
            {
                const float t = (float) (k + 1) / (float) B;
                outBuf[c][(size_t) k] = outBuf[c][(size_t) k] * t + tmpOld[(size_t) k] * (1.0f - t);
            }
        }
    }

    int B = 512, P = 1, fill = 0, pos = 0;
    FFT fft;
    std::vector<std::vector<cfloat>> fdl[kMaxChannels];
    std::vector<float> inBuf[kMaxChannels], outBuf[kMaxChannels], tmpOld;
    std::vector<cfloat> work, acc;
    const IRSet* current = nullptr;
    const IRSet* oldSet = nullptr;
    bool fadePending = false;
};

// Lock-free hand-over of IR sets built on a background thread.
// Four slots: the writer never touches the slot being played, faded from, or waiting to be picked up.
class IRExchange
{
public:
    static constexpr int kSlots = 4;

    // ---- writer (background / message thread) ----
    IRSet& beginWrite()
    {
        const int a = active.load(), f = fading.load(), r = ready.load();
        for (int s = 0; s < kSlots; ++s)
            if (s != a && s != f && s != r) { writing = s; break; }
        return slots[writing];
    }
    void endWrite()
    {
        const int prev = ready.exchange(writing);
        (void) prev; // an unconsumed older set is simply superseded
    }

    // ---- reader (audio thread) ----
    const IRSet* poll(Convolver& conv)
    {
        // finished fade? release the old slot
        if (!conv.isFading()) fading.store(-1);
        const int r = ready.exchange(-1);
        if (r >= 0)
        {
            fading.store(active.load());
            active.store(r);
            conv.setIR(&slots[r]);
        }
        return conv.currentIR();
    }

private:
    IRSet slots[kSlots];
    std::atomic<int> active { -1 }, fading { -1 }, ready { -1 };
    int writing = 0;
};

} // namespace fx
