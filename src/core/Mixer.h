#pragma once
// Mixagem automática: reconhece o tipo de cada canal, decide volume, EQ, estéreo e pump. Sem JUCE.
#include "Dsp.h"
#include "Targets.h"
#include <atomic>
#include <mutex>
#include <string>
#include <thread>
namespace xm {
constexpr int numBands = 8, numThirds = 30; // terços de oitava de 25 Hz a 20 kHz
constexpr std::array<double, numBands> bandHz{50, 110, 230, 500, 1200, 3000, 7000, 12000};
using Curve = std::array<float, numThirds>;
inline double thirdHz(int i) { return 1000 * std::pow(10.0, (i - 16) / 10.0); }
inline Coeffs bandCoeffs(int i, double fs, double db) {
    const double f = std::min(bandHz[(size_t) i], fs * .45);
    if (i == 0) return Coeffs::shelf(fs, f, db, false);
    if (i == numBands - 1) return Coeffs::shelf(fs, f, db, true);
    return Coeffs::bell(fs, f, 0.9, db);
}
struct Audio { std::vector<float> l, r; double rate = 48000; int size() const { return (int) l.size(); } };

// Reconhece pelo nome da pista. Retorna autoType se não souber.
inline int typeFromName(std::string s) {
    for (char& c : s) c = (char) std::tolower((unsigned char) c);
    auto separator = [](char c) { return !std::isalnum((unsigned char) c); };
    // Palavras curtas só valem inteiras, para "chat" não virar hat nem "vox" virar outra coisa.
    auto has = [&](const char* w) {
        const std::string k(w);
        for (size_t p = s.find(k); p != std::string::npos; p = s.find(k, p + 1)) {
            const bool start = p == 0 || separator(s[p - 1]) || std::isdigit((unsigned char) s[p - 1]);
            size_t e = p + k.size(); if (e < s.size() && s[e] == 's') ++e;
            const bool end = e >= s.size() || separator(s[e]) || std::isdigit((unsigned char) s[e]);
            if (k.size() > 4 ? true : start && end) return true;
        }
        return false;
    };
    struct Rule { int type; std::vector<const char*> words; };
    static const std::vector<Rule> rules{
        {kick, {"kick", "kik", "bumbo", "bd"}},
        {snare, {"snare", "clap", "caixa", "sd", "rim"}},
        {hats, {"hat", "hihat", "hi-hat", "hh", "ohh", "chh", "ride", "crash", "cymbal", "shaker", "prato"}},
        {perc, {"perc", "percussion", "percussao", "tom", "conga", "bongo", "tribal"}},
        {drums, {"drum", "bateria", "beat", "batida"}},
        {bass, {"bass", "baixo", "sub", "bassline", "kb", "808", "reese"}},
        {voice, {"vocal", "voice", "vox", "voz", "vozes", "fala", "speech"}},
        {pad, {"pad", "ambient", "ambience", "ambiencia", "atmos", "atmosphere", "drone", "strings", "texture", "background"}},
        {fx, {"fx", "sfx", "efeito", "riser", "uplift", "downlift", "sweep", "impact", "noise", "zap", "squelch", "glitch", "reverb", "echo", "delay"}},
        {lead, {"lead", "melodia", "melody", "hook", "solo"}},
        {synth, {"synth", "acid", "arp", "pluck", "stab", "303", "seq", "bubble", "call", "resp", "response", "chord", "key", "alien", "growl", "wobble"}}};
    for (auto& r : rules) for (auto* w : r.words) if (has(w)) return r.type;
    return autoType;
}

// peakDb: pico. loudDb: nível RMS dos trechos fortes; é a referência da compressão.
// lossDb: quanto o volume do canal muda com todo o processamento, para o volume ser acertado depois deles.
struct Stats { bool valid = false; float lufs = -100, lossDb = 0, peakDb = -6, loudDb = -18; Curve curve{}; int guess = autoType; Curve after{}; bool hasAfter = false; float compMax = 0, compShift = 0; bool lowBody = false; }; // lowBody: quase todo o som está no grave que o corte do tipo tiraria. compShift: quanto o limiar desceu para a compressão atuar o esperado // after e compMax: som já processado, sem o ganho
inline float integrated(const Audio& a) { LoudnessMeter m; m.prepare(a.rate); m.process(a.l.data(), a.r.data(), a.size()); return m.integratedLufs(); }
// Potência total por terço de oitava, em dB. Todos os canais têm a mesma duração, então os valores são comparáveis entre eles.
inline Curve measureCurve(const Audio& a) {
    constexpr size_t N = 8192; std::vector<double> power(N / 2 + 1); std::vector<std::complex<double>> x(N);
    for (size_t p = 0; p + N <= a.l.size(); p += N / 2) {
        double any = 0;
        for (size_t i = 0; i < N; ++i) { const double w = 0.5 - 0.5 * std::cos(2 * pi * (double) i / N); x[i] = {a.l[p + i] * w, a.r[p + i] * w}; any += std::abs(a.l[p + i]) + std::abs(a.r[p + i]); }
        if (any < 1e-6) continue;
        fft(x); for (size_t k = 1; k < N / 2; ++k) power[k] += std::norm(x[k]) + std::norm(x[N - k]);
    }
    Curve c{};
    for (int i = 0; i < numThirds; ++i) {
        const double lo = thirdHz(i) * std::pow(10.0, -0.05) * N / a.rate, hi = thirdHz(i) * std::pow(10.0, 0.05) * N / a.rate; double e = 0;
        for (size_t k = (size_t) lo; k <= (size_t) hi + 1 && k < N / 2; ++k) { const double cover = std::min(hi, (double) k + .5) - std::max(lo, (double) k - .5); if (cover > 0) e += power[k] * cover; }
        c[(size_t) i] = (float) (10 * std::log10(e + 1e-12));
    }
    return c;
}
// Potência entre duas frequências, em dB.
inline float bandDb(const Curve& c, double lo, double hi) { double e = 1e-12; for (int i = 0; i < numThirds; ++i) if (thirdHz(i) >= lo && thirdHz(i) <= hi) e += std::pow(10.0, c[(size_t) i] / 10); return (float) (10 * std::log10(e)); }
constexpr double weightLo = 38, weightHi = 130; // faixa do peso do kick
// Palpite pelo som, usado só quando o nome da pista não ajuda.
inline int typeFromSound(const Audio& a, const Curve& c) {
    double low = 0, mid = 0, high = 0;
    for (int i = 0; i < numThirds; ++i) { const double e = std::pow(10.0, c[(size_t) i] / 10), f = thirdHz(i); (f < 160 ? low : f < 4000 ? mid : high) += e; }
    const double all = low + mid + high + 1e-20; low /= all; high /= all;
    const int hop = std::max(1, (int) (a.rate * .01)); std::vector<float> env; float peak = 0;
    for (int i = 0; i + hop <= a.size(); i += hop) { float m = 0; for (int k = i; k < i + hop; ++k) m = std::max(m, std::max(std::abs(a.l[(size_t) k]), std::abs(a.r[(size_t) k]))); env.push_back(m); peak = std::max(peak, m); }
    int hits = 0, loud = 0; bool armed = true;
    for (float e : env) { if (armed && e > peak * .5f) { ++hits; armed = false; } if (e < peak * .3f) armed = true; loud += e > peak * .3f; }
    const double sec = std::max(1.0, (double) env.size() * .01), rate = hits / sec, held = env.empty() ? 0 : (double) loud / (double) env.size();
    if (low > .6) return rate > .8 && rate < 3.3 ? kick : bass;
    if (low > .3 && rate > 1.5) return drums;
    if (high > .55) return hats;
    if (high > .15 && rate > .6 && rate < 1.6 && held < .35) return snare; // sem ruído agudo é nota curta, não caixa
    return held > .8 && rate < .7 ? pad : synth;
}
inline void measureLevels(const Audio& a, Stats& s) {
    const int hop = std::max(1, (int) (a.rate * .01)); std::vector<float> rms; float peak = 1e-6f;
    for (int i = 0; i + hop <= a.size(); i += hop) { double e = 0; for (int k = i; k < i + hop; ++k) { const float l = a.l[(size_t) k], r = a.r[(size_t) k]; e += .5 * (l * l + r * r); peak = std::max(peak, std::max(std::abs(l), std::abs(r))); } if (e / hop > 1e-7) rms.push_back((float) std::sqrt(e / hop)); }
    s.peakDb = gainToDb(peak); s.loudDb = s.peakDb - 9; if (!rms.empty()) { const auto at = rms.begin() + (std::ptrdiff_t) ((double) (rms.size() - 1) * .9); std::nth_element(rms.begin(), at, rms.end()); s.loudDb = gainToDb(*at); }
}
inline Stats measure(const Audio& a) { Stats s; s.lufs = integrated(a); s.valid = s.lufs > -50; if (s.valid) { measureLevels(a, s); s.curve = measureCurve(a); s.guess = typeFromSound(a, s.curve); } return s; }

constexpr float wholeKit = 1; // E: grupo de bateria com o kick dentro, em cima do resto da bateria
constexpr unsigned everyBeat = 0x1111; // padrão do kick em semicolcheias de um compasso: um bit por passo
struct Plan {
    bool valid = false; float gainDb = 0; std::array<float, numBands> eqDb{};
    float hpHz = 0, width = 1, monoHz = 0, duckDb = 0, duckBeats = .5f;
    float sat = 0, comp = 0, punch = 0, attackMs = 10, releaseMs = 80, peakDb = -6, loudDb = -18;
    unsigned steps = everyBeat; float targetLu = 0; std::array<float, numBands> spaceDb{}; std::array<int, numBands> spaceFor{}; // só para explicar: alvo de volume e quanto do EQ abre espaço, e para qual tipo
    bool sameTone(const Plan& p) const { return eqDb == p.eqDb && hpHz == p.hpHz && width == p.width && monoHz == p.monoHz && sat == p.sat && comp == p.comp && punch == p.punch && attackMs == p.attackMs && releaseMs == p.releaseMs && peakDb == p.peakDb && loudDb == p.loudDb; }
};
// O que o usuário mexeu em cima do automático. Tudo zero = só o automático.
struct Trims {
    std::array<float, numBands> eqDb{}; float hpHz = 0, sat = 0, comp = 0, punch = 0, duckDb = 0, width = 0; // hpHz: 0 = automático, até 19 = desligado
    bool any() const { for (float e : eqDb) if (e != 0) return true; return hpHz != 0 || sat != 0 || comp != 0 || punch != 0 || duckDb != 0 || width != 0; }
    Plan apply(Plan p) const {
        for (int b = 0; b < numBands; ++b) p.eqDb[(size_t) b] = std::clamp(p.eqDb[(size_t) b] + eqDb[(size_t) b], -18.0f, 18.0f);
        if (hpHz > 0) p.hpHz = hpHz < 20 ? 0 : hpHz;
        p.sat = std::clamp(p.sat + sat, 0.0f, 1.0f); p.comp = std::clamp(p.comp + comp, 0.0f, 1.0f); p.punch = std::clamp(p.punch + punch, 0.0f, 1.0f); p.duckDb = std::clamp(p.duckDb + duckDb, 0.0f, 24.0f); p.width = std::clamp(p.width + width, 0.0f, 2.0f); return p;
    }
};
// Saturação tipo fita com um pouco de assimetria. Usa a integral da curva (ADAA) para não gerar aliasing sem precisar de oversampling, ou seja, sem latência.
// Só a diferença para o som limpo passa por isso, então o agudo não perde nada.
struct Saturator {
    static constexpr double bias = .18;
    double last = 0, k = 0, slope = 1, offset = 0; void reset() { last = 0; }
    void setDrive(double drive) { k = drive; const double t = std::tanh(bias); slope = 1 - t * t; offset = t; }
    static double logCosh(double x) { const double a = std::abs(x); return a + std::log1p(std::exp(-2 * a)) - .6931471805599453; }
    double residual(double u) const { return (std::tanh(k * u + bias) - offset) / (k * slope) - u; }
    double integral(double u) const { return (logCosh(k * u + bias) / k - offset * u) / (k * slope) - .5 * u * u; }
    double tick(double u) { const double d = u - last, r = k < .02 ? 0 : std::abs(d) > 1e-4 ? (integral(u) - integral(last)) / d : residual(.5 * (u + last)); last = u; return u + r; }
};
struct Settings { int style = fullOn; float space = .6f, pump = .5f, width = .5f, color = .5f, bassTrim = 0, peakDb = -6; unsigned kickSteps = everyBeat, snareSteps = 0; }; // kickSteps: padrão ouvido, usado só nos estilos de batida quebrada

// Forma do pump: desce logo antes do kick e volta em release batidas. since e until: segundos desde o último kick e até o próximo.
inline float duckCurve(double since, double until, double beatSeconds, double release) {
    if (until < .004) return (float) (1 - until / .004);
    const double hold = .03, end = std::max(.06, beatSeconds * release);
    if (since <= hold) return 1;
    if (since >= end) return 0;
    return (float) (.5 + .5 * std::cos(pi * (since - hold) / (end - hold)));
}
inline float duckShape(double phase, double beatSeconds, double release = .5) { return duckCurve(phase * beatSeconds, (1 - phase) * beatSeconds, beatSeconds, release); } // kick em toda batida; phase de 0 a 1
// beat: posição na música, em batidas.
inline float duckAt(double beat, double beatSeconds, double release, unsigned pattern) {
    if (pattern == everyBeat || (pattern & 0xffff) == 0) return duckShape(beat - std::floor(beat), beatSeconds, release);
    const double pos = (beat - 4 * std::floor(beat / 4)) * 4; const int at = std::min(15, (int) pos); int back = 0, next = 1;
    while (!(pattern >> ((at - back + 16) % 16) & 1)) ++back;
    while (!(pattern >> ((at + next) % 16) & 1)) ++next;
    return duckCurve((pos - at + back) * beatSeconds / 4, (at + next - pos) * beatSeconds / 4, beatSeconds, release);
}
// Padrão do kick no trecho ouvido. marks: posição na gravação, batida da música naquele ponto e batidas por amostra.
struct Mark { int pos; double beat, perSample; };
inline unsigned kickPattern(const Audio& a, const std::vector<Mark>& marks, unsigned fallback = everyBeat) {
    if (marks.empty()) return fallback;
    const int hop = std::max(1, (int) (a.rate * .004)); std::vector<float> env; float peak = 0;
    for (int i = 0; i + hop <= a.size(); i += hop) { float m = 0; for (int k = i; k < i + hop; ++k) m = std::max(m, std::max(std::abs(a.l[(size_t) k]), std::abs(a.r[(size_t) k]))); env.push_back(m); peak = std::max(peak, m); }
    std::array<int, 16> hits{}; std::vector<long> bars; bool armed = true; size_t m = 0; int quiet = 0;
    for (size_t e = 0; e < env.size(); ++e) {
        const int at = (int) e * hop; while (m + 1 < marks.size() && marks[m + 1].pos <= at) ++m; const double beat = marks[m].beat + (at - marks[m].pos) * marks[m].perSample;
        const long bar = (long) std::floor(beat / 4); if (bars.empty() || bars.back() != bar) bars.push_back(bar);
        quiet = env[e] < peak * .3f ? quiet + 1 : 0; if (quiet >= 3) armed = true;
        if (armed && env[e] > peak * .5f) { armed = false; ++hits[(size_t) (((long) std::lround(beat * 4) % 16 + 16) % 16)]; }
    }
    unsigned out = 0; for (int i = 0; i < 16; ++i) if (hits[(size_t) i] * 2 >= std::max(2, (int) bars.size() - 1)) out |= 1u << i; // passos que se repetem em pelo menos metade dos compassos
    return out ? out : fallback;
}

// Processamento de um canal. Sem latência, para não mexer na compensação do Ableton.
class Strip {
public:
    void prepare(double sampleRate) { fs = sampleRate; smooth = 1 - std::exp(-(float) step / (float) (fs * .03)); reset({}); }
    void reset(const Plan& p) {
        target = now = p; force = true; count = 0; hpMix = p.hpHz > 0; sideMix = p.monoHz > 0; if (p.hpHz > 0) hpNow = p.hpHz; if (p.monoHz > 0) monoNow = p.monoHz;
        for (auto& c : eq) for (auto& b : c) b.reset();
        for (auto& c : hp) for (auto& b : c) b.reset();
        for (auto& b : side) b.reset();
        for (auto& b : dc) b.reset();
        for (auto& s : sat) s.reset();
        rms = 0; compDb = compPeak = punchDb = fast = slow = 0; update(); gain = gainT;
    }
    void set(const Plan& p) { target = p; }
    // duck: ganho do pump por amostra, já em escala linear (ou nullptr).
    void process(float* L, float* R, int n, const float* duck = nullptr) {
        for (int i = 0; i < n; ++i) {
            if (count-- <= 0) { count = step - 1; update(); }
            double x[2]{L[i], R[i]};
            for (int c = 0; c < 2; ++c) {
                auto& f = hp[(size_t) c]; const double one = f[0].tick(x[c]), y = soft ? one : f[1].tick(one); x[c] += (y - x[c]) * hpMix;
                for (int b = 0; b < numBands; ++b) if (used[(size_t) b]) x[c] = eq[(size_t) c][(size_t) b].tick(x[c]);
            }
            if (dynamics) {
                rms += (.5 * (x[0] * x[0] + x[1] * x[1]) - rms) * rmsC; const float over = 10 * std::log10((float) rms + 1e-9f) - compThr, knee = 6;
                const float red = over <= -knee / 2 ? 0 : over >= knee / 2 ? over * compSlope : compSlope * (over + knee / 2) * (over + knee / 2) / (2 * knee); compDb += (red - compDb) * (red > compDb ? atkC : relC); compPeak = std::max(compPeak, compDb);
                const float pk = (float) std::max(std::abs(x[0]), std::abs(x[1])); fast += (pk - fast) * (pk > fast ? fastA : envR); slow += (pk - slow) * (pk > slow ? slowA : envR);
                const float want = fast > 1e-4f ? std::min(now.punch * 6.0f, std::max(0.0f, gainToDb(fast / std::max(slow, 1e-5f))) * now.punch * .8f) : 0.0f; punchDb += (want - punchDb) * punchC;
                const double g = std::exp((punchDb - compDb) * .115129255f); x[0] *= g; x[1] *= g;
            }
            if (saturate) for (int c = 0; c < 2; ++c) x[c] = dc[(size_t) c].tick(sat[(size_t) c].tick(x[c] * satIn) * satOut);
            // Só o lateral perde grave: o centro do kick e do baixo não muda de fase.
            const double m = .5 * (x[0] + x[1]); double s = .5 * (x[0] - x[1]); const double sh = side[1].tick(side[0].tick(s)); s += (sh - s) * sideMix; s *= now.width;
            gain += (gainT - gain) * gainC; const double g = gain * (duck ? duck[i] : 1.0f);
            L[i] = (float) ((m + s) * g); R[i] = (float) ((m - s) * g);
        }
    }
    float compMeter() const { return compDb; }
    float takeCompPeak() { const float v = compPeak; compPeak = 0; return v; } // maior redução desde a última leitura
private:
    void update() {
        const float k = force ? 1.0f : smooth; auto go = [k](float& v, float t) { v += (t - v) * k; if (std::abs(t - v) < 1e-4f) v = t; };
        go(now.width, target.width); go(hpMix, target.hpHz > 0 ? 1.0f : 0.0f); go(sideMix, target.monoHz > 0 ? 1.0f : 0.0f);
        const float h0 = hpNow, m0 = monoNow; if (target.hpHz > 0) go(hpNow, target.hpHz); if (target.monoHz > 0) go(monoNow, target.monoHz);
        const bool wasSoft = soft; soft = target.hpHz < 40; // corte subsônico suave, para quase não mexer na fase do kick
        if (force || h0 != hpNow || soft != wasSoft) for (auto& c : hp) { c[0].c = Coeffs::highpass(fs, hpNow, soft ? .7071 : .5412); c[1].c = Coeffs::highpass(fs, hpNow, 1.3066); }
        if (force || m0 != monoNow) for (auto& b : side) b.c = Coeffs::highpass(fs, monoNow, .7071);
        for (int b = 0; b < numBands; ++b) {
            auto& v = now.eqDb[(size_t) b]; const float old = v; go(v, target.eqDb[(size_t) b]); used[(size_t) b] = used[(size_t) b] || v != 0;
            if (force || old != v) eq[0][(size_t) b].c = eq[1][(size_t) b].c = bandCoeffs(b, fs, v);
        }
        go(now.sat, target.sat); go(now.comp, target.comp); go(now.punch, target.punch);
        dynamics = now.comp > .001f || now.punch > .001f || std::abs(compDb) > .01f || std::abs(punchDb) > .01f; compThr = target.loudDb - 12 * now.comp; compSlope = now.comp <= 0 ? 0 : 1 - 1 / (1 + 3 * now.comp);
        saturate = saturate || now.sat > .001f; const double ref = dbToGain(target.peakDb); satIn = 1 / ref; satOut = ref; for (auto& s : sat) s.setDrive(3.0 * now.sat);
        if (force) for (auto& b : dc) b.c = Coeffs::highpass(fs, 4, .7071);
        auto c = [this](double sec) { return (float) (1 - std::exp(-1 / (fs * sec))); }; rmsC = c(.005); atkC = c(target.attackMs * .001); relC = c(target.releaseMs * .001); fastA = c(.0005); slowA = c(.02); envR = c(.06); punchC = c(.0005);
        gainT = dbToGain(target.gainDb); gainC = (float) (1 - std::exp(-1 / (fs * .02))); force = false;
    }
    static constexpr int step = 32;
    double fs = 48000; Plan target, now; bool force = true; int count = 0; float smooth = .02f, hpMix = 0, sideMix = 0, hpNow = 130, monoNow = 150, gain = 1, gainT = 1, gainC = .001f;
    std::array<std::array<Biquad, numBands>, 2> eq; std::array<std::array<Biquad, 2>, 2> hp; std::array<Biquad, 2> side, dc; std::array<bool, numBands> used{};
    std::array<Saturator, 2> sat; bool soft = false, dynamics = false, saturate = false; double rms = 0, satIn = 1, satOut = 1;
    float compDb = 0, compPeak = 0, punchDb = 0, fast = 0, slow = 0, compThr = 0, compSlope = 0, rmsC = 0, atkC = 0, relC = 0, fastA = 0, slowA = 0, envR = 0, punchC = 0;
};

// Divide o trabalho em até 3 threads, para não disputar o processador com o áudio do Ableton.
template <typename F> inline void parallelFor(int n, F work) {
    const int threads = std::min({n, 3, std::max(1, (int) std::thread::hardware_concurrency() / 2)}); std::atomic<int> next{0}; auto run = [&] { for (int i; (i = next++) < n;) work(i); };
    std::vector<std::thread> pool; for (int t = 1; t < threads; ++t) pool.emplace_back(run);
    run(); for (auto& t : pool) t.join();
}
struct Channel { int type = off, preset = 0; Stats stats; const Audio* audio = nullptr; float offsetDb = 0; Trims trims; Plan plan, measured; bool hasMeasured = false; }; // measured: som usado na última medida de lossDb
struct Result { bool valid = false; float commonDb = 0, peakDb = -100, lufsBefore = -100, lufsAfter = -100, peakBefore = -100; Curve before{}, after{}; bool hasCurves = false; };

// Ganhos de EQ (só cortes) que mais se aproximam da redução pedida em cada terço de oitava.
inline std::array<float, numBands> fitCuts(const Curve& want) {
    double A[numBands][numThirds], g[numBands]{};
    for (int b = 0; b < numBands; ++b) { const auto c = bandCoeffs(b, 96000, 1.0); for (int i = 0; i < numThirds; ++i) A[b][i] = c.magDb(thirdHz(i), 96000); }
    for (int it = 0; it < 150; ++it) for (int b = 1; b < numBands; ++b) {
        double num = 0, den = .3;
        for (int i = 0; i < numThirds; ++i) { double r = want[(size_t) i]; for (int k = 1; k < numBands; ++k) if (k != b) r -= g[k] * A[k][i]; num += A[b][i] * r; den += A[b][i] * A[b][i]; }
        g[b] = std::clamp(num / den, -4.0, 0.0);
    }
    std::array<float, numBands> o{}; for (int b = 0; b < numBands; ++b) o[(size_t) b] = g[b] > -.15 ? 0.0f : (float) g[b]; return o;
}

// Decide a mixagem inteira. keepCommon: folga já calculada antes, usada quando o áudio ouvido não está mais na memória.
inline Result solve(std::vector<Channel>& ch, const Settings& s, float keepCommon = 0, bool onlyTone = false) {
    auto active = [](const Channel& c) { return c.stats.valid && c.type != off && c.type != autoType; };
    Result out; std::array<double, numTypes> power{}; std::array<int, numTypes> count{};
    for (auto& c : ch) { c.plan = {}; if (active(c)) { ++count[(size_t) c.type]; out.valid = true; } }
    if (!out.valid) return out;
    const auto pre = [](const Channel& c) -> const Preset& { return presetFor(c.preset, c.type); };
    // Um "volume" por canal: o medido na entrada, ou já descontado o que o processamento tira.
    auto sumPower = [&](bool processed) { power.fill(0); for (auto& c : ch) if (active(c)) power[(size_t) c.type] += std::pow(10.0, (c.stats.lufs + (processed ? c.stats.lossDb : 0)) / 10); };
    auto total = [&](int t) { return (float) (10 * std::log10(power[(size_t) t])); };
    const bool hasKick = count[kick] > 0; const auto& style = styleInfo(s.style);
    auto level = [&](int t) { return t == drums && (hasKick || style.broken) ? drumsBeside(s.style) + (hasKick ? 0.0f : wholeKit) : targetLevel(s.style, t) + (t == bass ? s.bassTrim : 0.0f); };
    // Kick que toca pouco mede mais baixo em LUFS e em RMS, mesmo soando igual. E, conferido com kicks sintéticos: 2 por compasso perdem de 1 a 2 dB.
    int hits = 0; for (int i = 0; i < 16; ++i) hits += (int) (s.kickSteps >> i & 1); const float sparse = style.broken ? 3 * std::log10(4.0f / (float) std::clamp(hits, 1, 4)) : 0.0f;
    // Nível de referência: o kick manda; sem ele, a bateria, o baixo ou a média dos canais.
    auto balance = [&](bool processed) {
        // A referência sai sempre do som de entrada: mexer no timbre do kick muda só o ganho do próprio kick.
        sumPower(false); float ref = 0; auto loud = [&](const Channel& c) { return c.stats.lufs + (processed ? c.stats.lossDb : 0); };
        if (hasKick) ref = total(kick) + sparse; else if (count[drums]) ref = total(drums) - level(drums); else if (count[bass]) ref = total(bass) - level(bass);
        else { int n = 0; for (auto& c : ch) if (active(c)) { ref += c.stats.lufs - level(c.type); ++n; } ref /= (float) n; }
        sumPower(processed);
        for (auto& c : ch) {
            if (!active(c)) continue;
            const bool together = c.type == kick || c.type == bass || c.type == drums;
            // Camadas de kick, baixo e bateria mantêm o equilíbrio entre si; nos outros tipos, cada canal vai para o seu nível.
            const float have = together ? total(c.type) : loud(c), layers = together ? 0 : 5 * std::log10((float) count[(size_t) c.type]);
            c.plan.targetLu = level(c.type) + pre(c).level; c.plan.gainDb = std::clamp(ref - (c.type == kick ? sparse : 0) + c.plan.targetLu - layers - have, -24.0f, 24.0f);
        }
        // LUFS quase ignora o grave, então um kick com muito clique "mede" alto e o baixo acabaria mais forte que ele. Confere em RMS e abaixa o baixo se precisar.
        // Usa o kick de entrada: mexer no timbre dele não muda o baixo.
        if (hasKick && count[bass]) {
            double k = 0, b = 0;
            for (auto& c : ch) if (active(c)) {
                if (c.type == kick) k += std::pow(10.0, c.stats.loudDb / 10);
                if (c.type == bass) b += std::pow(10.0, (c.stats.loudDb + c.plan.gainDb - s.bassTrim + (processed && c.stats.hasAfter ? bandDb(c.stats.after, 20, 21000) - bandDb(c.stats.curve, 20, 21000) : 0)) / 10);
            }
            const float lead = (float) (10 * std::log10(k / b)) + level(kick) + sparse, fix = std::clamp(style.kickLead - lead, 0.0f, 6.0f);
            for (auto& c : ch) if (active(c) && c.type == bass) { c.plan.gainDb -= fix; c.plan.targetLu -= fix; }
        }
    };
    balance(false);
    for (auto& c : ch) {
        auto& p = c.plan; p.valid = true; p.peakDb = c.stats.peakDb; p.loudDb = c.stats.loudDb - c.stats.compShift; if (!active(c)) continue;
        const auto& f = profile(c.type); p.duckBeats = f.duckBeats; const float low = styleHp(s.style, c.type); p.hpHz = low; p.monoHz = f.monoHz; p.width = 1 + (f.width - 1) * s.width * 2; const bool isBass = c.type == bass; if (isBass) { p.monoHz = style.bassMonoHz; }
        Pump duck{f.duckDb, f.duckBeats}; for (const auto& [types, own] : {std::pair{std::array{(int) bass, (int) bass}, style.bassPump}, {std::array{(int) pad, (int) pad}, style.padPump}, {std::array{(int) lead, (int) synth}, style.leadPump}}) if (own.beats > 0 && (c.type == types[0] || c.type == types[1])) duck = own;
        p.duckDb = duck.db * s.pump * 2; p.duckBeats = duck.beats; p.steps = style.broken ? s.kickSteps | (style.snareDuck && c.type != snare ? s.snareSteps : 0) : everyBeat;
        // Canal que é quase só grave, mesmo com nome de synth: o corte do tipo apagaria o som. Fica com o grave e abaixa na batida como o baixo.
        const auto& own = pre(c); if (own.hpHz > 0) p.hpHz = own.hpHz; p.width = std::clamp(p.width + own.width, 0.0f, 2.0f); p.duckDb = std::max(0.0f, p.duckDb + own.duckDb);
        c.stats.lowBody = own.hpHz <= 0 && low >= 100 && bandDb(c.stats.curve, 20, low * .7) - bandDb(c.stats.curve, 20, 21000) > -.3f;
        if (c.stats.lowBody) { p.hpHz = styleHp(s.style, bass); p.width = 1; p.duckDb = std::max(p.duckDb, style.bassPump.db * s.pump * 2); p.duckBeats = style.bassPump.beats; }
        const auto& snd = sounds[(size_t) c.type]; const auto dose = [&](float base, float extra) { return std::clamp((base + extra) * s.color * 2, 0.0f, 1.0f); }; p.sat = dose(snd.sat, own.sat + (c.type == kick ? style.kickSat : isBass ? style.bassSat : 0)); p.comp = dose(snd.comp, own.comp + (isBass ? style.bassComp : 0)); p.punch = dose(snd.punch, own.punch); p.attackMs = snd.attackMs; p.releaseMs = snd.releaseMs;
    }
    // Espaço: onde um canal mais importante tem o seu miolo, os outros cedem até 4 dB. Abaixo de 120 Hz quem resolve é o corte de grave e o pump.
    for (auto& c : ch) if (active(c)) {
        Curve cut{}; std::array<int, numThirds> who{};
        for (auto& p : ch) if (&p != &c && active(p) && profile(p.type).priority > profile(c.type).priority) {
            const float top = *std::max_element(p.stats.curve.begin() + 7, p.stats.curve.end());
            for (int i = 7; i < numThirds - 1; ++i) {
                const float pl = p.stats.curve[(size_t) i]; if (pl < top - 10 || (p.type == kick && thirdHz(i) < 1000)) continue;
                const float over = c.stats.curve[(size_t) i] + c.plan.gainDb - (pl + p.plan.gainDb - 6); if (const float v = -std::min(4.0f, over * .5f); over > 0 && v < cut[(size_t) i]) { cut[(size_t) i] = v; who[(size_t) i] = p.type; }
            }
        }
        for (auto& v : cut) v *= std::min(1.0f, s.space * 1.25f);
        c.plan.eqDb = c.plan.spaceDb = fitCuts(cut);
        for (int b = 0; b < numBands; ++b) { float most = 0; for (int i = 0; i < numThirds; ++i) if (std::abs(std::log2(thirdHz(i) / bandHz[(size_t) b])) < .7 && cut[(size_t) i] < most) { most = cut[(size_t) i]; c.plan.spaceFor[(size_t) b] = who[(size_t) i]; } }
        // Timbre: compara o canal com o que se espera do tipo dele e corrige pela metade.
        const auto& k = c.stats.curve; const float top = *std::max_element(k.begin(), k.end());
        for (const auto& t : sounds[(size_t) c.type].tone) if (t.maxCut > 0 || t.maxBoost > 0) {
            float have = -200; for (int i = 0; i < numThirds; ++i) if (std::abs(std::log2(thirdHz(i) / bandHz[(size_t) t.band])) < .55) have = std::max(have, k[(size_t) i] - top);
            const float fix = std::clamp((t.refDb - have) * .5f, -t.maxCut, have > -60 ? t.maxBoost : 0.0f) * std::min(1.0f, s.color * 2); auto& e = c.plan.eqDb[(size_t) t.band]; e = std::clamp(e + fix, -7.0f, 5.0f); if (std::abs(e) < .15f) e = 0;
        }
        for (int b = 0; b < numBands; ++b) if (const float d = pre(c).eqDb[(size_t) b] + (c.type == kick ? style.kickEq[(size_t) b] : c.type == bass ? style.bassEq[(size_t) b] : c.type == snare ? style.snareEq[(size_t) b] : 0); d != 0) { auto& e = c.plan.eqDb[(size_t) b]; e = std::clamp(e + d * std::min(1.0f, s.color * 2), -10.0f, 6.0f); }
    }
    // Mede cada canal de novo já com corte, mono e EQ: grave estéreo e cortes tiram volume, e o equilíbrio tem que valer na saída.
    parallelFor((int) ch.size(), [&](int at) {
        auto& c = ch[(size_t) at]; if (!active(c) || !c.audio) return;
        Plan p = c.trims.apply(c.plan); p.gainDb = 0; if (c.hasMeasured && c.measured.sameTone(p)) return; // nada mudou no som deste canal
        // O limiar é acertado pelo som real: kick curto e pad longo pedem limiares bem diferentes para a mesma redução.
        const float wantComp = 1 + 7 * p.comp, slope = 1 - 1 / (1 + 3 * p.comp); Audio a;
        for (int pass = 0;; ++pass) {
            a = *c.audio; Strip st; st.prepare(a.rate); st.reset(p); st.process(a.l.data(), a.r.data(), a.size()); c.stats.compMax = st.takeCompPeak(); const float miss = wantComp - c.stats.compMax;
            if (pass == 3 || p.comp < .03f || std::abs(miss) < .4f) break;
            const float next = std::clamp(c.stats.compShift + miss / slope, -6.0f, 18.0f); if (std::abs(next - c.stats.compShift) < .1f) break;
            c.stats.compShift = next; p.loudDb = c.plan.loudDb = c.stats.loudDb - next;
        }
        c.measured = p; c.hasMeasured = true; c.stats.after = measureCurve(a); c.stats.hasAfter = true; const float l = integrated(a); c.stats.lossDb = l > -70 ? std::clamp(l - c.stats.lufs, -24.0f, 12.0f) : 0.0f;
        // LUFS quase não conta o grave: no kick, o volume é compensado pelo peso, senão qualquer realce de agudo tira potência.
        if (c.type == kick && l > -70) c.stats.lossDb = std::min(c.stats.lossDb, std::clamp(bandDb(c.stats.after, weightLo, weightHi) - bandDb(c.stats.curve, weightLo, weightHi), -24.0f, 12.0f));
    });
    balance(true);
    // Folga: soma os canais já processados e leva o pico ao alvo.
    int len = 0; double rate = 48000; for (auto& c : ch) if (c.audio && c.stats.valid) { len = std::max(len, c.audio->size()); rate = c.audio->rate; }
    out.commonDb = keepCommon;
    // Só refaz a folga se tiver o áudio de todos; senão a soma ficaria incompleta.
    bool complete = len > 0; for (auto& c : ch) if (c.stats.valid && !c.audio) complete = false;
    if (complete && !onlyTone) {
        Audio dry, wet; dry.rate = wet.rate = rate; dry.l.assign((size_t) len, 0); dry.r = wet.l = wet.r = dry.l;
        std::mutex sum;
        parallelFor((int) ch.size(), [&](int at) {
            auto& c = ch[(size_t) at]; if (!c.audio || !c.stats.valid) return;
            Audio a = *c.audio; { const std::lock_guard<std::mutex> g(sum); for (int i = 0; i < a.size(); ++i) { dry.l[(size_t) i] += a.l[(size_t) i]; dry.r[(size_t) i] += a.r[(size_t) i]; } }
            Plan p = c.trims.apply(c.plan); p.gainDb += c.offsetDb; { Strip st; st.prepare(rate); st.reset(p); st.process(a.l.data(), a.r.data(), a.size()); }
            const std::lock_guard<std::mutex> g(sum); for (int i = 0; i < a.size(); ++i) { wet.l[(size_t) i] += a.l[(size_t) i]; wet.r[(size_t) i] += a.r[(size_t) i]; }
        });
        float peak = 1e-9f; for (int i = 0; i < len; ++i) peak = std::max(peak, std::max(std::abs(wet.l[(size_t) i]), std::abs(wet.r[(size_t) i])));
        out.commonDb = std::clamp(s.peakDb - gainToDb(peak), -30.0f, 24.0f); out.peakDb = gainToDb(peak) + out.commonDb;
        out.peakBefore = 1e-9f; for (int i = 0; i < len; ++i) out.peakBefore = std::max(out.peakBefore, std::max(std::abs(dry.l[(size_t) i]), std::abs(dry.r[(size_t) i])));
        out.peakBefore = gainToDb(out.peakBefore); out.before = measureCurve(dry); out.after = measureCurve(wet); for (auto& v : out.after) v += out.commonDb; out.hasCurves = true;
        out.lufsBefore = integrated(dry); out.lufsAfter = integrated(wet) + out.commonDb;
    }
    // "Só volume geral" e canais sem som no trecho recebem apenas a folga, para manter a relação com o kick.
    for (auto& c : ch) c.plan.gainDb += out.commonDb;
    return out;
}
}
