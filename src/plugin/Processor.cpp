#include "Processor.h"
#include "Editor.h"
using namespace juce;
static const std::array<const char*, 11> ids{"role", "type", "offset", "style", "space", "pump", "width", "bass", "peak", "color", "preset"}; // mesma ordem de Param
StringArray MixProcessor::trimIds() { return {"eq1", "eq2", "eq3", "eq4", "eq5", "eq6", "eq7", "eq8", "cut", "sat", "comp", "punch", "duck", "wide"}; } // mesma ordem de TrimParam

static AudioProcessorValueTreeState::ParameterLayout layout() {
    AudioProcessorValueTreeState::ParameterLayout l; StringArray types, styles, presetNames;
    for (int i = 0; i < xm::numTypes; ++i) types.add(T8(xm::profile(i).name));
    for (auto& s : xm::styles) styles.add(T8(s.name));
    for (auto& p : xm::presets) presetNames.add(p.type == xm::autoType ? T8(p.name) : T8(xm::profile(p.type).name) + ": " + T8(p.name));
    auto choice = [&l](const char* id, const char* name, const StringArray& c) { l.add(std::make_unique<AudioParameterChoice>(ParameterID(id, 1), T8(name), c, 0)); };
    auto add = [&l](const char* id, const char* name, float lo, float hi, float step, float def, const char* unit) { l.add(std::make_unique<AudioParameterFloat>(ParameterID(id, 1), T8(name), NormalisableRange<float>(lo, hi, step), def, AudioParameterFloatAttributes().withLabel(unit))); };
    choice("role", "Função", {"Canal", "Central"}); choice("type", "Tipo", types); add("offset", "Ajuste do canal", -12, 12, .1f, 0, "dB"); choice("style", "Estilo", styles);
    add("space", "Espaço", 0, 100, 1, 60, "%"); add("pump", "Pump", 0, 100, 1, 50, "%"); add("width", "Largura", 0, 100, 1, 50, "%"); add("bass", "Baixo", -6, 6, .1f, 0, "dB"); add("peak", "Folga", -12, -3, .5f, -6, "dBFS");
    add("color", "Cor", 0, 100, 1, 50, "%");
    choice("preset", "Preset do canal", presetNames);
    // Ajustes do canal em cima do automático. Zero = automático.
    const char* bands[]{"EQ 50 Hz", "EQ 110 Hz", "EQ 230 Hz", "EQ 500 Hz", "EQ 1,2 kHz", "EQ 3 kHz", "EQ 7 kHz", "EQ 12 kHz"}; for (int b = 0; b < xm::numBands; ++b) add(("eq" + std::to_string(b + 1)).c_str(), bands[b], -12, 12, .1f, 0, "dB");
    add("cut", "Corte de grave", 0, 500, 1, 0, "Hz"); add("sat", "Saturação", -100, 100, 1, 0, "%"); add("comp", "Compressão", -100, 100, 1, 0, "%"); add("punch", "Punch", -100, 100, 1, 0, "%"); add("duck", "Pump do canal", -12, 12, .1f, 0, "dB"); add("wide", "Largura do canal", -100, 100, 1, 0, "%");
    l.add(std::make_unique<AudioParameterBool>(ParameterID("mix", 1), "Mixar", false)); // dispara o MIXAR de fora da janela e volta sozinho para zero
    return l;
}
MixProcessor::MixProcessor() : AudioProcessor(BusesProperties().withInput("Input", AudioChannelSet::stereo(), true).withOutput("Output", AudioChannelSet::stereo(), true)),
    Thread("XMixing analise"), params(*this, nullptr, "XMixing", layout()) {
    for (size_t i = 0; i < ids.size(); ++i) { raw[i] = params.getRawParameterValue(ids[i]); params.addParameterListener(ids[i], this); }
    { const auto t = trimIds(); for (int i = 0; i < numTrims; ++i) { trim[(size_t) i] = params.getRawParameterValue(t[i]); params.addParameterListener(t[i], this); } }
    params.addParameterListener("mix", this); xm::TruePeak8::table();
    auto set = [this](const char* id, float v) { auto* p = params.getParameter(id); p->beginChangeGesture(); p->setValueNotifyingHost(p->convertTo0to1(v)); p->endChangeGesture(); };
    node->setType = [set](int t) { set("preset", 0); set("type", (float) t); }; node->setPreset = [set](int i) { set("type", (float) xm::presets[(size_t) i].type); set("preset", (float) i); }; node->setOffset = [set](float v) { set("offset", v); }; node->toggleMix = [this] { toggleMix(); };
    Session::get().add(node);
}
MixProcessor::~MixProcessor() {
    for (auto* id : ids) params.removeParameterListener(id, this);
    for (auto& id : trimIds()) params.removeParameterListener(id, this);
    params.removeParameterListener("mix", this);
    cancelPendingUpdate(); stopThread(20000); if (activeHub) for (auto& n : Session::get().channels()) n->armed = false;
    Session::get().remove(node);
}
void MixProcessor::syncNode() {
    const int before = node->type(), presetBefore = node->preset; node->preset = (int) raw[presetIndex]->load(); node->typeParam = (int) raw[type]->load(); node->offsetDb = raw[offset]->load(); if (node->type() != before || node->preset != presetBefore) node->typeDirty = true;
    node->hub = raw[role]->load() > .5f;
}
void MixProcessor::readTrims() {
    xm::Trims t; for (int b = 0; b < xm::numBands; ++b) t.eqDb[(size_t) b] = *trim[(size_t) b]; t.hpHz = *trim[cut]; t.sat = *trim[satTrim] / 100; t.comp = *trim[compTrim] / 100; t.punch = *trim[punchTrim] / 100; t.duckDb = *trim[duckTrim]; t.width = *trim[wideTrim] / 100;
    const SpinLock::ScopedLockType g(node->planLock); node->trims = t;
}
void MixProcessor::updateTrackProperties(const TrackProperties& p) {
    if (!p.name) return;
    node->setHostName(*p.name);
    // Na Master, assume a Central sozinho, se ninguém escolheu a função e ainda não há outra.
    const auto n = p.name->trim().toLowerCase(); if (!roleChosen && !isHub() && (n == "main" || n == "master") && !Session::get().hasHub()) params.getParameter("role")->setValueNotifyingHost(1);
}
void MixProcessor::parameterChanged(const String& id, float value) {
    if (id == "mix") { if (value > .5f && !restoring) { wantMix = true; triggerAsyncUpdate(); } return; }
    if (trimIds().contains(id)) { readTrims(); node->toneDirty = true; node->changedAt = Time::getMillisecondCounter(); return; }
    syncNode(); if (id == "role") { roleChosen = true; triggerAsyncUpdate(); } else if (id != "type" && id != "preset" && id != "offset") { changedAt = Time::getMillisecondCounter(); knobsDirty = true; }
}
void MixProcessor::handleAsyncUpdate() { // troca de função: a thread de análise só existe na Central
    if (params.getRawParameterValue("mix")->load() > .5f) params.getParameter("mix")->setValueNotifyingHost(0);
    if (wantMix.exchange(false)) startMix();
    if (isHub()) { if (!isThreadRunning()) startThread(Thread::Priority::low); }
    else if (isThreadRunning()) { cancelMix(); stopThread(20000); Session::get().release(node.get()); activeHub = false; currentStage = Stage::idle; }
}
xm::Settings MixProcessor::settings() const { xm::Settings s; s.style = (int) raw[style]->load(); s.space = *raw[space] / 100; s.pump = *raw[pump] / 100; s.width = *raw[width] / 100; s.bassTrim = *raw[bassTrim]; s.color = *raw[color] / 100; s.peakDb = *raw[peak]; s.kickSteps = kickSteps; s.snareSteps = snareSteps; return s; }

void MixProcessor::prepareToPlay(double rate, int block) {
    if (currentStage == Stage::listening) cancelMix();
    strip.prepare(rate); active = node->getPlan(); activeTrims = node->getTrims(); const bool on = active.valid || activeTrims.any(); if (on) { auto p = activeTrims.apply(active); p.gainDb += node->offsetDb; strip.reset(p); } wet = on ? 1.0f : 0.0f;
    dry.setSize(2, jmax(block, 16)); duck.assign((size_t) dry.getNumSamples(), 1); ramp = (float) (1 / (rate * .02)); duckOn = 0; duckDepth = activeTrims.apply(active).duckDb;
    captureTarget = (int) (rate * captureSeconds); meter.prepare(rate); for (auto& t : tp) t.reset(); maxPeak = 0; hubGain = 1; setLatencySamples(0);
}
void MixProcessor::processBlock(AudioBuffer<float>& b, MidiBuffer&) {
    ScopedNoDenormals noDenormals; if (b.getNumChannels() < 2 || b.getNumSamples() == 0) return;
    for (int c = 0; c < 2; ++c) { auto* d = b.getWritePointer(c); for (int i = 0; i < b.getNumSamples(); ++i) if (!std::isfinite(d[i])) d[i] = 0; }
    for (int c = 2; c < b.getNumChannels(); ++c) b.clear(c, 0, b.getNumSamples());
    if (isHub()) processHub(b); else processChannel(b);
}
void MixProcessor::processChannel(AudioBuffer<float>& b) {
    auto& session = Session::get(); const int total = b.getNumSamples(); const double fs = getSampleRate(); const bool live = !isNonRealtime();
    bool playing = true, timed = false; double ppq = 0, bpm = 0;
    if (auto* h = getPlayHead()) if (const auto p = h->getPosition()) { playing = p->getIsPlaying(); if (p->getPpqPosition() && p->getBpm()) { ppq = *p->getPpqPosition(); bpm = *p->getBpm(); timed = playing && bpm > 20; } }
    // Escuta o som de entrada, sem o que o próprio plugin já fez.
    if (node->armed && live && playing && session.sound) {
        node->writing = true;
        if (node->armed) { const int p = node->capPos, n = jmin(total, (int) node->capL.size() - p); if (n > 0) { std::copy_n(b.getReadPointer(0), n, node->capL.data() + p); std::copy_n(b.getReadPointer(1), n, node->capR.data() + p); if (timed && node->marks.size() < node->marks.capacity()) node->marks.push_back({p, ppq, bpm / 60 / fs}); node->capPos = p + n; } }
        node->writing = false;
    }
    float statsLufs = -100; { const SpinLock::ScopedTryLockType g(node->planLock); if (g.isLocked()) { active = node->plan; activeTrims = node->trims; statsLufs = node->stats.lufs; activeLoss = node->stats.lossDb; } }
    const bool on = active.valid || activeTrims.any(); auto now = activeTrims.apply(active); now.gainDb += node->offsetDb;
    if (live && listenClean) { xm::Plan clean; clean.valid = true; clean.gainDb = now.gainDb + (active.valid ? activeLoss : 0.0f); clean.duckDb = now.duckDb; clean.duckBeats = now.duckBeats; clean.steps = now.steps; clean.peakDb = now.peakDb; clean.loudDb = now.loudDb; now = clean; }
    const double perBeat = timed ? 60 / bpm * fs : 1, ppqEnd = ppq + total / perBeat; const int kind = node->type();
    if (timed && (kind == xm::kick || kind == xm::drums) && b.getMagnitude(0, total) > jmax(.003f, xm::dbToGain(statsLufs - 3))) session.kickBeat = ppqEnd;
    const double since = ppq - session.kickBeat; const float duckTarget = timed && since > -.5 && since < (now.steps == xm::everyBeat ? 1.6 : 4.5) ? 1.0f : 0.0f;
    const float wetTarget = on && !(live && session.original) ? 1.0f : 0.0f;
    if (on) strip.set(now);
    const bool scope = scopeUsers > 0;
    for (int at = 0; at < total;) {
        const int n = jmin(total - at, dry.getNumSamples()); float* w[2]{b.getWritePointer(0, at), b.getWritePointer(1, at)};
        if (scope) for (int i = 0; i < n; ++i) scopeIn[(size_t) ((scopeWrite + i) % scopeSize)].store(.5f * (w[0][i] + w[1][i]), std::memory_order_relaxed);
        if (on || wet > 0) {
            for (int c = 0; c < 2; ++c) dry.copyFrom(c, 0, w[c], n);
            for (int i = 0; i < n; ++i) {
                duckOn += jlimit(-ramp, ramp, duckTarget - duckOn); duckDepth += (now.duckDb - duckDepth) * ramp; const double beat = ppq + (at + i) / perBeat;
                duck[(size_t) i] = duckOn > 0 && duckDepth > .01f ? xm::dbToGain(-duckDepth * duckOn * xm::duckAt(beat, perBeat / fs, now.duckBeats, now.steps)) : 1.0f;
            }
            strip.process(w[0], w[1], n, duck.data());
            for (int i = 0; i < n; ++i) { wet += jlimit(-ramp, ramp, wetTarget - wet); for (int c = 0; c < 2; ++c) w[c][i] = wet >= 1 ? w[c][i] : w[c][i] * wet + dry.getSample(c, i) * (1 - wet); }
        }
        if (scope) { for (int i = 0; i < n; ++i) scopeOut[(size_t) ((scopeWrite + i) % scopeSize)].store(.5f * (w[0][i] + w[1][i]), std::memory_order_relaxed); scopeWrite = (scopeWrite + n) % scopeSize; scopePos = scopeWrite; }
        at += n;
    }
    compHold = jmax(on ? strip.takeCompPeak() : 0.0f, compHold * (float) std::exp(-total / (fs * .8))); compReduction = compHold;
    levelNow = jmax(b.getMagnitude(0, total), levelNow * (float) std::exp(-total / (fs * .25))); node->level = xm::gainToDb(levelNow);
}
void MixProcessor::processHub(AudioBuffer<float>& b) {
    auto& session = Session::get(); const int n = b.getNumSamples(); const bool live = !isNonRealtime();
    if (activeHub) {
        const bool audible = b.getMagnitude(0, n) > .001f; session.sound = live && audible && currentStage == Stage::listening;
        if (session.sound) { heardSamples += n; if (heardSamples >= captureTarget) { session.sound = false; auto e = Stage::listening; if (currentStage.compare_exchange_strong(e, Stage::solving)) wantSolve = true; } }
        float diff = 0; { const SpinLock::ScopedTryLockType g(resultLock); if (g.isLocked() && current.valid) diff = current.lufsAfter - current.lufsBefore; }
        const float g = live && session.match ? xm::dbToGain(session.original ? jmin(0.0f, diff) : -jmax(0.0f, diff)) : 1.0f;
        if (!approximatelyEqual(g, 1.0f) || !approximatelyEqual(hubGain, 1.0f)) for (int i = 0; i < n; ++i) { hubGain += (g - hubGain) * ramp * 4; if (std::abs(g - hubGain) < 1e-5f) hubGain = g; b.getWritePointer(0)[i] *= hubGain; b.getWritePointer(1)[i] *= hubGain; }
    }
    if (resetMeters.exchange(false)) { meter.reset(); maxPeak = 0; }
    for (int i = 0; i < n; ++i) maxPeak = jmax(maxPeak, tp[0].tick(b.getSample(0, i)), tp[1].tick(b.getSample(1, i)));
    meter.process(b.getReadPointer(0), b.getReadPointer(1), n); meters.shortTerm = meter.shortTermLufs(); meters.integrated = meter.integratedLufs(); meters.truePeak = xm::gainToDb(maxPeak);
}

void MixProcessor::startMix(bool add) {
    if (!activeHub || currentStage != Stage::idle || captureTarget <= 0) return;
    const auto ch = Session::get().channels(); if (ch.empty()) { say(T8("Nenhum canal com XMixing. Coloque o plugin nos canais ou grupos do projeto.")); return; }
    adding = add && result().valid;
    for (auto& n : ch) { n->armed = false; if (adding && n->getStats().valid) continue; while (n->writing) Thread::yield(); n->capL.assign((size_t) captureTarget, 0); n->capR = n->capL; n->marks.clear(); n->marks.reserve(60000); n->capPos = 0; n->armed = true; }
    say({}); heardSamples = 0; currentStage = Stage::listening;
}
void MixProcessor::cancelMix() { auto e = Stage::listening; if (currentStage.compare_exchange_strong(e, Stage::idle)) { Session::get().sound = false; for (auto& n : Session::get().channels()) n->armed = false; } }
void MixProcessor::run() {
    while (!threadShouldExit()) {
        wait(50); if (threadShouldExit()) return;
        activeHub = Session::get().claim(node.get()); if (!activeHub) continue;
        Session::get().stage = (int) stage(); Session::get().progress = captureProgress();
        bool dirty = knobsDirty; for (auto& n : Session::get().channels()) dirty = dirty || n->typeDirty;
        bool tone = false; for (auto& n : Session::get().channels()) tone = tone || (n->toneDirty && Time::getMillisecondCounter() - n->changedAt > 150);
        if (wantSolve.exchange(false)) { collect(adding); solveMix(false); resetMeters = true; currentStage = Stage::idle; }
        else if (dirty && currentStage == Stage::idle && Time::getMillisecondCounter() - changedAt > 200) { if (result().valid) solveMix(false); else { knobsDirty = false; for (auto& n : Session::get().channels()) n->typeDirty = false; } }
        else if (tone && currentStage == Stage::idle) { if (result().valid) solveMix(true); else for (auto& n : Session::get().channels()) n->toneDirty = false; }
    }
}
void MixProcessor::collect(bool add) {
    // Se alguma pista já se chama kick ou bateria, um palpite de "kick" pelo som em outra pista quase sempre está errado.
    const auto nodes = Session::get().channels(); bool named = false; for (auto& n : nodes) { const int t = n->typeParam != xm::autoType ? n->typeParam.load() : n->nameType.load(); named = named || t == xm::kick || t == xm::drums; }
    bool kickHeard = false; if (!add) { kickSteps = xm::everyBeat; snareSteps = 0; }
    for (auto& n : nodes) {
        if (add && n->getStats().valid) continue;
        const bool took = n->armed.exchange(false); while (n->writing) Thread::yield();
        if (!took) { n->heard.reset(); const SpinLock::ScopedLockType g(n->planLock); n->stats = {}; continue; } // canal criado durante a escuta
        auto a = std::make_shared<xm::Audio>(); a->rate = getSampleRate(); a->l = std::move(n->capL); a->r = std::move(n->capR); n->capL = {}; n->capR = {};
        auto s = xm::measure(*a); const int known = n->typeParam != xm::autoType ? n->typeParam.load() : n->nameType != xm::autoType ? n->nameType.load() : s.guess; if (s.valid && (known == xm::kick || (known == xm::drums && !kickHeard))) { kickSteps = xm::kickPattern(*a, n->marks); kickHeard = kickHeard || known == xm::kick; } if (s.valid && known == xm::snare) snareSteps = snareSteps | xm::kickPattern(*a, n->marks, 0); if (named && n->typeParam == xm::autoType && n->nameType == xm::autoType && (s.guess == xm::kick || s.guess == xm::drums)) s.guess = xm::synth; n->heard = s.valid ? a : nullptr; n->hasMeasured = false; n->guess = s.guess; const SpinLock::ScopedLockType g(n->planLock); n->stats = s;
    }
}
void MixProcessor::solveMix(bool onlyTone) { // onlyTone: mexeram no timbre de um canal; acerta o volume dele sem mudar os outros
    if (!onlyTone) knobsDirty = false; const auto nodes = Session::get().channels(); std::vector<xm::Channel> ch; int silent = 0;
    for (auto& n : nodes) { if (!onlyTone) n->typeDirty = false; n->toneDirty = false; xm::Channel c; c.trims = n->getTrims(); c.measured = n->measured; c.hasMeasured = n->hasMeasured; c.type = n->type(); c.preset = n->preset; c.stats = n->getStats(); c.audio = n->heard.get(); c.offsetDb = n->offsetDb; if (!c.stats.valid) ++silent; ch.push_back(c); }
    auto previous = result(); auto r = xm::solve(ch, settings(), previous.commonDb, onlyTone);
    if (!r.valid) { say(T8("Não ouvi nenhum canal. Confira se o XMixing está nos canais e toque o drop.")); return; }
    if (r.lufsAfter < -99) { r.lufsBefore = previous.lufsBefore; r.lufsAfter = previous.lufsAfter; r.peakDb = previous.peakDb; r.peakBefore = previous.peakBefore; r.before = previous.before; r.after = previous.after; r.hasCurves = previous.hasCurves; }
    for (size_t i = 0; i < nodes.size(); ++i) { const SpinLock::ScopedLockType g(nodes[i]->planLock); nodes[i]->plan = ch[i].plan; { auto& to = nodes[i]->stats; const auto& from = ch[i].stats; to.lossDb = from.lossDb; to.after = from.after; to.hasAfter = from.hasAfter; to.compMax = from.compMax; to.compShift = from.compShift; to.lowBody = from.lowBody; } nodes[i]->measured = ch[i].measured; nodes[i]->hasMeasured = ch[i].hasMeasured; }
    { const SpinLock::ScopedLockType g(resultLock); current = r; }
    silentChannels = silent; if (onlyTone) return;
    if (!previous.valid && r.lufsAfter < r.lufsBefore) Session::get().match = true; // o original quase sempre é bem mais alto: comparar sem igualar engana
    say(T8("Mix pronto com ") + String((int) nodes.size() - silent) + T8(" canais.") + (silent ? " " + String(silent) + T8(" sem som no trecho.") : String()));
}

void MixProcessor::getStateInformation(MemoryBlock& data) {
    auto state = params.copyState(); auto join = [](const auto& v) { StringArray t; for (auto x : v) t.add(String((float) x, 3)); return t.joinIntoString(" "); };
    state.setProperty("uiScale", uiScale.load(), nullptr); ValueTree a("Mix"); const auto p = node->getPlan(); const auto s = node->getStats(); const auto r = result();
    a.setProperty("name", node->customName(), nullptr); a.setProperty("valid", p.valid, nullptr); a.setProperty("gain", p.gainDb, nullptr); a.setProperty("hp", p.hpHz, nullptr); a.setProperty("width", p.width, nullptr); a.setProperty("mono", p.monoHz, nullptr); a.setProperty("duck", p.duckDb, nullptr); a.setProperty("release", p.duckBeats, nullptr); a.setProperty("steps", (int) p.steps, nullptr); a.setProperty("kickSteps", (int) kickSteps, nullptr); a.setProperty("snareSteps", (int) snareSteps, nullptr); a.setProperty("eq", join(p.eqDb), nullptr);
    a.setProperty("sat", p.sat, nullptr); a.setProperty("comp", p.comp, nullptr); a.setProperty("punch", p.punch, nullptr); a.setProperty("attack", p.attackMs, nullptr); a.setProperty("compRelease", p.releaseMs, nullptr); a.setProperty("inPeak", s.peakDb, nullptr); a.setProperty("inLoud", s.loudDb, nullptr);
    a.setProperty("heard", s.valid, nullptr); a.setProperty("lufs", s.lufs, nullptr); a.setProperty("loss", s.lossDb, nullptr); a.setProperty("guess", s.guess, nullptr); a.setProperty("curve", join(s.curve), nullptr);
    a.setProperty("target", p.targetLu, nullptr); a.setProperty("spaceDb", join(p.spaceDb), nullptr); a.setProperty("spaceFor", join(p.spaceFor), nullptr); a.setProperty("compMax", s.compMax, nullptr); a.setProperty("compShift", s.compShift, nullptr); a.setProperty("lowBody", s.lowBody, nullptr); if (s.hasAfter) a.setProperty("curveAfter", join(s.after), nullptr);
    if (r.hasCurves) { a.setProperty("mixBefore", join(r.before), nullptr); a.setProperty("mixAfter", join(r.after), nullptr); a.setProperty("peakBefore", r.peakBefore, nullptr); }
    a.setProperty("mixed", r.valid, nullptr); a.setProperty("silent", silentChannels.load(), nullptr); a.setProperty("common", r.commonDb, nullptr); a.setProperty("peak", r.peakDb, nullptr); a.setProperty("before", r.lufsBefore, nullptr); a.setProperty("after", r.lufsAfter, nullptr);
    state.removeChild(state.getChildWithName("Mix"), nullptr); state.appendChild(a, nullptr); if (auto xml = state.createXml()) copyXmlToBinary(*xml, data);
}
void MixProcessor::setStateInformation(const void* data, int size) {
    auto xml = getXmlFromBinary(data, size); if (!xml || !xml->hasTagName(params.state.getType())) return;
    roleChosen = true;
    auto state = ValueTree::fromXml(*xml); if (const float z = (float) state.getProperty("uiScale", 1.0f); std::isfinite(z)) uiScale = jlimit(.6f, 1.6f, z); const auto a = state.getChildWithName("Mix");
    auto num = [&a](const char* k, float lo, float hi, float def) { const float v = (float) a.getProperty(k, def); return std::isfinite(v) ? jlimit(lo, hi, v) : def; };
    auto split = [&a](const char* k, auto& out, float lo, float hi) { const auto p = StringArray::fromTokens(a.getProperty(k).toString(), " ", ""); if (p.size() != (int) out.size()) return false; for (int i = 0; i < p.size(); ++i) { const float v = p[i].getFloatValue(); if (!std::isfinite(v)) return false; out[(size_t) i] = jlimit(lo, hi, v); } return true; };
    xm::Plan p; p.gainDb = num("gain", -60, 60, 0); p.hpHz = num("hp", 0, 1000, 0); p.width = num("width", 0, 2, 1); p.monoHz = num("mono", 0, 1000, 0); p.duckDb = num("duck", 0, 24, 0); p.duckBeats = num("release", .1f, .9f, .5f); p.steps = (unsigned) num("steps", 0, 65535, xm::everyBeat); kickSteps = (unsigned) num("kickSteps", 0, 65535, xm::everyBeat); snareSteps = (unsigned) num("snareSteps", 0, 65535, 0); p.sat = num("sat", 0, 1, 0); p.comp = num("comp", 0, 1, 0); p.punch = num("punch", 0, 1, 0); p.attackMs = num("attack", 1, 200, 10); p.releaseMs = num("compRelease", 5, 1000, 80); p.peakDb = num("inPeak", -100, 40, -6); p.loudDb = num("inLoud", -100, 40, -18); p.valid = split("eq", p.eqDb, -12, 12) && (bool) a.getProperty("valid", false);
    xm::Stats s; s.lufs = num("lufs", -100, 20, -100); s.lossDb = num("loss", -24, 12, 0); s.guess = (int) num("guess", 0, xm::numTypes - 1, 0); s.valid = split("curve", s.curve, -200, 200) && (bool) a.getProperty("heard", false);
    s.peakDb = p.peakDb; s.loudDb = p.loudDb; s.compMax = num("compMax", 0, 60, 0); s.compShift = num("compShift", -6, 18, 0); s.lowBody = a.getProperty("lowBody", false); p.loudDb -= s.compShift; s.hasAfter = split("curveAfter", s.after, -200, 200);
    p.targetLu = num("target", -40, 20, 0); split("spaceDb", p.spaceDb, -18, 0); { std::array<float, xm::numBands> who{}; if (split("spaceFor", who, 0, xm::numTypes - 1)) for (size_t i = 0; i < who.size(); ++i) p.spaceFor[i] = (int) who[i]; }
    xm::Result r; r.valid = a.getProperty("mixed", false); silentChannels = (int) num("silent", 0, 10000, 0); r.commonDb = num("common", -30, 24, 0); r.peakDb = num("peak", -100, 20, -100); r.lufsBefore = num("before", -100, 20, -100); r.lufsAfter = num("after", -100, 20, -100); r.peakBefore = num("peakBefore", -100, 40, -100); r.hasCurves = split("mixBefore", r.before, -200, 200) && split("mixAfter", r.after, -200, 200);
    { const SpinLock::ScopedLockType g(node->planLock); node->plan = p; node->stats = s; } { const SpinLock::ScopedLockType g(resultLock); current = r; }
    node->guess = s.guess; node->setCustomName(a.getProperty("name").toString());
    state.removeChild(a, nullptr); restoring = true; params.replaceState(state); restoring = false; syncNode(); readTrims(); node->toneDirty = false; node->typeDirty = false; knobsDirty = false; triggerAsyncUpdate();
}
AudioProcessorEditor* MixProcessor::createEditor() { return new MixEditor(*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MixProcessor; }
