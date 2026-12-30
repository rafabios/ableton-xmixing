#include "Editor.h"
using namespace juce;
using namespace xui;
static String db1(float v) { return num(v, 1, true) + " dB"; }
static String hz(double f) { return T8(xm::hzText(f).c_str()); }
static String autoText(const Node& n) { const int t = n.type(); return n.typeParam == xm::autoType && t != xm::autoType ? "Auto: " + T8(xm::profile(t).name) : String("Auto"); }
static void line(Graphics& g, const Path& p, Colour c, float w = 2) { g.setColour(c); g.strokePath(p, PathStrokeType(w, PathStrokeType::curved, PathStrokeType::rounded)); }
static void text(Graphics& g, const String& t, Rectangle<int> r, float size, Colour c, bool bold = false, Justification j = Justification::centredLeft) { g.setColour(c); g.setFont(font(size, bold)); g.drawFittedText(t, r, j, 1, .8f); }
static void digit(Graphics& g, const String& t, Rectangle<int> r, float size, Colour c, Justification j = Justification::centredRight) { g.setColour(c); g.setFont(digits(size)); g.drawText(t, r, j, false); } // número com largura fixa, sempre alinhado
template <typename C> static Path closed(Path p, const C& in) { p.lineTo(in.getRight(), in.getBottom()); p.lineTo(in.getX(), in.getBottom()); p.closeSubPath(); return p; }
static void hzGrid(Graphics& g, Rectangle<float> r, std::initializer_list<int> marks) {
    g.setFont(digits(10.5f)); for (int f : marks) { const float x = r.getX() + r.getWidth() * (float) (std::log(f / 25.0) / std::log(800.0)); g.setColour(col::grid); g.fillRect(x, r.getY(), 1.0f, r.getHeight()); g.setColour(col::ink3); g.drawText(f < 1000 ? String(f) : String(f / 1000) + "k", (int) x - 20, (int) r.getBottom() + 3, 40, 14, Justification::centred); }
}
void CurveView::set(const xm::Curve& before, const xm::Curve& after, float matchDb, bool ok) {
    auto c = after; for (auto& v : c) v += matchDb; if (ok == valid && a == before && b == c) return; a = before; b = c; valid = ok; repaint();
}
void CurveView::paint(Graphics& g) {
    screen(g, getLocalBounds()); const auto all = getLocalBounds().reduced(12, 8); if (!valid) return text(g, T8("O antes e depois aparece quando você mixar."), all, 13, col::ink3, false, Justification::centred);
    int lx = all.getX() + legend(g, all.getX(), all.getY(), col::before, "antes"); legend(g, lx, all.getY(), col::after, "depois"); text(g, "no mesmo volume", all.withHeight(16), 11.5f, col::ink3, false, Justification::centredRight);
    const auto in = all.toFloat().withTrimmedTop(22).withTrimmedBottom(16); hzGrid(g, in, {50, 200, 1000, 5000});
    const float top = jmax(*std::max_element(a.begin(), a.end()), *std::max_element(b.begin(), b.end())) + 3, range = 45;
    auto trace = [&](const xm::Curve& c) { Path p; for (int i = 0; i < xm::numThirds - 1; ++i) { const float x = jlimit(in.getX(), in.getRight(), in.getX() + in.getWidth() * (float) (std::log(xm::thirdHz(i) / 25) / std::log(800.0))), y = jmap(jlimit(top - range, top, c[(size_t) i]), top - range, top, in.getBottom(), in.getY()); if (i) p.lineTo(x, y); else p.startNewSubPath(x, y); } return p; };
    g.setColour(col::after.withAlpha(.1f)); g.fillPath(closed(trace(b), in)); line(g, trace(a), col::before, 1.6f); line(g, trace(b), col::after.withAlpha(.25f), 5); line(g, trace(b), col::after, 1.8f);
}
void StepList::set(std::vector<xm::Step> v) {
    bool same = v.size() == steps.size(); for (size_t i = 0; same && i < v.size(); ++i) same = v[i].name == steps[i].name && v[i].value == steps[i].value && v[i].why == steps[i].why && v[i].byHand == steps[i].byHand; if (same) return; steps = std::move(v); repaint();
}
void StepList::paint(Graphics& g) {
    auto r = getLocalBounds(); int n = 0;
    for (auto& s : steps) {
        auto c = r.removeFromTop(rowHeight); if (n) { g.setColour(Colours::white.withAlpha(.06f)); g.fillRect(c.withHeight(1)); } ++n; led(g, c.removeFromLeft(12).toFloat().getCentre().translated(0, -8), 2.6f, true, s.byHand ? Colours::white : col::after); // luz branca: você mexeu
        c.removeFromLeft(12); c = c.withSizeKeepingCentre(c.getWidth(), 33); auto head = c.removeFromTop(17); { const auto v = T8(s.value.c_str()); const auto at = head.removeFromRight(118); if (v.containsAnyOf("0123456789")) digit(g, v, at, 13.5f, col::ink); else text(g, v, at, 13, col::ink, true, Justification::centredRight); } text(g, T8(s.name.c_str()), head, 13, col::ink, true);
        text(g, (s.byHand ? T8("Você mexeu. ") : String()) + T8(s.why.c_str()), c, 12, col::ink3);
    }
}

ChannelGraph::ChannelGraph(MixProcessor& p) : processor(p) { specIn.fill(-100); specOut.fill(-100); ++processor.scopeUsers; startTimerHz(25); }
ChannelGraph::~ChannelGraph() { --processor.scopeUsers; }
float ChannelGraph::xOf(double f) const { const auto r = area(); return r.getX() + r.getWidth() * (float) (std::log(f / 25) / std::log(800.0)); }
float ChannelGraph::yOf(float db) const { const auto r = area(); return r.getCentreY() - db / 15 * r.getHeight() / 2; }
RangedAudioParameter* ChannelGraph::param(int b) const { return processor.params.getParameter("eq" + String(b + 1)); }
int ChannelGraph::bandAt(Point<float> at) const {
    const auto p = processor.node->getTrims().apply(processor.node->getPlan()); int best = -1; float d = 22; for (int b = 0; b < xm::numBands; ++b) { const float v = at.getDistanceFrom({xOf(xm::bandHz[(size_t) b]), yOf(p.eqDb[(size_t) b])}); if (v < d) { d = v; best = b; } } return best;
}
void ChannelGraph::mouseMove(const MouseEvent& e) { const int b = bandAt(e.position); if (b != hover) { hover = b; setMouseCursor(b >= 0 ? MouseCursor::UpDownResizeCursor : MouseCursor::NormalCursor); repaint(); } }
void ChannelGraph::mouseDown(const MouseEvent& e) { drag = bandAt(e.position); if (drag >= 0) { auto* p = param(drag); dragStart = p->convertFrom0to1(p->getValue()); p->beginChangeGesture(); } }
void ChannelGraph::mouseDrag(const MouseEvent& e) { if (drag >= 0) { auto* p = param(drag); p->setValueNotifyingHost(p->convertTo0to1(jlimit(-12.0f, 12.0f, dragStart - (float) e.getDistanceFromDragStartY() * 30 / area().getHeight()))); repaint(); } }
void ChannelGraph::mouseUp(const MouseEvent&) { if (drag >= 0) param(drag)->endChangeGesture(); drag = -1; }
void ChannelGraph::mouseDoubleClick(const MouseEvent& e) { const int b = bandAt(e.position); if (b >= 0) { auto* p = param(b); p->beginChangeGesture(); p->setValueNotifyingHost(p->convertTo0to1(0)); p->endChangeGesture(); } }
void ChannelGraph::timerCallback() {
    constexpr int N = 4096; std::vector<std::complex<double>> x((size_t) N); const int pos = processor.scopePos; const double rate = jmax(8000.0, processor.getSampleRate());
    for (int i = 0; i < N; ++i) { const auto k = (size_t) ((pos - N + i + MixProcessor::scopeSize) % MixProcessor::scopeSize); const double w = .5 - .5 * std::cos(2 * xm::pi * i / N); x[(size_t) i] = {processor.scopeIn[k].load(std::memory_order_relaxed) * w, processor.scopeOut[k].load(std::memory_order_relaxed) * w}; }
    xm::fft(x);
    for (size_t b = 0; b < specIn.size(); ++b) {
        const double lo = 25 * std::pow(800.0, (double) b / specIn.size()) * N / rate, hi = jmax(lo + 1, 25 * std::pow(800.0, (b + 1.0) / specIn.size()) * N / rate); double a = 0, o = 0;
        for (int k = jmax(1, (int) lo); k < (int) std::ceil(hi) && k < N / 2; ++k) { const auto p = x[(size_t) k], q = std::conj(x[(size_t) (N - k)]); a = jmax(a, std::norm(p + q)); o = jmax(o, std::norm(p - q)); }
        auto fall = [&](float& v, double pw) { const float db = (float) (10 * std::log10(pw / 4 / ((double) N * N / 16) + 1e-12) + 3 * std::log2(lo * rate / N / 1000)); v = db > v ? db : v + (db - v) * .12f; }; fall(specIn[b], a); fall(specOut[b], o);
    }
    repaint();
}
void ChannelGraph::paint(Graphics& g) {
    screen(g, getLocalBounds()); const auto head = getLocalBounds().reduced(16, 10).withHeight(16);
    const auto in = area(); const auto stats = processor.node->getStats(); const auto automatic = processor.node->getPlan(); const auto plan = processor.node->getTrims().apply(automatic); auto showIn = specIn, showOut = specOut;
    const bool live = *std::max_element(specIn.begin(), specIn.end()) > -78, average = !live && stats.valid && stats.hasAfter; const float level = automatic.valid ? plan.gainDb + processor.node->offsetDb + stats.lossDb : 0.0f; for (auto& v : showOut) v -= level;
    if (average) { const float top = *std::max_element(stats.curve.begin(), stats.curve.end()) + 12; for (size_t i = 0; i < showIn.size(); ++i) { const double at = jlimit(0.0, xm::numThirds - 1.001, ((double) i + .5) / (double) showIn.size() * std::log10(800.0) * 10); const auto k = (size_t) at; const float f = (float) (at - (double) k); showIn[i] = stats.curve[k] + (stats.curve[k + 1] - stats.curve[k]) * f - top; showOut[i] = stats.after[k] + (stats.after[k + 1] - stats.after[k]) * f - top - stats.lossDb; } }
    int x = head.getX(); x += legend(g, x, head.getY(), col::before, "antes"); x += legend(g, x, head.getY(), col::after, "depois"); legend(g, x, head.getY(), col::process, "EQ: arraste os pontos"); text(g, live ? T8("tocando agora, no mesmo volume") : average ? T8("média do trecho ouvido, no mesmo volume") : T8("dê play para ver o som"), head, 12, col::ink3, false, Justification::centredRight);
    hzGrid(g, in, {50, 100, 200, 500, 1000, 2000, 5000, 10000}); for (float d : {-10.0f, 0.0f, 10.0f}) { g.setColour(d == 0 ? col::ink3.withAlpha(.5f) : col::grid); g.fillRect(in.getX(), yOf(d), in.getWidth(), 1.0f); digit(g, num(d, 0, true), Rectangle<float>(in.getRight() + 2, yOf(d) - 7, 28, 14).toNearestInt(), 10.5f, col::ink3); }
    auto curve = [&](const auto& s) { Path p; for (size_t i = 0; i < s.size(); ++i) { const float px = in.getX() + in.getWidth() * ((float) i + .5f) / (float) s.size(), y = jmap(jlimit(-75.0f, 0.0f, s[i]), -75.0f, 0.0f, in.getBottom(), in.getY()); if (i) p.lineTo(px, y); else p.startNewSubPath(px, y); } return p; };
    Graphics::ScopedSaveState clip(g); g.reduceClipRegion(in.toNearestInt().expanded(1)); if (live || average) { g.setColour(col::after.withAlpha(.1f)); g.fillPath(closed(curve(showOut), in)); line(g, curve(showIn), col::before, 1.6f); line(g, curve(showOut), col::after.withAlpha(.22f), 5); line(g, curve(showOut), col::after, 1.8f); }
    std::array<xm::Coeffs, xm::numBands> c; for (int b = 0; b < xm::numBands; ++b) c[(size_t) b] = xm::bandCoeffs(b, 96000, plan.eqDb[(size_t) b]);
    const auto h1 = xm::Coeffs::highpass(96000, jmax(10.0f, plan.hpHz), plan.hpHz < 40 ? .7071 : .5412), h2 = xm::Coeffs::highpass(96000, jmax(10.0f, plan.hpHz), 1.3066); Path p;
    for (int i = 0; i <= 200; ++i) { const double f = 25 * std::pow(800.0, i / 200.0); double db = 0; for (auto& q : c) db += q.magDb(f, 96000); if (plan.hpHz > 0) db += h1.magDb(f, 96000) + (plan.hpHz < 40 ? 0 : h2.magDb(f, 96000)); const float px = xOf(f), y = yOf((float) jmax(-40.0, db)); if (i) p.lineTo(px, y); else p.startNewSubPath(px, y); }
    line(g, p, col::process, 2.2f);
    for (int b = 0; b < xm::numBands; ++b) {
        const Point<float> at(xOf(xm::bandHz[(size_t) b]), yOf(plan.eqDb[(size_t) b])); const bool hot = b == hover || b == drag, touched = std::abs(param(b)->convertFrom0to1(param(b)->getValue())) > .04f; const float r = hot ? 7.5f : 5.5f;
        g.setColour(col::screen); g.fillEllipse(Rectangle<float>(r * 2 + 4, r * 2 + 4).withCentre(at)); g.setColour(col::process); if (touched) g.fillEllipse(Rectangle<float>(r * 2, r * 2).withCentre(at)); else g.drawEllipse(Rectangle<float>(r * 2 - 2, r * 2 - 2).withCentre(at), 2); // cheio: você mexeu
        if (hot) { const auto box = Rectangle<float>(140, 22).withCentre({jlimit(in.getX() + 72, in.getRight() - 72, at.x), at.y > in.getCentreY() ? at.y - 24 : at.y + 24}); g.setColour(col::raised); g.fillRoundedRectangle(box, 6); digit(g, hz(xm::bandHz[(size_t) b]) + " " + db1(plan.eqDb[(size_t) b]), box.toNearestInt(), 11.5f, col::ink, Justification::centred); }
    }
}

// Tipo do canal e, ao lado, os presets daquele tipo. Número do item: 1 + tipo, ou 1 + preset (1 = automático).
static void fillTypes(ComboBox& box, std::weak_ptr<Node> target) {
    box.setTitle("Tipo do canal"); box.addItem("Auto", 1); for (int t = 1; t < xm::numTypes; ++t) box.addItem(T8(xm::profile(t).name), 1 + t);
    box.onChange = [&box, target] { const auto n = target.lock(); if (!n) return; const ScopedLock g(Session::get().lock); const int id = box.getSelectedId(); if (id > 0 && n->setType) n->setType(id - 1); };
}
static void fillPresets(ComboBox& box, std::weak_ptr<Node> target) {
    box.setTitle("Preset do canal"); box.setTextWhenNoChoicesAvailable(T8("Sem presets"));
    box.onChange = [&box, target] { const auto n = target.lock(); if (!n) return; const ScopedLock g(Session::get().lock); const int id = box.getSelectedId(); if (id > 1) { if (n->setPreset) n->setPreset(id - 1); } else if (id == 1 && n->setType) n->setType(n->typeParam); };
}
static void showType(ComboBox& box, ComboBox& preset, const Node& n) {
    if (n.typeParam == xm::autoType) { const auto t = autoText(n); if (box.getText() != t) { box.changeItemText(1, t); box.setSelectedId(1, dontSendNotification); box.setText(t, dontSendNotification); } }
    else if (box.getSelectedId() != 1 + n.typeParam) box.setSelectedId(1 + n.typeParam, dontSendNotification);
    const int type = n.type(); auto& listed = preset.getProperties(); // a lista muda junto com o tipo
    if ((int) listed.getWithDefault("type", -1) != type) {
        listed.set("type", type); preset.clear(dontSendNotification); int count = 0;
        for (int i = 1; i < xm::numPresets; ++i) if (const auto& p = xm::presets[(size_t) i]; type != xm::autoType && p.type == type) { if (count++ == 0) preset.addItem(T8("Preset automático"), 1); preset.addItem(T8(p.name), 1 + i); }
        preset.setEnabled(count > 0);
    }
    if (preset.getNumItems() == 0) { if (preset.getText() != "Sem presets") preset.setText("Sem presets", dontSendNotification); preset.setTooltip({}); return; }
    const int now = n.preset, id = now > 0 && xm::presetFor(now, type).type == type ? 1 + now : 1; if (preset.getSelectedId() != id) preset.setSelectedId(id, dontSendNotification);
    preset.setTooltip(id > 1 ? T8(xm::presets[(size_t) now].about) : T8("Escolha uma receita pronta para este tipo de canal. O MIXAR continua corrigindo pelo som dele."));
}
// Larguras fixas: menus, números e luzes ficam sempre na mesma linha vertical.
ChannelRow::Columns ChannelRow::columns(Rectangle<int> r) {
    r = r.reduced(10, 0); Columns c; const auto take = [&r](int w, int gap) { auto q = r.removeFromLeft(w); r.removeFromLeft(gap); return q; };
    c.name = take(158, 0); c.type = take(144, 8); c.preset = take(158, 6); c.gain = take(66, 14); c.lamps = take(lampWidth * numLamps, 8); c.meter = r.removeFromRight(64); r.removeFromRight(14); c.offset = r; return c;
}
ChannelRow::ChannelRow(std::shared_ptr<Node> n) : node(std::move(n)) {
    name.setEditable(false, true); name.setFont(font(13.5f, true)); name.setMinimumHorizontalScale(.8f); name.setColour(Label::textColourId, col::ink); name.setBorderSize({0, 0, 0, 4}); name.setTooltip(T8("Duplo clique para renomear")); name.onTextChange = [this] { node->setCustomName(name.getText()); }; name.addMouseListener(this, false); addAndMakeVisible(name);
    fillTypes(type, node); fillPresets(preset, node); addAndMakeVisible(type); addAndMakeVisible(preset);
    offset.setSliderStyle(Slider::LinearHorizontal); offset.setTextBoxStyle(Slider::TextBoxRight, false, 46, 20); offset.setRange(-12, 12, .1); offset.setDoubleClickReturnValue(true, 0); offset.setTitle("Seu ajuste de volume"); offset.textFromValueFunction = [](double v) { return num((float) v, 1, true); }; offset.valueFromTextFunction = [](const String& t) { return t.replace(T8("−"), "-").replaceCharacter(',', '.').trim().getDoubleValue(); }; offset.updateText();
    offset.setColour(Slider::textBoxOutlineColourId, Colours::transparentBlack);
    offset.setTooltip(T8("Seu ajuste em cima do que o plugin decidiu. Duplo clique volta a zero.")); offset.onValueChange = [this] { const ScopedLock g(Session::get().lock); if (node->setOffset) node->setOffset((float) offset.getValue()); }; addAndMakeVisible(offset); refresh();
}
void ChannelRow::refresh() {
    if (!name.isBeingEdited()) { const auto n = node->name(); name.setText(n.isEmpty() ? T8("(sem nome)") : n, dontSendNotification); }
    showType(type, preset, *node);
    if (!offset.isMouseButtonDown()) offset.setValue(node->offsetDb, dontSendNotification); repaint();
}
void ChannelRow::resized() { at = columns(getLocalBounds()); name.setBounds(at.name); type.setBounds(at.type.reduced(0, 7)); preset.setBounds(at.preset.reduced(0, 7)); offset.setBounds(at.offset.reduced(0, 8)); }
void ChannelRow::paint(Graphics& g) {
    g.setColour(Colours::white.withAlpha(.055f)); g.fillRect(getLocalBounds().withTop(getHeight() - 1).reduced(10, 0)); if (selected || isMouseOver(true)) { g.setColour(Colours::white.withAlpha(selected ? .1f : .04f)); g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(0, 1), 5); }
    if (selected) { g.setColour(col::after); g.fillRoundedRectangle(0, 9, 3, (float) getHeight() - 18, 1.5f); }
    const auto p = node->getTrims().apply(node->getPlan()); const bool heard = node->getStats().valid; digit(g, p.valid ? num(p.gainDb + node->offsetDb, 1, true) : "--", at.gain, 14.5f, col::ink);
    if (p.valid && !heard) text(g, T8("não tocou no trecho"), at.lamps, 12, col::ink3, false, Justification::centred);
    else { bool eq = false; for (float e : p.eqDb) eq = eq || std::abs(e) >= .2f; const bool on[numLamps]{p.valid && eq, p.sat > .005f, p.comp > .005f, p.punch > .005f, p.duckDb > .05f}; for (int i = 0; i < numLamps; ++i) led(g, {(float) at.lamps.getX() + ((float) i + .5f) * lampWidth, (float) at.lamps.getCentreY()}, 3.4f, on[i]); }
    const float v = node->level; ledBar(g, at.meter.toFloat().withSizeKeepingCentre((float) at.meter.getWidth(), 9), 12, (v + 48) / 48, v > 0);
}

struct KnobInfo { const char *id, *name, *about, *unit, *help; int places; };
static const std::array<KnobInfo, 6> hubInfo{{
    {"space", "Espaço", "quanto os outros cedem", "%", "Espaço: quanto os canais menos importantes cedem no EQ para os principais aparecerem.", 0},
    {"pump", "Pump", "abaixa na batida", "%", "Pump: quanto o baixo e os synths abaixam na batida do kick. 0% desliga.", 0},
    {"width", "Largura", "abertura do estéreo", "%", "Largura: abertura do estéreo por tipo de canal. 0% mantém a original.", 0},
    {"color", "Caráter", "timbre e corpo", "%", "Caráter: quanto usar de EQ de timbre, saturação, compressão e punch. 0% deixa só volume, corte e espaço.", 0},
    {"bass", "Baixo", "volume do baixo", " dB", "Baixo: volume do baixo em relação ao alvo do estilo.", 1},
    {"peak", "Folga", "pico da soma", " dBFS", "Folga: pico da soma dos canais, para sobrar espaço para o master.", 1}}};
static const std::array<KnobInfo, 7> stripInfo{{
    {"cut", "Corte", "tira o grave", "", "Corte: tira o que está abaixo desta frequência. No mínimo, fica automático.", 0},
    {"sat", "Saturação", "harmônicos e corpo", "", "Saturação: cria harmônicos e dá corpo. O volume é compensado, então você ouve só o timbre.", 0},
    {"comp", "Compressão", "segura os picos", "", "Compressão: segura os picos e deixa o canal mais firme. O volume é compensado.", 0},
    {"punch", "Punch", "realça o ataque", "", "Punch: realça o começo de cada nota ou batida.", 0},
    {"duck", "Pump", "abaixa na batida", "", "Pump: quanto este canal abaixa na batida do kick.", 0},
    {"wide", "Largura", "abertura do estéreo", "", "Largura: 100% mantém o estéreo do canal. O grave continua no centro.", 0},
    {"offset", "Volume", "ajuste final", "", "Volume: seu ajuste em cima do volume que o plugin decidiu.", 1}}};

MixView::MixView(MixProcessor& p) : processor(p), graph(p) {
    setLookAndFeel(&theme);
    auto knob = [&](Knob& k, const KnobInfo& n) {
        auto& s = k.slider; s.setSliderStyle(Slider::RotaryHorizontalVerticalDrag); s.setTextBoxStyle(Slider::TextBoxBelow, false, 98, 23); s.setTitle(T8(n.name)); s.setDescription(T8(n.help)); k.help = T8(n.help); s.setColour(Slider::textBoxOutlineColourId, Colours::transparentBlack); s.setColour(Slider::textBoxTextColourId, col::ink);
        k.label.setText(T8(n.name), dontSendNotification); k.label.setFont(font(13.5f, true)); k.label.setColour(Label::textColourId, col::ink); k.about.setText(T8(n.about), dontSendNotification); k.about.setFont(font(11.5f)); k.about.setColour(Label::textColourId, col::ink3); for (auto* l : {&k.label, &k.about}) { l->setJustificationType(Justification::centred); l->setInterceptsMouseClicks(false, false); addChildComponent(*l); } addChildComponent(s);
        k.attach = std::make_unique<APVTS::SliderAttachment>(p.params, n.id, s); s.textFromValueFunction = [places = n.places, u = String(n.unit)](double v) { return num((float) v, places) + u; }; s.valueFromTextFunction = [](const String& t) { return t.replace(T8("−"), "-").replaceCharacter(',', '.').trim().getDoubleValue(); }; s.updateText(); if (auto* q = p.params.getParameter(n.id)) s.setDoubleClickReturnValue(true, q->convertFrom0to1(q->getDefaultValue()));
    };
    for (size_t i = 0; i < knobs.size(); ++i) knob(knobs[i], hubInfo[i]);
    for (size_t i = 0; i < strip.size(); ++i) { knob(strip[i], stripInfo[i]); auto& s = strip[i].slider; s.textFromValueFunction = [this, n = (int) i](double v) { return stripText(n, v); }; s.setTextBoxIsEditable(false); s.updateText(); } // o texto é o resultado; o controle guarda só a diferença
    addChildComponent(graph);
    auto combo = [&](ComboBox& c, const char* id, const char* title, std::unique_ptr<APVTS::ComboBoxAttachment>& a) { if (auto* q = dynamic_cast<AudioParameterChoice*>(p.params.getParameter(id))) c.addItemList(q->choices, 1); a = std::make_unique<APVTS::ComboBoxAttachment>(p.params, id, c); c.setTitle(T8(title)); addChildComponent(c); };
    combo(role, "role", "Função", roleAttach); style.setTitle("Estilo"); { const char* group = ""; for (int i = 0; i < xm::numStyles; ++i) { if (String(xm::styles[i].group) != group) style.addSectionHeading(T8(group = xm::styles[i].group)); style.addItem(T8(xm::styles[i].name), i + 1); } } styleAttach = std::make_unique<APVTS::ComboBoxAttachment>(p.params, "style", style); addChildComponent(style); fillTypes(type, p.node); fillPresets(preset, p.node); addChildComponent(type); addChildComponent(preset); role.setVisible(true);
    auto button = [this](TextButton& b, const char* t, std::function<void()> f) { b.setButtonText(T8(t)); b.onClick = std::move(f); addChildComponent(b); };
    button(mix, "MIXAR", [this] { if (processor.isHub()) processor.toggleMix(); else Session::get().toggleMix(); }); mix.getProperties().set("main", true);
    button(add, "+ Outro trecho", [this] { processor.startMix(true); });
    auto hear = [this](bool before) { if (processor.isHub()) Session::get().original = before; else processor.listenClean = before; };
    button(hearBefore, "Antes", [hear] { hear(true); }); button(hearAfter, "Depois", [hear] { hear(false); }); for (auto* b : {&hearBefore, &hearAfter}) { b->setClickingTogglesState(true); b->setRadioGroupId(1); } for (auto* b : {&hearBefore, &hearAfter, &match}) b->getProperties().set("lamp", true);
    button(match, "Mesmo volume", [this] { Session::get().match = match.getToggleState(); }); match.setClickingTogglesState(true);
    button(back, "Ver a mix", [this] { chosen.reset(); showDetails(); });
    status.setFont(font(14.5f, true)); status.setColour(Label::textColourId, col::ink); helpLine.setFont(font(12)); helpLine.setColour(Label::textColourId, col::ink3); detailTitle.setFont(font(15, true)); detailTitle.setColour(Label::textColourId, col::ink); detailNote.setFont(font(12)); detailNote.setColour(Label::textColourId, col::ink3); for (auto* l : {&status, &helpLine, &detailTitle, &detailNote}) { l->setMinimumHorizontalScale(.8f); l->setBorderSize({0, 0, 0, 0}); l->setInterceptsMouseClicks(false, false); addAndMakeVisible(*l); }
    name.setEditable(false, true); name.setFont(font(17, true)); name.setColour(Label::textColourId, col::ink); name.setTooltip(T8("Duplo clique para renomear")); name.onTextChange = [this] { processor.node->setCustomName(name.getText()); }; addChildComponent(name);
    addChildComponent(curves); stepView.setViewedComponent(&steps, false); stepView.setScrollBarsShown(true, false); addAndMakeVisible(stepView); view.setViewedComponent(&list, false); view.setScrollBarsShown(true, false); addChildComponent(view);
    for (auto* v : {&view, &stepView}) { v->setScrollBarThickness(8); }
    sendLookAndFeelChange(); // recria as caixas de valor já com a fonte do tema
    rebuild(); startTimerHz(25); timerCallback();
}
MixView::~MixView() { stopTimer(); view.setViewedComponent(nullptr, false); stepView.setViewedComponent(nullptr, false); setLookAndFeel(nullptr); }
String MixView::stripText(int i, double v) const { // mostra o valor que está valendo: automático mais o ajuste
    auto t = processor.node->getTrims(); const auto plan = processor.node->getPlan(); auto pct = [](float x) { return String(roundToInt(x * 100)) + "%"; };
    switch (i) {
        case 0: { if (v >= 20) return String((int) v) + " Hz"; if (v >= 1) return "desligado"; return plan.hpHz > 0 ? String((int) plan.hpHz) + " Hz" : String("desligado"); }
        case 1: t.sat = (float) v / 100; return pct(t.apply(plan).sat);
        case 2: t.comp = (float) v / 100; return pct(t.apply(plan).comp);
        case 3: t.punch = (float) v / 100; return pct(t.apply(plan).punch);
        case 4: { t.duckDb = (float) v; const float d = t.apply(plan).duckDb; return d < .05f ? "desligado" : num(-d) + " dB"; }
        case 5: t.width = (float) v / 100; return pct(t.apply(plan).width);
        default: return db1(plan.gainDb + (float) v);
    }
}
void MixView::rebuild() {
    hub = processor.isHub(); for (auto& k : knobs) for (Component* c : std::initializer_list<Component*>{&k.slider, &k.label, &k.about}) c->setVisible(hub); for (auto& k : strip) for (Component* c : std::initializer_list<Component*>{&k.slider, &k.label, &k.about}) c->setVisible(!hub);
    for (Component* c : std::initializer_list<Component*>{&style, &add, &match, &view, &detailNote}) c->setVisible(hub);
    for (Component* c : std::initializer_list<Component*>{&type, &preset, &name, &graph}) c->setVisible(!hub);
    mix.setVisible(true); hearBefore.setVisible(true); hearAfter.setVisible(true); back.setVisible(false); curves.setVisible(hub && withCurves);
    if (hub) setSize(1432, 892); else setSize(1212, 792); plate = plates->get(getWidth(), getHeight()); resized(); repaint(); if (onNewSize) onNewSize();
}
void MixView::layoutSteps() { const int h = jmax(1, steps.wantedHeight()), w = stepView.getWidth() - (h > stepView.getHeight() ? stepView.getScrollBarThickness() + 6 : 0); if (steps.getWidth() != w || steps.getHeight() != h) steps.setSize(w, h); }
void MixView::showDetails() { // canal: o próprio; Central: a mix inteira ou o canal clicado na lista
    const auto n = hub ? chosen.lock() : processor.node; for (auto& r : rows) if (const bool on = hub && r->node == n; r->selected != on) { r->selected = on; r->repaint(); }
    back.setVisible(hub && n != nullptr); std::vector<xm::Step> v; const auto put = [](Label& l, const String& t) { l.setText(t, dontSendNotification); };
    const auto how = [&v](bool central) { v.push_back({"Faders em 0 dB", "", "Quem cuida do volume é o XMixing."}); v.push_back({"Toque o drop", "", central ? "Preciso de 20 segundos com som. Silêncio não conta." : "Com a Central aberta na Master."}); v.push_back({"Aperte MIXAR", "", "Tudo o que for feito aparece aqui, com o motivo."}); };
    if (n) {
        const auto s = n->getStats(); const auto p = n->getPlan(); v = xm::explain(n->type(), p, n->getTrims(), s, n->offsetDb, n->preset); const bool any = !v.empty(); if (!any) how(hub);
        curves.set(s.curve, s.after, -s.lossDb, p.valid && s.valid && s.hasAfter); put(detailTitle, hub ? (n->name().isEmpty() ? T8("(sem nome)") : n->name()) : any ? T8("O que foi feito") : T8("Como usar")); put(detailNote, T8("O que foi feito neste canal e por quê"));
    } else {
        const auto r = processor.result(); put(detailTitle, r.valid ? T8("O que foi feito na mix") : T8("Como usar")); put(detailNote, r.valid ? T8("Clique em um canal para ver só ele") : T8("Três passos")); curves.set(r.before, r.after, r.lufsBefore - r.lufsAfter, r.valid && r.hasCurves);
        if (!r.valid) how(true);
        else {
            std::array<int, xm::numTypes> count{}; int eq = 0, pumped = 0, sat = 0, comp = 0, cut = 0; StringArray silent;
            for (auto& row : rows) { const auto p = row->node->getTrims().apply(row->node->getPlan()); if (!p.valid) continue; if (!row->node->getStats().valid) { silent.add(row->node->name()); continue; } ++count[(size_t) row->node->type()]; bool any = false; for (float e : p.eqDb) any = any || std::abs(e) >= .2f; eq += any; pumped += p.duckDb > .05f; sat += p.sat > .005f; comp += p.comp > .005f; cut += p.hpHz >= 40; }
            const auto many = [](int k) { return std::to_string(k) + (k == 1 ? " canal" : " canais"); };
            if (count[xm::kick]) v.push_back({"Volumes acertados pelo kick", "", "Cada tipo de canal tem uma distância do kick."}); else v.push_back({"Nenhum kick reconhecido", "", "Usei outra referência. Confira a coluna Tipo."});
            if (cut) v.push_back({"Corte de grave", many(cut), "Deixa o grave só para o kick e o baixo."}); if (eq) v.push_back({"EQ", many(eq), "Limpa o que sobra e abre espaço entre os canais."}); if (sat) v.push_back({"Saturação", many(sat), "Dá corpo e harmônicos."}); if (comp) v.push_back({"Compressão", many(comp), "Segura os picos de cada canal."}); if (pumped) v.push_back({"Pump", many(pumped), "Abaixam na batida para o kick passar."});
            v.push_back({"Folga", xm::oneDec(r.peakDb) + " dBFS", "O volume fica baixo de propósito: quem sobe é o master."});
            if (!silent.isEmpty()) v.push_back({"Falta ouvir", many(silent.size()), ("Use + Outro trecho: " + silent.joinIntoString(", ")).toStdString()});
        }
    }
    if (const bool want = hub && (n || processor.result().valid); want != withCurves) { withCurves = want; curves.setVisible(want); resized(); }
    steps.set(std::move(v)); layoutSteps();
}
String MixView::help() const {
    for (auto& k : knobs) if (hub && k.slider.isMouseOverOrDragging(true)) return k.help; for (auto& k : strip) if (!hub && k.slider.isMouseOverOrDragging(true)) return k.help + (std::abs(k.slider.getValue()) > .04 ? T8(" Luzes brancas: você mexeu.") : String());
    if (mix.isMouseOver()) return T8("Ouve 20 segundos do que estiver tocando e mixa todos os canais com XMixing."); if (hub && add.isMouseOver()) return T8("Toque outra parte, como o break: mixa só os canais que ainda não soaram e mantém o resto.");
    if (hearBefore.isMouseOver() || hearAfter.isMouseOver()) return hub ? T8("Troca entre o som original e a mix enquanto toca. Não afeta o export.") : T8("Compara só este canal, sem e com EQ, saturação, compressão e punch, no mesmo volume. Não afeta o export.");
    if (hub && match.isMouseOver()) return T8("Compara antes e depois no mesmo volume, para ouvir só a diferença de som."); if (role.isMouseOver(true)) return T8("Canal: em cada pista ou grupo. Central: só um, na Master, antes do XMaster.");
    if (hub && style.isMouseOver(true)) return T8("Estilo: muda os volumes de cada tipo de canal, o pump e o timbre do kick e do baixo."); if (hub && meterCard.contains(getMouseXYRelative())) return T8("Medidores do que está tocando. Clique para zerar."); if (hub && tiles.contains(getMouseXYRelative())) return T8("O volume fica baixo de propósito: quem sobe é o master."); if (!hub && graph.isMouseOver()) return T8("Arraste um ponto para mudar o EQ. Duplo clique no ponto volta ao automático.");
    return T8("Passe o mouse sobre um controle para ver o que ele faz. Duplo clique volta ao ") + (hub ? T8("valor inicial.") : T8("automático."));
}
void MixView::refreshChannel() {
    auto& s = Session::get(); const auto& n = *processor.node; if (!name.isBeingEdited()) name.setText(n.name().isEmpty() ? T8("(sem nome, duplo clique)") : n.name(), dontSendNotification);
    showType(type, preset, n);
    const auto p = n.getTrims().apply(n.getPlan()); const float shown[]{p.hpHz / 500, p.sat, p.comp, p.punch, p.duckDb / 16, p.width / 2, (p.gainDb + n.offsetDb + 30) / 60}; // o arco mostra o valor que está valendo
    for (size_t i = 0; i < strip.size(); ++i) { auto& k = strip[i].slider; k.getProperties().set("shown", shown[i]); k.getProperties().set("touched", std::abs(k.getValue()) > .04); k.updateText(); k.repaint(); }
    const int st = s.stage; const bool central = s.hasHub(), done = n.getPlan().valid; mix.setEnabled(central && st != 2); for (auto* b : {&hearBefore, &hearAfter}) b->setEnabled(done); hearBefore.setToggleState(processor.listenClean, dontSendNotification); hearAfter.setToggleState(!processor.listenClean, dontSendNotification);
    mix.setButtonText(st == 1 ? "Ouvindo " + String(roundToInt(s.progress * 100)) + "%  (cancelar)" : st == 2 ? T8("Calculando...") : done ? T8("MIXAR DE NOVO") : T8("MIXAR"));
    status.setText(!central ? T8("Falta a Central: coloque outro XMixing na Master (Main).") : st == 1 ? T8("Toque o drop. Preciso de 20 segundos com som.") : done ? T8("Mix ativo. Compressão agora: ") + num(-processor.compReduction.load()) + " dB" : T8("Toque o drop e aperte MIXAR."), dontSendNotification);
}
void MixView::refreshHub() {
    auto& s = Session::get(); const auto ch = s.channels(); bool same = ch.size() == rows.size(); for (size_t i = 0; same && i < ch.size(); ++i) same = rows[i]->node == ch[i];
    if (!same) { rows.clear(); repaint(); for (auto& c : ch) { rows.push_back(std::make_unique<ChannelRow>(c)); rows.back()->onSelect = [this, w = std::weak_ptr<Node>(c)] { if (chosen.lock() == w.lock()) chosen.reset(); else chosen = w; showDetails(); }; list.addAndMakeVisible(*rows.back()); rows.back()->sendLookAndFeelChange(); } // recria a caixa de valor com a fonte do tema
        resized(); }
    for (auto& r : rows) r->refresh();
    const auto st = processor.stage(); const auto r = processor.result(); const bool ok = processor.isActiveHub(), listening = st == MixProcessor::Stage::listening;
    mix.setButtonText(listening ? "Ouvindo " + String(roundToInt(processor.captureProgress() * 100)) + "%  (cancelar)" : st == MixProcessor::Stage::solving ? T8("Calculando...") : r.valid ? T8("MIXAR DE NOVO") : T8("MIXAR"));
    mix.setEnabled(ok && st != MixProcessor::Stage::solving); add.setEnabled(ok && st == MixProcessor::Stage::idle && processor.canAdd()); for (auto* b : {&hearBefore, &hearAfter, &match}) b->setEnabled(ok && r.valid); hearBefore.setToggleState(s.original, dontSendNotification); hearAfter.setToggleState(!s.original, dontSendNotification); match.setToggleState(s.match, dontSendNotification);
    auto m = processor.message(); if (!ok) m = T8("Já existe outra Central neste projeto. Deixe só uma."); else if (listening) m = processor.isAdding() ? T8("Toque a parte em que os canais que faltam aparecem.") : T8("Toque o drop. Preciso de 20 segundos com som.");
    else if (m.isEmpty()) m = r.valid ? T8("Mix ativo.") : ch.empty() ? T8("Coloque o XMixing em cada canal ou grupo.") : T8("Faders em 0 dB, toque o drop e aperte MIXAR.");
    status.setText(m, dontSendNotification); repaint(meterCard); repaint(tiles);
}
void MixView::timerCallback() { if (hub != processor.isHub()) rebuild(); if (hub) refreshHub(); else refreshChannel(); showDetails(); helpLine.setText(help(), dontSendNotification); }
void MixView::mouseDown(const MouseEvent& e) { if (hub && meterCard.contains(e.getPosition())) processor.resetMeters = true; }
void MixView::resized() {
    constexpr int gap = 12, side = 352; auto r = getLocalBounds().reduced(38, 26); auto top = r.removeFromTop(38); top.removeFromRight(8); role.setBounds(top.removeFromRight(112).reduced(0, 4)); top.removeFromRight(8);
    if (hub) style.setBounds(top.removeFromRight(176).reduced(0, 4)); else { preset.setBounds(top.removeFromRight(180).reduced(0, 4)); top.removeFromRight(8); type.setBounds(top.removeFromRight(170).reduced(0, 4)); }
    top.removeFromRight(8); name.setBounds(top.withTrimmedLeft(166)); r.removeFromTop(gap);
    // Rodapé: visor de mensagens, escuta e, no fim do fluxo, o botão principal.
    auto bar = r.removeFromBottom(58); r.removeFromBottom(gap); mix.setBounds(bar.removeFromRight(side)); bar.removeFromRight(gap); auto keys = bar.removeFromRight(hub ? 486 : 192).reduced(0, 7); if (hub) { add.setBounds(keys.removeFromRight(142)); keys.removeFromRight(6); match.setBounds(keys.removeFromRight(142)); keys.removeFromRight(6); } hearAfter.setBounds(keys.removeFromRight(94)); keys.removeFromRight(2); hearBefore.setBounds(keys.removeFromRight(94)); bar.removeFromRight(gap); lcd = bar; { auto q = bar.reduced(14, 8); status.setBounds(q.removeFromTop(22)); helpLine.setBounds(q); }
    if (hub) { tiles = r.removeFromTop(92); r.removeFromTop(gap); } else tiles = {};
    auto row = r.removeFromBottom(186); r.removeFromBottom(gap); if (hub) { meterCard = row.removeFromRight(side); row.removeFromRight(gap); } else meterCard = {};
    const std::vector<int> sizes = hub ? std::vector<int>{4, 2} : std::vector<int>{1, 3, 2, 1}; const int total = hub ? 6 : 7, cell = (row.getWidth() - ((int) sizes.size() - 1) * gap) / total; size_t n = 0; groups.clear();
    for (int size : sizes) { const bool last = n + (size_t) size == (size_t) total; auto c = last ? row : row.removeFromLeft(cell * size); row.removeFromLeft(gap); const int each = c.getWidth() / size; groups.push_back(c); c.removeFromTop(9); for (int i = 0; i < size; ++i) { auto q = c.removeFromLeft(each).reduced(3, 0); auto& k = hub ? knobs[n] : strip[n]; ++n; k.label.setBounds(q.removeFromTop(19)); k.slider.setBounds(q.removeFromTop(129)); k.about.setBounds(q.removeFromTop(20)); } }
    detailCard = r.removeFromRight(side); r.removeFromRight(gap); auto d = detailCard.reduced(14, 10); auto head = d.removeFromTop(26); if (hub) { back.setBounds(head.removeFromRight(88)); d.removeFromTop(1); } detailTitle.setBounds(head); if (hub) { detailNote.setBounds(d.removeFromTop(17)); d.removeFromTop(7); if (withCurves) curves.setBounds(d.removeFromTop(150)); } d.removeFromTop(6); stepView.setBounds(d); layoutSteps();
    if (!hub) { graphCard = r; graph.setBounds(r.reduced(8)); return; }
    tableCard = r; auto t = r.reduced(8, 8); headArea = t.removeFromTop(24); view.setBounds(t); const int h = ChannelRow::height * (int) rows.size(), width = view.getWidth() - 12; list.setSize(width, jmax(1, h)); for (size_t i = 0; i < rows.size(); ++i) rows[i]->setBounds(0, ChannelRow::height * (int) i, width, ChannelRow::height);
}
void MixView::paintTable(Graphics& g) {
    card(g, tableCard);
    if (rows.empty()) {
        auto a = tableCard.reduced(24, 22); text(g, T8("Faltam os canais"), a.removeFromTop(30), 18, col::ink, true); a.removeFromTop(8);
        for (auto* t : {"Deixe este XMixing aqui na Master.", "Coloque outro XMixing como último efeito em cada pista: kick, baixo, lead, hats, pad...", "As pistas aparecem nesta lista sozinhas."}) { auto l = a.removeFromTop(34); led(g, l.removeFromLeft(14).toFloat().getCentre(), 3, true); l.removeFromLeft(12); text(g, T8(t), l, 14, col::ink2); }
        return;
    }
    const auto c = ChannelRow::columns(headArea.withWidth(list.getWidth())); const auto put = [&g](const char* t, Rectangle<int> r, Justification j = Justification::centredLeft) { text(g, T8(t), r, 11.5f, col::ink3, true, j); };
    put("Canal", c.name); put("Tipo", c.type); put("Preset", c.preset); put("Volume dB", c.gain.withTrimmedLeft(-10), Justification::centredRight); put("Ajuste dB", c.offset, Justification::centredRight); put("Nível", c.meter);
    auto l = c.lamps; for (auto* t : {"EQ", "Satur.", "Comp.", "Punch", "Pump"}) put(t, l.removeFromLeft(ChannelRow::lampWidth), Justification::centred);
}
void MixView::paintTiles(Graphics& g) { // os números que importam, em destaque
    const auto r = processor.result(); int heard = 0; for (auto& row : rows) heard += row->node->getStats().valid; const int all = (int) rows.size(); const bool ok = r.valid && r.lufsAfter > -99, peak = ok && r.peakBefore > -99; const String none("--");
    struct Tile { const char *name, *unit; String big, small; }; const std::array<Tile, 4> t{{{"Volume da mix", "LUFS", ok ? num(r.lufsAfter) : none, ok ? "antes " + num(r.lufsBefore) : String()}, {"Pico da soma", "dBFS", ok ? num(r.peakDb) : none, peak ? "antes " + num(r.peakBefore, 1, true) : String()}, {"Dinâmica", "dB", ok ? num(r.peakDb - r.lufsAfter) : none, peak ? "antes " + num(r.peakBefore - r.lufsBefore) : String()}, {"Canais mixados", "", r.valid ? String(heard) + "/" + String(all) : none, r.valid && heard < all ? "faltam " + String(all - heard) : String()}}};
    auto row = tiles; constexpr int gap = 12; const int w = (row.getWidth() - 3 * gap) / 4;
    for (size_t i = 0; i < t.size(); ++i) { auto c = i == 3 ? row : row.removeFromLeft(w); row.removeFromLeft(gap); inlay(g, c.toFloat(), 5); screen(g, c); auto q = c.reduced(16, 10); text(g, T8(t[i].name), q.removeFromTop(16), 12, col::ink3, true); q.removeFromTop(4); digit(g, t[i].small, q.withTrimmedBottom(13), 13, col::ink3, Justification::bottomRight); digit(g, t[i].big, q, 42, col::ink, Justification::centredLeft); const float at = GlyphArrangement::getStringWidth(digits(42), t[i].big); text(g, t[i].unit, q.withTrimmedLeft((int) at + 9).withTrimmedBottom(13), 13, col::ink3, true, Justification::bottomLeft); }
}
void MixView::paintMeters(Graphics& g) {
    card(g, meterCard, "Tocando agora"); auto r = meterCard.reduced(16, 0).withTrimmedTop(36).withTrimmedBottom(10); auto& m = processor.meters; const int h = r.getHeight() / 3;
    for (auto& [n, v] : std::initializer_list<std::pair<const char*, float>>{{"LUFS 3 s", m.shortTerm}, {"LUFS integrado", m.integrated}, {"Pico real, dBTP", m.truePeak}}) { auto l = r.removeFromTop(h); auto up = l.removeFromTop(25); digit(g, num(v), up.removeFromRight(110), 21, v > 0 ? col::clip : col::ink); text(g, n, up, 12, col::ink2); ledBar(g, l.withHeight(9).toFloat(), 48, (v + 48) / 48, v > 0); }
}
void MixView::paint(Graphics& g) {
    g.drawImageAt(plate, 0, 0); plateEdge(g, getLocalBounds());
    { const float x = 42, y = 31; const float k[]{16, 7, 12, 4}; for (int i = 0; i < 4; ++i) { const float px = x + (float) i * 9; g.setColour(Colours::black.withAlpha(.8f)); g.fillRoundedRectangle(px + 1.5f, y, 3, 26, 1.5f); g.setColour(i == 1 ? col::after : col::ink2); g.fillRoundedRectangle(px - 1, y + k[i], 8, 6, 1.5f); } } // faders
    engraved(g, "XMixing", {88, 26, 110, 38}, 23, col::ink); card(g, detailCard); for (auto& c : groups) card(g, c); inlay(g, lcd.toFloat(), 5); screen(g, lcd);
    if (!hub) { card(g, graphCard); return; }
    engraved(g, T8("mixagem automática"), {194, 27, 300, 38}, 13, Colour(0xffe3d6c4)); paintTable(g); paintTiles(g); paintMeters(g);
}

MixEditor::MixEditor(MixProcessor& p) : AudioProcessorEditor(p), view(p), processor(p) { addAndMakeVisible(view); setConstrainer(&limits); setResizable(true, true); view.onNewSize = [this] { fit(); }; fit(); }
void MixEditor::fit() {
    const float scale = processor.uiScale; const int w = view.getWidth(), h = view.getHeight(); fitting = true; limits.setFixedAspectRatio((double) w / h); limits.setSizeLimits(roundToInt(w * .6), roundToInt(h * .6), roundToInt(w * 1.6), roundToInt(h * 1.6)); setSize(roundToInt((float) w * scale), roundToInt((float) h * scale)); fitting = false; resized();
}
void MixEditor::resized() { if (fitting) return; const float s = (float) getWidth() / (float) view.getWidth(); view.setTransform(AffineTransform::scale(s)); processor.uiScale = jlimit(.6f, 1.6f, s); }
