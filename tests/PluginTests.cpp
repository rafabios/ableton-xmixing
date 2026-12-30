#include "Editor.h"
#include <cstdio>
#include <random>
using namespace juce;
static int fails = 0;
static void check(bool ok, const String& t) { std::printf("%s  %s\n", ok ? "ok  " : "FALHA", t.toRawUTF8()); std::fflush(stdout); if (!ok) ++fails; }
static constexpr double fs = 48000, bpm = 145, beat = 60 / bpm; static constexpr int block = 512;
struct Transport : AudioPlayHead { int64 pos = 0; bool playing = true; Optional<PositionInfo> getPosition() const override { PositionInfo p; p.setIsPlaying(playing); p.setBpm(bpm); p.setPpqPosition((double) pos / fs / beat); p.setTimeInSamples(pos); return p; } };
static void pump(int ms) { MessageManager::getInstance()->runDispatchLoopUntil(ms); }
template <typename F> static bool waitFor(F f, int ms = 60000) { const auto end = Time::getMillisecondCounter() + (uint32) ms; while (Time::getMillisecondCounter() < end) { if (f()) return true; pump(20); } return false; }
static float sound(int kind, double t) {
    const double k = std::fmod(t, beat), s = std::fmod(t, beat / 4); double v = 0;
    if (kind == 0) return (float) (.4 * std::sin(2 * xm::pi * (50 * k + 4 * (1 - std::exp(-k * 45)))) * std::exp(-k * 12));
    if (kind == 1) { if (k >= beat / 4) for (int h = 1; h < 10; ++h) v += std::sin(2 * xm::pi * 55 * h * s) / h; return (float) (.5 * v * std::exp(-s * 14)); }
    for (int h = 1; h < 12; ++h) v += std::sin(2 * xm::pi * (kind == 2 ? 660 : 220) * h * t) / h; return (float) ((kind == 2 ? .03 : .2) * v);
}
struct Project { // imita o Ableton: canais somados na Master
    Transport t; std::vector<std::unique_ptr<MixProcessor>> ch; std::unique_ptr<MixProcessor> master; std::vector<bool> on;
    static std::unique_ptr<MixProcessor> make(Transport& t) { auto p = std::make_unique<MixProcessor>(); p->setPlayHead(&t); p->setRateAndBufferSizeDetails(fs, block); p->prepareToPlay(fs, block); return p; }
    explicit Project(std::vector<const char*> names) { for (auto* n : names) { ch.push_back(make(t)); on.push_back(true); if (*n) { AudioProcessor::TrackProperties tp; tp.name = T8(n); ch.back()->updateTrackProperties(tp); } } master = make(t); auto* r = master->params.getParameter("role"); r->setValueNotifyingHost(1); waitFor([&] { return master->isActiveHub(); }, 3000); }
    ~Project() { ch.clear(); }
    AudioBuffer<float> run(double sec, std::vector<AudioBuffer<float>>* stems = nullptr) {
        const int total = (int) (sec * fs) / block * block; AudioBuffer<float> out(2, total); if (stems) stems->assign(ch.size(), AudioBuffer<float>(2, total)); MidiBuffer m;
        for (int at = 0; at < total; at += block) {
            AudioBuffer<float> sum(2, block); sum.clear();
            for (size_t c = 0; c < ch.size(); ++c) { AudioBuffer<float> b(2, block); for (int i = 0; i < block; ++i) { const float v = on[c] ? sound((int) c, (double) (t.pos + i) / fs) : 0; b.setSample(0, i, v); b.setSample(1, i, v); } ch[c]->processBlock(b, m); for (int k = 0; k < 2; ++k) { sum.addFrom(k, 0, b, k, 0, block); if (stems) (*stems)[c].copyFrom(k, at, b, k, 0, block); } }
            master->processBlock(sum, m); for (int k = 0; k < 2; ++k) out.copyFrom(k, at, sum, k, 0, block); if (t.playing) t.pos += block;
        }
        return out;
    }
};
static float lufs(const AudioBuffer<float>& b) { xm::LoudnessMeter m; m.prepare(fs); m.process(b.getReadPointer(0), b.getReadPointer(1), b.getNumSamples()); return m.integratedLufs(); }
static void shot(MixProcessor& p, const File& f, int minWidth) { std::unique_ptr<AudioProcessorEditor> e(p.createEditor()); pump(400); auto img = e->createComponentSnapshot(e->getLocalBounds()); f.deleteFile(); FileOutputStream o(f); PNGImageFormat().writeImageToStream(img, o); o.flush(); check(img.getWidth() >= minWidth && f.getSize() > 4000, "interface desenhada: " + f.getFileName()); }
int main(int argc, char** argv) {
    ScopedJuceInitialiser_GUI gui; const auto dir = argc > 1 ? File(String(argv[1])) : File::getSpecialLocation(File::tempDirectory).getChildFile("xmixing-test"); dir.createDirectory();
    std::vector<MemoryBlock> states; MemoryBlock hubState; std::vector<float> levels; const std::vector<const char*> names{"Kick", "Rolling Bass", "Lead", ""};
    {
        Project p(names); check(p.master->isActiveHub(), "a Central assume na Master"); check(p.ch[0]->getLatencySamples() == 0, "canais sem latencia"); check(Session::get().channels().size() == 4, "a Central enxerga os 4 canais");
        std::vector<AudioBuffer<float>> s; auto o = p.run(2, &s); float d = 0; for (int i = 0; i < s[1].getNumSamples(); ++i) d = jmax(d, std::abs(s[1].getSample(0, i) - sound(1, i / fs))); check(d == 0, "antes de mixar o audio passa intacto");
        p.master->params.getParameter("mix")->setValueNotifyingHost(1); check(waitFor([&] { return p.master->stage() == MixProcessor::Stage::listening; }, 3000) && p.master->params.getRawParameterValue("mix")->load() < .5f, "parametro Mixar dispara e volta a zero"); check(p.master->stage() == MixProcessor::Stage::listening, "escuta iniciada"); p.on.assign(4, false); p.run(1); check(p.master->captureProgress() == 0, "silencio nao conta na escuta"); p.on.assign(4, true);
        p.run(21); const bool done = waitFor([&] { return p.master->stage() == MixProcessor::Stage::idle; }); check(done && p.master->result().valid, "mix concluido: " + p.master->message());
        check(p.ch[3]->node->type() != xm::autoType, "canal sem nome reconhecido pelo som: " + T8(xm::profile(p.ch[3]->node->type()).name));
        p.run(1); o = p.run(8, &s); const float peak = xm::gainToDb(o.getMagnitude(0, o.getNumSamples())); check(std::abs(peak + 6) < 1, "pico na Master: " + String(peak, 2) + " dBFS"); for (auto& x : s) levels.push_back(lufs(x));
        check(std::abs(levels[2] - levels[0] + 9) < 1.5f, "lead a " + String(levels[2] - levels[0], 2) + " LU do kick (alvo -9)"); check(p.ch[1]->node->getPlan().duckDb > 5 && p.ch[1]->node->getPlan().duckBeats < .3f, "pump ligado no baixo");
        { float on = 0, off = 0; const auto& x = s[3]; const int n = (int) (.02 * fs); for (int64 b = (int64) std::ceil((double) (p.t.pos - x.getNumSamples()) / fs / beat) + 1; b * beat * fs + beat * fs < (double) p.t.pos; ++b) { const int i = (int) (b * beat * fs - (double) (p.t.pos - x.getNumSamples())); on += x.getRMSLevel(0, i, n); off += x.getRMSLevel(0, i + (int) (beat * .7 * fs), n); } check(xm::gainToDb(on / off) < -1.5f, "pump na batida: " + String(xm::gainToDb(on / off), 1) + " dB"); }
        p.on[0] = false; p.run(1.2); std::vector<AudioBuffer<float>> q; p.run(2, &q); { float lo = 9, hi = 0; for (int i = 0; i + 2400 < q[3].getNumSamples(); i += 2400) { const float v = q[3].getRMSLevel(0, i, 2400); lo = jmin(lo, v); hi = jmax(hi, v); } check(hi / lo < 1.15f, "sem kick, sem pump: variacao " + String(xm::gainToDb(hi / lo), 2) + " dB"); } p.on[0] = true;
        Session::get().original = true; p.run(.5); p.run(1, &s); { const auto at0 = p.t.pos - s[1].getNumSamples(); d = 0; for (int i = 0; i < s[1].getNumSamples(); ++i) d = jmax(d, std::abs(s[1].getSample(0, i) - sound(1, (double) (at0 + i) / fs))); } check(d < 1e-6f, "ouvir original devolve o som de entrada");
        Session::get().match = true; p.run(1); const float a = lufs(p.run(5)); Session::get().original = false; p.run(1); const float b = lufs(p.run(5)); check(std::abs(a - b) < 1, "mesmo volume: original " + String(a, 1) + ", mix " + String(b, 1) + " LUFS"); Session::get().match = false; p.run(1);
        const float before = p.ch[3]->node->getPlan().gainDb; { const ScopedLock g(Session::get().lock); p.ch[3]->node->setType(xm::hats); } check(waitFor([&] { return p.ch[3]->node->getPlan().hpHz == 300; }, 8000) && !approximatelyEqual(before, p.ch[3]->node->getPlan().gainDb), "trocar o tipo refaz o mix sozinho");
        { const ScopedLock g(Session::get().lock); p.ch[3]->node->setType(xm::autoType); } waitFor([&] { return p.ch[3]->node->getPlan().hpHz < 300; }, 8000);
        { const auto old = p.ch[1]->node->getPlan(); { const ScopedLock g(Session::get().lock); p.ch[1]->node->setPreset(8); } check(waitFor([&] { return p.ch[1]->node->getPlan().duckDb > old.duckDb + 2; }, 8000) && p.ch[1]->node->type() == xm::bass, "preset Colado no kick aumenta o pump do baixo"); pump(300);
          MemoryBlock m; p.ch[1]->getStateInformation(m); { MixProcessor again; again.setStateInformation(m.getData(), (int) m.getSize()); check(again.node->preset == 8 && again.node->type() == xm::bass, "preset volta ao reabrir"); }
          { std::unique_ptr<AudioProcessorEditor> e(p.ch[1]->createEditor()); pump(200); ComboBox* box = nullptr; std::function<void(Component&)> find = [&](Component& c) { if (auto* b = dynamic_cast<ComboBox*>(&c); b && b->getTitle() == "Preset do canal") box = b; for (auto* k : c.getChildren()) find(*k); }; find(*e);
            check(box && box->isVisible() && box->getNumItems() == 5 && box->getText() == "Colado no kick", "menu de preset visivel no canal, com os 4 do baixo"); if (box) { box->setSelectedId(6, sendNotificationSync); check(p.ch[1]->node->preset == 5, "escolher no menu troca o preset"); box->setSelectedId(1, sendNotificationSync); check(p.ch[1]->node->preset == 0 && p.ch[1]->node->type() == xm::bass, "preset automatico mantem o tipo"); }
            const ScopedLock g(Session::get().lock); p.ch[1]->node->setPreset(8); }
          shot(*p.ch[1], dir.getChildFile("canal-preset.png"), 440); { const ScopedLock g(Session::get().lock); p.ch[1]->node->setType(xm::autoType); } check(waitFor([&] { return p.ch[1]->node->getPlan().duckDb < old.duckDb + .1f; }, 8000) && p.ch[1]->node->preset == 0, "voltar para Auto tira o preset"); pump(300); }
        { MixProcessor second; second.params.getParameter("role")->setValueNotifyingHost(1); pump(300); check(!second.isActiveHub() && p.master->isActiveHub(), "segunda Central nao assume"); }
        { // mexer na mão: saturação e EQ do kick, volume igual e baixo parado
            auto level = [&](size_t c) { p.run(1); std::vector<AudioBuffer<float>> x; p.run(4, &x); return lufs(x[c]); }; const float k0 = level(0), g1 = p.ch[1]->node->getPlan().gainDb, l0 = p.ch[0]->node->getStats().lossDb; auto set = [&](const char* id, float v) { auto* q = p.ch[0]->params.getParameter(id); q->setValueNotifyingHost(q->convertTo0to1(v)); };
            set("sat", 40); set("eq1", 4); check(waitFor([&] { return !approximatelyEqual(p.ch[0]->node->getStats().lossDb, l0); }, 8000), "mexer no canal recalcula o volume dele"); pump(300); const float k1 = level(0); check(std::abs(k1 - k0) < .3f && approximatelyEqual(g1, p.ch[1]->node->getPlan().gainDb), "saturacao e EQ na mao: kick muda " + String(k1 - k0, 2) + " LU, baixo nao muda");
            p.ch[0]->listenClean = true; const float k2 = level(0); p.ch[0]->listenClean = false; check(std::abs(k2 - k1) < .3f, "ouvir sem processar fica no mesmo volume: " + String(k2 - k1, 2) + " LU"); }
        { std::unique_ptr<AudioProcessorEditor> e(p.ch[0]->createEditor()); for (int i = 0; i < 12; ++i) { p.run(.15); pump(60); } auto img = e->createComponentSnapshot(e->getLocalBounds()); const auto f = dir.getChildFile("kick.png"); f.deleteFile(); FileOutputStream o2(f); PNGImageFormat().writeImageToStream(img, o2); o2.flush(); check(f.getSize() > 4000, "interface do kick com som"); }
        shot(*p.master, dir.getChildFile("central.png"), 880); shot(*p.ch[1], dir.getChildFile("canal.png"), 440);
        p.run(1); levels.clear(); p.run(8, &s); for (auto& x : s) levels.push_back(lufs(x)); for (auto& c : p.ch) { MemoryBlock m; c->getStateInformation(m); states.push_back(m); } p.master->getStateInformation(hubState);
    }
    { // Master reconhecida pelo nome, janela vazia e canal sem Central
        Transport t; auto c = Project::make(t); shot(*c, dir.getChildFile("canal-sem-central.png"), 440); check(!Session::get().toggleMix(), "sem Central, o MIXAR do canal nao faz nada"); c.reset();
        auto m = Project::make(t); AudioProcessor::TrackProperties tp; tp.name = "Main"; m->updateTrackProperties(tp); check(waitFor([&] { return m->isActiveHub(); }, 3000), "na Main, vira Central sozinho"); shot(*m, dir.getChildFile("central-vazia.png"), 880);
        c = Project::make(t); check(Session::get().toggleMix() && m->stage() == MixProcessor::Stage::listening, "MIXAR do canal aciona a Central"); Session::get().toggleMix(); check(m->stage() == MixProcessor::Stage::idle, "apertar de novo cancela");
        MixProcessor chosen; auto* r = chosen.params.getParameter("role"); r->setValueNotifyingHost(1); r->setValueNotifyingHost(0); m.reset(); chosen.updateTrackProperties(tp); check(!chosen.isHub(), "respeita a escolha de Canal");
    }
    { // kick, baixo e canal 3 no drop; o lead só aparece no break
        Project p({"Kick", "Bass", "Lead", "FM Alien"}); p.on[2] = false; auto mixNow = [&](bool add) { p.master->startMix(add); p.run(21); waitFor([&] { return p.master->stage() == MixProcessor::Stage::idle; }); };
        mixNow(false); check(p.master->canAdd() && !p.ch[2]->node->getStats().valid, "lead fora do drop fica pendente"); const float bassLufs = p.ch[1]->node->getStats().lufs;
        p.on.assign(4, false); p.on[2] = true; mixNow(true); check(p.ch[2]->node->getStats().valid && !p.master->canAdd(), "outro trecho completa o lead"); check(approximatelyEqual(bassLufs, p.ch[1]->node->getStats().lufs) && p.ch[0]->node->getStats().valid, "e mantem o que ja estava mixado");
        p.on.assign(4, true); p.run(1); std::vector<AudioBuffer<float>> s; p.run(8, &s); const float d = lufs(s[2]) - lufs(s[0]); check(std::abs(d + 9) < 1.5f, "lead do break a " + String(d, 2) + " LU do kick");
        shot(*p.master, dir.getChildFile("central-completa.png"), 880);
    }
    { // pista com kick nomeado: outra pista com som de kick nao vira kick
        Project p({""}); auto named = Project::make(p.t); AudioProcessor::TrackProperties tp; tp.name = "KICK SAMPLE"; named->updateTrackProperties(tp); p.master->startMix(); p.run(21); waitFor([&] { return p.master->stage() == MixProcessor::Stage::idle; }); check(p.ch[0]->node->type() == xm::synth, "com kick nomeado, o palpite de kick em outra pista e descartado"); named.reset();
    }
    { // estilos: menu, troca, batida quebrada e projeto salvo
        Project p({"Kick", "Bass", "Closed Hat", "Lead"}); auto* q = p.master->params.getParameter("style"); q->setValueNotifyingHost(q->convertTo0to1(9)); p.master->startMix();
        while (p.master->stage() == MixProcessor::Stage::listening) { p.on[0] = (int64) std::llround((double) p.t.pos / fs / beat) % 2 == 0; p.run(.05); } // kick em uma batida sim, outra não
        const bool ready = waitFor([&] { return p.master->stage() == MixProcessor::Stage::idle; }); check(ready && p.ch[1]->node->getPlan().steps == 0x101, "drum and bass segue o kick ouvido: passos " + String::toHexString((int) p.ch[1]->node->getPlan().steps)); check(p.ch[2]->node->getPlan().hpHz == 400, "corte de grave do estilo nos hats"); p.on[0] = true;
        MemoryBlock m; p.master->getStateInformation(m); { MixProcessor again; again.setStateInformation(m.getData(), (int) m.getSize()); MemoryBlock m2; again.getStateInformation(m2); auto xml = AudioProcessor::getXmlFromBinary(m2.getData(), (int) m2.getSize()); auto* mix = xml ? xml->getChildByName("Mix") : nullptr; const int keptSteps = mix ? mix->getIntAttribute("kickSteps") : 0; check((int) again.params.getRawParameterValue("style")->load() == 9 && keptSteps == 0x101, "estilo e padrao do kick voltam ao reabrir"); }
        std::unique_ptr<AudioProcessorEditor> e(p.master->createEditor()); ComboBox* me = nullptr; std::function<void(Component&)> find = [&](Component& c) { if (auto* b = dynamic_cast<ComboBox*>(&c); b && b->getTitle() == "Estilo") me = b; for (auto* k : c.getChildren()) find(*k); }; find(*e); check(me && me->getNumItems() == xm::numStyles && me->getText() == "Drum and bass", "menu com " + String(xm::numStyles) + " estilos");
        if (me) { me->setSelectedId(5, sendNotificationSync); check(waitFor([&] { return p.ch[1]->node->getPlan().monoHz == 150 && p.ch[1]->node->getPlan().steps == xm::everyBeat; }, 8000), "trocar para Techno refaz o mix e volta para toda batida"); p.run(5);
            me->setSelectedId(6, sendNotificationSync); pump(1000); }
        shot(*p.master, dir.getChildFile("central-melodic.png"), 880);
    }
    { // projeto grande: a lista rola e o canal clicado mostra só ele
        Project p({"KICK SAMPLE", "BASS", "LEAD 1", "CLOSED HAT", "PAD", "ACID", "PLUCK", "FM / ALIEN", "RISER", "VOCAL FX", "QUEIJO SAMPLE REVERB", "56-Serum 2"}); p.on[9] = p.on[10] = false; p.master->startMix(); p.run(21); check(waitFor([&] { return p.master->stage() == MixProcessor::Stage::idle; }), "12 canais mixados");
        MixEditor e(*p.master); pump(200); e.view.choose(p.ch[2]->node); pump(100); auto img = e.createComponentSnapshot(e.getLocalBounds()); const auto f = dir.getChildFile("central-canal.png"); f.deleteFile(); FileOutputStream o(f); PNGImageFormat().writeImageToStream(img, o); o.flush(); shot(*p.master, dir.getChildFile("central-cheia.png"), 880);
        { const auto t0 = Time::getMillisecondCounterHiRes(); for (int i = 0; i < 20; ++i) e.createComponentSnapshot(e.getLocalBounds()); const double ms = (Time::getMillisecondCounterHiRes() - t0) / 20; check(ms < 250, "janela inteira desenhada em " + String(ms, 1) + " ms"); }
        e.setSize(e.getWidth() * 3 / 4, e.getHeight() * 3 / 4); check(std::abs(p.master->uiScale - .75f) < .02f, "a janela encolhe inteira, em proporcao");
    }
    check(Session::get().nodes.empty(), "fechar o projeto limpa a sessao");
    { // reabrir, sem nome vindo do host
        Project p({"", "", "", ""}); for (size_t i = 0; i < 4; ++i) p.ch[i]->setStateInformation(states[i].getData(), (int) states[i].getSize()); p.master->setStateInformation(hubState.getData(), (int) hubState.getSize()); p.master->setNonRealtime(true); for (auto& c : p.ch) c->setNonRealtime(true); pump(600);
        p.run(1); std::vector<AudioBuffer<float>> s; p.run(8, &s); float d = 0; for (size_t i = 0; i < 4; ++i) d = jmax(d, std::abs(lufs(s[i]) - levels[i])); check(p.master->result().hasCurves && p.ch[0]->node->getStats().hasAfter && xm::explain(xm::kick, p.ch[0]->node->getPlan(), {}, p.ch[0]->node->getStats(), 0).size() >= 6, "reabrir mantem o antes e depois e a explicacao"); check(d < .1f, "reabrir o projeto e exportar da o mesmo mix, diferenca " + String(d, 3) + " LU");
    }
    { MixProcessor p; p.setRateAndBufferSizeDetails(fs, block); p.prepareToPlay(fs, block); const char junk[] = "lixo"; p.setStateInformation(junk, 4); AudioBuffer<float> b(2, 3000); b.clear(); b.setSample(0, 5, std::numeric_limits<float>::quiet_NaN()); MidiBuffer m; p.processBlock(b, m); check(std::isfinite(b.getMagnitude(0, 3000)), "estado invalido, NaN e bloco grande nao quebram"); }
    std::printf("%d falha(s)\n", fails); return fails != 0;
}
