#pragma once
// Blocos de DSP sem dependência do JUCE, para testar o áudio isoladamente.
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <vector>
#if defined(__SSE__) || defined(_M_X64)
 #include <xmmintrin.h>
 #define XM_SSE 1
#endif
namespace xm {
constexpr double pi = 3.14159265358979323846;
inline float dbToGain(float db) { return std::pow(10.0f, db * 0.05f); }
inline float gainToDb(float g) { return 20.0f * std::log10(std::max(g, 1.0e-9f)); }

inline float dot(const float* a, const float* b, int n) {
    int i = 0; float sum = 0;
#ifdef XM_SSE
    __m128 acc = _mm_setzero_ps(), acc2 = _mm_setzero_ps();
    for (; i + 8 <= n; i += 8) {
        acc = _mm_add_ps(acc, _mm_mul_ps(_mm_loadu_ps(a + i), _mm_loadu_ps(b + i)));
        acc2 = _mm_add_ps(acc2, _mm_mul_ps(_mm_loadu_ps(a + i + 4), _mm_loadu_ps(b + i + 4)));
    }
    alignas(16) float t[4]; _mm_store_ps(t, _mm_add_ps(acc, acc2)); sum = t[0] + t[1] + t[2] + t[3];
#endif
    for (; i < n; ++i) sum += a[i] * b[i];
    return sum;
}

struct Coeffs {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    static Coeffs make(double b0, double b1, double b2, double a0, double a1, double a2) {
        return {b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0};
    }
    static Coeffs bell(double fs, double f, double q, double db) {
        const double A = std::pow(10.0, db / 40), w = 2 * pi * f / fs, al = std::sin(w) / (2 * q), c = std::cos(w);
        return make(1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    static Coeffs shelf(double fs, double f, double db, bool high) {
        const double A = std::pow(10.0, db / 40), w = 2 * pi * f / fs, s = high ? -1.0 : 1.0, c = std::cos(w);
        const double k = 2 * std::sqrt(A) * std::sin(w) / std::sqrt(2.0);
        return make(A * ((A + 1) - s * (A - 1) * c + k), s * 2 * A * ((A - 1) - s * (A + 1) * c), A * ((A + 1) - s * (A - 1) * c - k),
                    (A + 1) + s * (A - 1) * c + k, -s * 2 * ((A - 1) + s * (A + 1) * c), (A + 1) + s * (A - 1) * c - k);
    }
    static Coeffs highpass(double fs, double f, double q) {
        const double w = 2 * pi * f / fs, al = std::sin(w) / (2 * q), c = std::cos(w);
        return make((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    static Coeffs allpass(double fs, double f, double q) {
        const double w = 2 * pi * f / fs, al = std::sin(w) / (2 * q), c = std::cos(w);
        return make(1 - al, -2 * c, 1 + al, 1 + al, -2 * c, 1 - al);
    }
    double magDb(double f, double fs) const {
        const auto z = std::polar(1.0, -2 * pi * f / fs);
        return 20 * std::log10(std::abs((b0 + b1 * z + b2 * z * z) / (1.0 + a1 * z + a2 * z * z)));
    }
};
struct Biquad {
    Coeffs c; double s1 = 0, s2 = 0;
    void reset() { s1 = s2 = 0; }
    double tick(double x) {
        const double y = c.b0 * x + s1;
        s1 = c.b1 * x - c.a1 * y + s2 + 1.0e-20; s2 = c.b2 * x - c.a2 * y;
        return y;
    }
};

// Interpolador/decimador 4x de fase linear (sinc com janela de Kaiser).
struct Fir4x {
    static constexpr int phaseTaps = 48, taps = phaseTaps * 4;
    std::array<std::array<float, phaseTaps>, 4> up{}; // já invertidos no tempo
    std::array<float, taps + 1> down{};
    Fir4x() {
        std::array<double, taps + 1> h{}; double sum = 0;
        const double beta = 8, mid = taps / 2.0;
        auto bessel = [](double x) { double s = 1, t = 1; for (int k = 1; k < 40; ++k) { t *= (x / 2 / k) * (x / 2 / k); s += t; } return s; };
        for (int i = 0; i <= taps; ++i) {
            const double t = (i - mid) / 4, r = (i - mid) / mid;
            h[(size_t) i] = (t == 0 ? 1.0 : std::sin(pi * t) / (pi * t)) * bessel(beta * std::sqrt(std::max(0.0, 1 - r * r))) / bessel(beta);
            sum += h[(size_t) i];
        }
        for (int i = 0; i <= taps; ++i) down[(size_t) i] = (float) (h[(size_t) i] / sum);
        // h[taps] é ~0 na borda; a parte de subida usa os primeiros "taps" coeficientes.
        for (int p = 0; p < 4; ++p)
            for (int k = 0; k < phaseTaps; ++k) up[(size_t) p][(size_t) (phaseTaps - 1 - k)] = (float) (4 * h[(size_t) (k * 4 + p)] / sum);
    }
    static const Fir4x& get() { static const Fir4x f; return f; }
};
// Histórico contíguo: escreve duas vezes para o produto escalar nunca dar a volta.
template <int N> struct History {
    std::array<float, 2 * N> d{}; int pos = 0;
    void reset() { d.fill(0); pos = 0; }
    void push(float x) { d[(size_t) pos] = d[(size_t) (pos + N)] = x; if (++pos == N) pos = 0; }
    const float* data() const { return d.data() + pos; } // do mais antigo ao mais novo
};
struct Upsampler4 {
    History<Fir4x::phaseTaps> h;
    void reset() { h.reset(); }
    void tick(float x, float* out) {
        h.push(x); const auto& f = Fir4x::get();
        for (int p = 0; p < 4; ++p) out[p] = dot(h.data(), f.up[(size_t) p].data(), Fir4x::phaseTaps);
    }
    static constexpr int delay = Fir4x::phaseTaps / 2;
};
// Detector de true peak: interpolação 8x (sinc de Kaiser, 48 coeficientes por fase).
struct TruePeak8 {
    static constexpr int n = 48, delay = n / 2;
    struct Table {
        std::array<std::array<float, n>, 8> k{};
        Table() {
            auto bessel = [](double x) { double s = 1, t = 1; for (int i = 1; i < 40; ++i) { t *= (x / 2 / i) * (x / 2 / i); s += t; } return s; };
            for (int p = 0; p < 8; ++p) for (int i = 0; i < n; ++i) {
                const double t = i - (n / 2 - 1) - p / 8.0, r = t / (n / 2);
                k[(size_t) p][(size_t) i] = (float) ((std::abs(t) < 1e-12 ? 1 : std::sin(pi * t) / (pi * t)) * bessel(8 * std::sqrt(std::max(0.0, 1 - r * r))) / bessel(8));
            }
        }
    };
    static const Table& table() { static const Table t; return t; }
    History<n> h;
    void reset() { h.reset(); }
    float tick(float x) { // pico entre as amostras (atual - 24) e (atual - 23)
        h.push(x); float m = 0; for (auto& p : table().k) m = std::max(m, std::abs(dot(h.data(), p.data(), n))); return m;
    }
};
struct Downsampler4 {
    History<Fir4x::taps> h;
    void reset() { h.reset(); }
    float tick(const float* in) {
        // Pega a amostra na fase 0: atraso total (sobe + desce) de 48 amostras exatas.
        h.push(in[0]);
        const float y = dot(h.data(), Fir4x::get().down.data() + 1, Fir4x::taps);
        h.push(in[1]); h.push(in[2]); h.push(in[3]);
        return y;
    }
};
struct Delay {
    std::vector<float> d; size_t p = 0;
    void prepare(int n) { d.assign((size_t) std::max(n, 1), 0.0f); p = 0; len = n; }
    void reset() { std::fill(d.begin(), d.end(), 0.0f); }
    float tick(float x) { if (len <= 0) return x; const float y = d[p]; d[p] = x; if (++p == d.size()) p = 0; return y; }
    int len = 0;
};

// Loudness conforme ITU-R BS.1770 / EBU R128.
class LoudnessMeter {
public:
    void prepare(double fs) {
        rate = fs; blockLen = (int) std::lround(fs * 0.1);
        // Fórmulas gerais dos filtros K para qualquer sample rate.
        { const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196, K = std::tan(pi * f0 / fs), Vh = std::pow(10.0, G / 20), Vb = std::pow(Vh, 0.4996667741545416), a0 = 1 + K / Q + K * K;
          pre = {(Vh + Vb * K / Q + K * K) / a0, 2 * (K * K - Vh) / a0, (Vh - Vb * K / Q + K * K) / a0, 2 * (K * K - 1) / a0, (1 - K / Q + K * K) / a0}; }
        { const double f0 = 38.13547087602444, Q = 0.5003270373238773, K = std::tan(pi * f0 / fs), a0 = 1 + K / Q + K * K;
          rlb = {1, -2, 1, 2 * (K * K - 1) / a0, (1 - K / Q + K * K) / a0}; }
        reset();
    }
    void reset() {
        for (auto& c : f) for (auto& b : c) b.reset();
        for (auto& c : f) { c[0].c = pre; c[1].c = rlb; }
        ring.fill(0); hist.fill(0); histPower.fill(0); count = 0; acc = 0; blocks = 0; momentary = shortTerm = -100;
    }
    void process(const float* l, const float* r, int n) {
        for (int i = 0; i < n; ++i) {
            const double a = f[0][1].tick(f[0][0].tick(l[i])), b = f[1][1].tick(f[1][0].tick(r[i]));
            acc += a * a + b * b;
            if (++count == blockLen) endBlock();
        }
    }
    float momentaryLufs() const { return momentary; }
    float shortTermLufs() const { return shortTerm; }
    float integratedLufs() const {
        auto mean = [this](int from) { double p = 0, c = 0; for (int i = std::max(from, 0); i < bins; ++i) { p += histPower[(size_t) i]; c += (double) hist[(size_t) i]; } return c > 0 ? p / c : 0.0; };
        const double abs = mean(0); if (abs <= 0) return -100;
        const double gate = toLufs(abs) - 10;
        return (float) toLufs(mean((int) std::ceil((gate + 70) * 10)));
    }
private:
    static double toLufs(double p) { return p > 1e-10 ? -0.691 + 10 * std::log10(p) : -100; }
    void endBlock() {
        ring[(size_t) (blocks % 30)] = acc / blockLen; ++blocks; acc = 0; count = 0;
        auto last = [this](int n) { double s = 0; for (int i = 0; i < n; ++i) s += ring[(size_t) ((blocks - 1 - i + 3000) % 30)]; return s / n; };
        if (blocks >= 3000000) blocks = 30 + blocks % 30;
        if (blocks >= 4) {
            const double p = last(4), l = toLufs(p); momentary = (float) l;
            const int bin = (int) std::floor((l + 70) * 10);
            if (bin >= 0) { const auto b = (size_t) std::min(bin, bins - 1); ++hist[b]; histPower[b] += p; }
        }
        if (blocks >= 30) shortTerm = (float) toLufs(last(30));
    }
    static constexpr int bins = 900; // -70 a +20 LUFS, passo 0,1
    Coeffs pre, rlb; std::array<std::array<Biquad, 2>, 2> f; double rate = 48000, acc = 0; int blockLen = 4800, count = 0, blocks = 0;
    std::array<double, 30> ring{}; std::array<unsigned, bins> hist{}; std::array<double, bins> histPower{}; float momentary = -100, shortTerm = -100;
};

inline void fft(std::vector<std::complex<double>>& a) {
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap(a[i], a[j]); }
    for (size_t len = 2; len <= n; len <<= 1) {
        std::vector<std::complex<double>> w(len / 2);
        for (size_t k = 0; k < len / 2; ++k) w[k] = std::polar(1.0, -2 * pi * (double) k / (double) len);
        for (size_t i = 0; i < n; i += len) for (size_t k = 0; k < len / 2; ++k) { const auto u = a[i + k], v = a[i + k + len / 2] * w[k]; a[i + k] = u + v; a[i + k + len / 2] = u - v; }
    }
}
}
