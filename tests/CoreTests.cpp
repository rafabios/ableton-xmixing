#include "Explain.h"
#include <cstdio>
#include <random>
using namespace xm;
static int fails = 0;
static void check(bool ok, const std::string& t) { std::printf("%s  %s\n", ok ? "ok  " : "FALHA", t.c_str()); if (!ok) ++fails; }
static std::string num(double v) { char b[32]; std::snprintf(b, sizeof b, "%.2f", v); return b; }
static constexpr double fs = 48000, beat = 60 / 145.0;
template <typename F> static Audio make(double sec, F f) { Audio a; a.rate = fs; for (int i = 0; i < (int) (sec * fs); ++i) { const auto v = f(i / fs); a.l.push_back((float) v.first); a.r.push_back((float) v.second); } return a; }
using P = std::pair<double, double>;
static Audio kickA(double g) { return make(12, [g](double t) { const double k = std::fmod(t, beat), v = g * std::sin(2 * pi * (50 * k + 4 * (1 - std::exp(-k * 45)))) * std::exp(-k * 12); return P(v, v); }); }
static Audio bassA(double g) { return make(12, [g](double t) { const double s = std::fmod(t, beat / 4); double v = std::fmod(t, beat) < beat / 4 ? 0 : 0; if (std::fmod(t, beat) >= beat / 4) for (int h = 1; h < 12; ++h) v += std::sin(2 * pi * 55 * h * s) / h; v *= g * std::exp(-s * 14); return P(v, v); }); }
static Audio leadA(double g, double hz = 660) { return make(12, [=](double t) { double l = 0, r = 0; for (int h = 1; h < 14; ++h) { l += std::sin(2 * pi * hz * h * t) / h; r += std::sin(2 * pi * hz * h * t + h) / h; } const double e = std::exp(-std::fmod(t, beat / 2) * 14); return P(g * l * e, g * r * e); }); }
static Audio hatA(double g) { std::mt19937 rng(1); std::uniform_real_distribution<double> u(-1, 1); double z = 0; return make(12, [=](double t) mutable { const double n = u(rng), v = g * (n - z) * std::exp(-std::fmod(t + beat / 2, beat) * 40); z = n; return P(v, v); }); }
static Audio padA(double g) { return make(12, [g](double t) { double l = 0, r = 0; for (double f : {220., 277., 330., 660., 990., 1320.}) { l += std::sin(2 * pi * f * t); r += std::sin(2 * pi * f * t + 1); } return P(g * l, g * r); }); }
static float level(const Channel& c) { Audio a = *c.audio; Strip s; s.prepare(fs); s.reset(c.plan); s.process(a.l.data(), a.r.data(), a.size()); return integrated(a); }

int main() {
    struct N { const char* n; int t; };
    for (auto x : {N{"Kick 01", kick}, {"KICK", kick}, {"Rolling Bass", bass}, {"2-Bassline", bass}, {"Baixo", bass}, {"Closed Hats", hats}, {"HH open", hats}, {"Clap+Snare", snare}, {"Lead Acid", lead}, {"303", synth}, {"Vox chop", voice}, {"Pad Atmos", pad}, {"FX Riser", fx}, {"Drums", drums}, {"Percussao", perc}, {"4-Audio", autoType}, {"chat", autoType}, {"custom", autoType}, {"Kick Bass", kick}})
        check(typeFromName(x.n) == x.t, std::string("nome: ") + x.n + " = " + profile(typeFromName(x.n)).name);
    // Volumes de propósito errados: baixo alto demais, lead baixo, pad enorme.
    const Audio a[]{kickA(.4), bassA(.5), leadA(.02), hatA(.3), padA(.15)}; const int types[]{kick, bass, lead, hats, pad};
    std::vector<Channel> ch; for (int i = 0; i < 5; ++i) { Channel c; c.audio = &a[i]; c.stats = measure(a[i]); c.type = types[i]; ch.push_back(c); }
    const int want[]{kick, bass, synth, hats, pad}; for (int i = 0; i < 5; ++i) check(ch[(size_t) i].stats.guess == want[i], std::string("som: esperado ") + profile(want[i]).name + ", achou " + profile(ch[(size_t) i].stats.guess).name);
    Settings s; auto r = solve(ch, s); check(r.valid && std::abs(r.peakDb + 6) < .01, "pico da soma em " + num(r.peakDb) + " dBFS");
    s.space = 0; auto flat = ch; solve(flat, s); const float k = level(flat[0]);
    for (int i = 1; i < 5; ++i) { const float d = level(flat[(size_t) i]) - k, t = targetLevel(s.style, types[i]) - targetLevel(s.style, kick); check(std::abs(d - t) < .3f, std::string(profile(types[i]).name) + " a " + num(d) + " LU do kick (alvo " + num(t) + ")"); }
    float padCut = 0, leadCut = 0; for (float e : ch[4].plan.eqDb) padCut = std::min(padCut, e); for (float e : ch[2].plan.eqDb) leadCut = std::min(leadCut, e);
    for (auto& c : ch) { const float w = c.plan.comp > 0 ? 1 + 7 * c.plan.comp : 0; check(std::abs(c.stats.compMax - w) < 1, std::string("compressao atua em ") + profile(c.type).name + ": ate " + num(c.stats.compMax) + " dB (esperado " + num(w) + ")"); }
    { const auto steps = explain(kick, ch[0].plan, {}, ch[0].stats, 0); bool cut = false, hand = false; for (auto& x : steps) { cut = cut || (x.name == "Corte de grave" && x.value == "25 Hz"); hand = hand || x.byHand; } check(steps.size() >= 6 && cut && !hand, "explica o kick em " + std::to_string(steps.size()) + " passos"); Trims t; t.sat = -1; bool sat = false; for (auto& x : explain(kick, ch[0].plan, t, ch[0].stats, 0)) sat = sat || x.name.find("Satura") == 0; check(!sat, "etapa desligada na mao some da explicacao"); }
    { bool same = true, room = false; for (auto& c : ch) for (int b = 0; b < numBands; ++b) { if (c.plan.spaceDb[(size_t) b] < 0) { room = true; same = same && profile(c.plan.spaceFor[(size_t) b]).priority > profile(c.type).priority; } } check(room && same, "todo corte de espaco diz para qual tipo"); }
    check(r.hasCurves && r.peakBefore > -100 && ch[0].stats.hasAfter && ch[0].stats.after[10] < ch[0].stats.curve[10], "antes e depois medidos");
    check(padCut < -.3f && padCut >= -4, "pad cede espaco: " + num(padCut) + " dB"); check(leadCut >= padCut, "lead cede menos que o pad: " + num(leadCut) + " dB");
    check(ch[0].plan.sat > .3f && ch[0].plan.punch > .1f && ch[0].plan.comp == 0 && ch[0].plan.hpHz == 25, "kick recebe saturacao, punch e corte subsonico");
    { // kick com caixa em 250 Hz: o MIXAR tem que limpar
        Audio b = kickA(.4); for (int i = 0; i < b.size(); ++i) { const double k = std::fmod(i / fs, beat); const float v = (float) (.2 * std::sin(2 * pi * 250 * k) * std::exp(-k * 14)); b.l[(size_t) i] += v; b.r[(size_t) i] += v; }
        std::vector<Channel> one(1); one[0].audio = &b; one[0].type = kick; one[0].stats = measure(b); solve(one, Settings{}); check(one[0].plan.eqDb[2] < -2, "kick com caixa: " + num(one[0].plan.eqDb[2]) + " dB em 230 Hz"); }
    { // mexer no timbre de um canal muda só o ganho dele e mantém o volume
        auto o = ch; auto base = solve(o, Settings{}); const auto before = o; o[0].trims.eqDb[0] = 4; o[0].trims.sat = .4f; solve(o, Settings{}, base.commonDb, true); auto lv = [](const Channel& c) { Audio a = *c.audio; Strip st; st.prepare(fs); st.reset(c.trims.apply(c.plan)); st.process(a.l.data(), a.r.data(), a.size()); return integrated(a); };
        check(std::abs(lv(o[0]) - lv(before[0])) < .2f && std::abs(o[1].plan.gainDb - before[1].plan.gainDb) < 1e-4, "timbre do kick mudado na mao: volume igual, outros canais parados"); }
    { // saturação: harmônicos sim, aliasing e latência não
        auto tone = [](double hz, float sat) { Audio x; x.rate = fs; for (int i = 0; i < 65536; ++i) { const float v = (float) (.5 * std::sin(2 * pi * hz * i / fs)); x.l.push_back(v); x.r.push_back(v); } Plan p; p.valid = true; p.sat = sat; p.peakDb = -6; Strip st; st.prepare(fs); st.reset(p); st.process(x.l.data(), x.r.data(), x.size()); return x; };
        auto mag = [](const Audio& x, double hz) { std::complex<double> s; const int n = 32768, o = 32768; for (int i = 0; i < n; ++i) s += (.5 - .5 * std::cos(2 * pi * i / n)) * x.l[(size_t) (i + o)] * std::polar(1.0, -2 * pi * hz * i / fs); return 20 * std::log10(std::abs(s) / n * 4 + 1e-12); };
        const auto k = tone(55 * fs / 48000, .35f); const double h2 = mag(k, 110) - mag(k, 55), h3 = mag(k, 165) - mag(k, 55); check(h2 > -45 && h3 > -40 && h3 < -15, "saturacao do kick: 2o harmonico " + num(h2) + ", 3o " + num(h3) + " dB");
        const auto hi = tone(9000, .35f); const double al = mag(hi, fs - 27000 - 0) - mag(hi, 9000), al5 = mag(hi, std::abs(fs - 45000)) - mag(hi, 9000); check(al5 < -45, "aliasing em 9 kHz: " + num(al) + " e " + num(al5) + " dB"); 
        const auto clean = tone(9000, 0); check(std::abs(mag(clean, 9000) - mag(hi, 9000)) < 2, "saturacao nao come o agudo"); }
    { // compressão e punch no baixo e no kick
        Audio x = bassA(.4); const auto s0 = measure(x); Plan p; p.valid = true; p.comp = .6f; p.attackMs = 5; p.releaseMs = 60; p.loudDb = s0.loudDb; p.peakDb = s0.peakDb; Audio y = x; Strip st; st.prepare(fs); st.reset(p); float gr = 0; for (int i = 0; i + 512 < y.size(); i += 512) { st.process(y.l.data() + i, y.r.data() + i, 512); gr = std::max(gr, st.compMeter()); } check(gr > 2 && gr < 9, "compressao do baixo: ate " + num(gr) + " dB");
        Audio k = kickA(.3); Plan q; q.valid = true; q.punch = .4f; Audio z = k; st.reset(q); st.process(z.l.data(), z.r.data(), z.size()); float a0 = 0, a1 = 0; for (int i = 0; i < k.size(); ++i) { a0 = std::max(a0, std::abs(k.l[(size_t) i])); a1 = std::max(a1, std::abs(z.l[(size_t) i])); } check(a1 > a0 * 1.05f, "punch realca o ataque: " + num(gainToDb(a1 / a0)) + " dB"); }
    { auto two = ch; two.push_back(ch[0]); const auto q = two[0].stats.lufs; solve(two, Settings{}); check(std::abs(two[0].plan.gainDb - two[5].plan.gainDb) < 1e-4 && q > -60, "camadas de kick mantem o equilibrio"); }
    { std::vector<Channel> e(3); const auto z = solve(e, Settings{}); check(!z.valid, "sem som nao inventa mix"); }
    { auto o = ch; o[2].type = off; const auto z = solve(o, Settings{}); check(std::abs(o[2].plan.gainDb - z.commonDb) < 1e-4 && o[2].plan.hpHz == 0, "so volume geral recebe apenas a folga"); }
    { // reabrir o projeto: sem áudio, mesma resposta
        auto o = ch; for (auto& c : o) c.audio = nullptr; solve(o, Settings{}, r.commonDb); bool same = true; for (size_t i = 0; i < o.size(); ++i) same = same && std::abs(o[i].plan.gainDb - ch[i].plan.gainDb) < 1e-4 && o[i].plan.eqDb == ch[i].plan.eqDb; check(same, "sem o audio, o resultado e o mesmo"); }
    { // corte de grave e fase
        Plan p; p.valid = true; p.hpHz = 130; auto run = [&](double hz) { Audio x = make(1, [=](double t) { const double v = .5 * std::sin(2 * pi * hz * t); return P(v, v); }); Strip st; st.prepare(fs); st.reset(p); st.process(x.l.data(), x.r.data(), x.size()); float m = 0; for (int i = x.size() / 2; i < x.size(); ++i) m = std::max(m, std::abs(x.l[(size_t) i])); return gainToDb(m / .5f); };
        const float lo = run(50), hi = run(1000); check(lo < -28 && std::abs(hi) < .1, "corte de grave: " + num(lo) + " dB em 50 Hz, " + num(hi) + " dB em 1 kHz");
        Plan q; q.valid = true; q.monoHz = 300; Audio x = kickA(.4), y = x; Strip st; st.prepare(fs); st.reset(q); st.process(y.l.data(), y.r.data(), y.size()); float d = 0; for (int i = 0; i < x.size(); ++i) d = std::max(d, std::abs(x.l[(size_t) i] - y.l[(size_t) i])); check(d < 1e-6, "kick mono nao muda de fase nem de som");
    }
    { // grave estéreo, como nas faixas medidas: o mono tira volume e o ganho tem que compensar
        Audio w = bassA(.2); for (int i = 0; i < w.size(); ++i) w.r[(size_t) i] *= .2f; std::vector<Channel> two{ch[0], ch[1]}; two[1].audio = &w; two[1].stats = measure(w); solve(two, Settings{});
        const float d = level(two[1]) - level(two[0]); check(two[1].stats.lossDb < -.5f && std::abs(d + 5) < .3f, "baixo estereo perde " + num(two[1].stats.lossDb) + " LU no mono e ainda fica a " + num(d) + " LU do kick"); }
    { // o corpo do kick não pode sair mais baixo do que o ganho pedido, mesmo com clique; e o baixo fica atrás em RMS
        Audio k = kickA(.4); for (int i = 0; i < k.size(); ++i) { const double t = std::fmod(i / fs, beat); const float v = (float) (.3 * std::sin(2 * pi * 3500 * t) * std::exp(-t * 200)); k.l[(size_t) i] += v; k.r[(size_t) i] += v; }
        for (int preset : {0, 1, 2, 3, 4}) {
            std::vector<Channel> two{ch[0], ch[1]}; two[0] = {}; two[0].type = kick; two[0].preset = preset; two[0].audio = &k; two[0].stats = measure(k); const auto z = solve(two, Settings{});
            const float weight = bandDb(two[0].stats.after, weightLo, weightHi) - bandDb(two[0].stats.curve, weightLo, weightHi) + two[0].plan.gainDb - z.commonDb;
            auto loud = [&](const Channel& c) { Audio a = *c.audio; Strip st; st.prepare(fs); st.reset(c.plan); st.process(a.l.data(), a.r.data(), a.size()); Stats s; measureLevels(a, s); return s.loudDb; }; const float lead = loud(two[0]) - loud(two[1]);
            check(weight > profile(kick).level - .2f && lead > 2.5f, std::string("kick ") + presets[(size_t) preset].name + ": peso " + num(weight) + " dB, " + num(lead) + " dB acima do baixo"); } }
    { // canal com nome de synth que é só grave
        Audio x = make(12, [](double t) { const double v = .5 * std::sin(2 * pi * 80 * t); return P(v, v); }); std::vector<Channel> two{ch[0], ch[0]}; two[1] = {}; two[1].type = synth; two[1].audio = &x; two[1].stats = measure(x); solve(two, Settings{});
        check(two[1].stats.lowBody && two[1].plan.hpHz < 40 && two[1].stats.lossDb > -6, "synth so de grave nao e apagado: perde " + num(two[1].stats.lossDb) + " LU"); }
    { // presets: todos mudam o som, e preset de outro tipo não vale
        bool all = true; for (int i = 1; i < numPresets; ++i) { std::vector<Channel> a(1), b(1); a[0].stats = b[0].stats = ch[2].stats; a[0].type = b[0].type = presets[(size_t) i].type; b[0].preset = i; solve(a, Settings{}); solve(b, Settings{}); all = all && (!a[0].plan.sameTone(b[0].plan) || a[0].plan.duckDb != b[0].plan.duckDb); } check(all, std::to_string(numPresets - 1) + " presets mudam o canal");
        check(presetFor(1, bass).type == autoType, "preset de kick nao vale no baixo"); const auto st = explain(kick, ch[0].plan, {}, ch[0].stats, 0, 1); check(st[0].name == "Preset" && st[0].value == "Mais peso", "a explicacao comeca pelo preset"); }
    { // batida quebrada: o pump segue os kicks de verdade (1 e 3-e, como no drum and bass)
        const double b = 60 / 174.0; Audio k; k.rate = fs; std::vector<Mark> marks; const int block = 512; const double from = 33.3;
        for (int i = 0; i < (int) (20 * fs); ++i) { const double beatNow = from + i / fs / b, in = beatNow - 4 * std::floor(beatNow / 4), t = (in < 2.5 ? in : in - 2.5) * b; if (i % block == 0) marks.push_back({i, beatNow, 1 / fs / b}); const float v = (float) (.5 * std::sin(2 * pi * (55 * t + 4 * (1 - std::exp(-t * 45)))) * std::exp(-t * 22)); k.l.push_back(v); k.r.push_back(v); }
        const unsigned got = kickPattern(k, marks); check(got == ((1u << 0) | (1u << 10)), "padrao do kick quebrado: " + std::to_string(got)); check(duckAt(2.5, b, .25, got) == 1 && duckAt(1, b, .25, got) == 0 && duckAt(4, b, .25, got) == 1, "pump cai no kick quebrado, nao na batida");
        std::vector<Mark> straight; Audio s4 = kickA(.4); for (int i = 0; i < s4.size(); i += block) straight.push_back({i, i / fs / beat, 1 / fs / beat}); check(kickPattern(s4, straight) == everyBeat, "kick reto da toda batida"); check(kickPattern(s4, {}) == everyBeat, "sem tempo do projeto, usa toda batida"); }
    { std::vector<std::string> names; bool ok = true; for (auto& st : styles) { for (auto& n : names) ok = ok && n != st.name; names.push_back(st.name); ok = ok && st.kickLead >= 0 && st.kickLead <= 8 && st.bassPump.beats >= .1f && st.bassPump.beats <= .9f && st.padPump.beats <= .9f && st.leadPump.beats <= .9f; } check(ok && names[0] == "Psy full-on" && names[3] == "Hi-tech / psycore", std::to_string(numStyles) + " estilos, na ordem dos projetos salvos"); }
    for (int st = 0; st < numStyles; ++st) { // cada estilo entrega o próprio equilíbrio, medido no som que sai
        Settings z; z.style = st; z.space = 0; const auto& info = styles[st]; if (info.broken) z.kickSteps = 0x401; const float extra = info.broken ? 3 * std::log10(2.0f) : 0; auto o = ch; for (auto& c : o) c.hasMeasured = false; const auto r2 = solve(o, z); const float k0 = level(o[0]); float worst = 0; std::string t = info.name;
        for (int i = 1; i < 5; ++i) { const float d = level(o[(size_t) i]) - k0, w = targetLevel(st, types[i]) - targetLevel(st, kick) + extra; t += std::string(", ") + profile(types[i]).name + " " + num(d); if (types[i] != bass) worst = std::max(worst, std::abs(d - w)); else worst = std::max(worst, d - w); }
        auto loud = [&](const Channel& c) { Audio a = *c.audio; Strip s2; s2.prepare(fs); s2.reset(c.plan); s2.process(a.l.data(), a.r.data(), a.size()); Stats m; measureLevels(a, m); return m.loudDb; }; const float lead = loud(o[0]) - loud(o[1]);
        check(worst < .4f && lead > info.kickLead - .8f && std::abs(r2.peakDb + 6) < .01 && std::abs(o[1].plan.duckDb - info.bassPump.db) < .01f && o[1].plan.monoHz == info.bassMonoHz, t + "; kick " + num(lead) + " dB acima do baixo em RMS"); }
    check(std::abs(drumsBeside(fullOn) + 8) < 1 && drumsBeside(9) > -2, "grupo de bateria: " + num(drumsBeside(fullOn)) + " LU no full-on, " + num(drumsBeside(9)) + " no drum and bass");
    { Settings z; z.style = 10; z.kickSteps = 1; z.snareSteps = 0x100; auto o = ch; solve(o, z); check(o[1].plan.steps == 0x101, "dubstep: baixo abaixa no kick e na caixa"); z.style = 0; o = ch; solve(o, z); check(o[1].plan.steps == everyBeat, "psy continua em toda batida"); }
    check(duckShape(.25, beat, .25) == 0, "pump do baixo acaba antes da primeira nota");
    for (int st = 0; st < numStyles; ++st) for (int t = kick; t < off; ++t) if (targetLevel(st, t) > 2 || targetLevel(st, t) < -25) check(false, "alvo fora da faixa");
    check(duckShape(0, beat) == 1 && duckShape(.6, beat) == 0 && duckShape(.9999, beat) > .9, "forma do pump");
    { double jump = 0, last = duckShape(0, beat); for (int i = 1; i < (int) (beat * fs); ++i) { const double v = duckShape(i / (beat * fs), beat); jump = std::max(jump, std::abs(v - last)); last = v; } check(jump < .01, "pump sem estalo"); }
    std::printf("%d falha(s)\n", fails); return fails != 0;
}
