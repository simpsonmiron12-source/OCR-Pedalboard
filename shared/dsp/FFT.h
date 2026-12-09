// FxSuite shared DSP core - radix-2 complex FFT (iterative, precomputed twiddles).
#pragma once

#include "Common.h"
#include <complex>

namespace fx {

using cfloat = std::complex<float>;

class FFT
{
public:
    explicit FFT(int order = 10) { init(order); }

    void init(int order)
    {
        N = 1 << order;
        tw.resize((size_t) N / 2);
        for (int i = 0; i < N / 2; ++i)
            tw[(size_t) i] = std::polar(1.0f, (float) (-kTwoPi * i / N));
        rev.resize((size_t) N);
        for (int i = 0; i < N; ++i)
        {
            int r = 0;
            for (int b = 0; b < order; ++b) if (i & (1 << b)) r |= 1 << (order - 1 - b);
            rev[(size_t) i] = r;
        }
    }
    int size() const { return N; }

    // In-place. inverse=true computes the unscaled inverse (caller divides by N).
    void transform(cfloat* x, bool inverse) const
    {
        for (int i = 0; i < N; ++i)
            if (i < rev[(size_t) i]) std::swap(x[i], x[rev[(size_t) i]]);
        for (int len = 2; len <= N; len <<= 1)
        {
            const int half = len >> 1, step = N / len;
            for (int i = 0; i < N; i += len)
                for (int j = 0; j < half; ++j)
                {
                    // explicit real arithmetic (std::complex '*' uses the slow NaN-safe __mulsc3 call)
                    const cfloat w = tw[(size_t) (j * step)];
                    const float wr = w.real(), wi = inverse ? -w.imag() : w.imag();
                    const cfloat b = x[i + j + half];
                    const float vr = b.real() * wr - b.imag() * wi, vi = b.real() * wi + b.imag() * wr;
                    const cfloat u = x[i + j];
                    x[i + j] = cfloat(u.real() + vr, u.imag() + vi);
                    x[i + j + half] = cfloat(u.real() - vr, u.imag() - vi);
                }
        }
    }

private:
    int N = 0;
    std::vector<cfloat> tw;
    std::vector<int> rev;
};

inline int nextPow2Order(int n)
{
    int o = 0;
    while ((1 << o) < n) ++o;
    return o;
}

} // namespace fx
