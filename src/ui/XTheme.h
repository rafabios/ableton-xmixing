#pragma once
// Visual comum dos plugins Vemcompy: um aparelho artesanal. Caixa de madeira rústica, painéis de metal escuro, visores de vidro, knobs de alumínio com anel de LEDs.
// Um acento só: o verde do LED (col::after). O resto é cinza. A única exceção é a luz vermelha de "estourou" (col::clip).
#include <juce_gui_basics/juce_gui_basics.h>
#include <XUiData.h>
#include <map>
#define T8(x) juce::String::fromUTF8(x)
namespace xui {
using juce::Colour;
namespace Colours = juce::Colours;
namespace col {
const Colour bgTop{0xff34373c}, bgBottom{0xff1f2125}, card{0xff232529}, cardLine{0xff43474e}, raised{0xff2e3136}, grid{0xff1d2522}, screen{0xff0a0d0c};
const Colour ink{0xfff1f3f2}, ink2{0xffb4b9be}, ink3{0xff8b9197};               // texto: principal, secundário, apoio
const Colour before{0xff8a9391}, after{0xff35e39b}, process{0xffe9eeec};        // gráficos: antes, depois, processamento
const Colour action{0xff128a5c}, warning{0xffd5dad8}, clip{0xffff5148};         // botão principal, avisos, estourou
}
// Fontes dentro do plugin, para a tela ser igual em qualquer computador. Barlow no texto e JetBrains Mono nos números.
struct Fonts {
    juce::Typeface::Ptr text = load(xuidata::Barlow_500Medium_ttf, xuidata::Barlow_500Medium_ttfSize), bold = load(xuidata::Barlow_600SemiBold_ttf, xuidata::Barlow_600SemiBold_ttfSize), digits = load(xuidata::JetBrainsMono_600SemiBold_ttf, xuidata::JetBrainsMono_600SemiBold_ttfSize);
    static juce::Typeface::Ptr load(const char* d, int n) { return juce::Typeface::createSystemTypefaceFor(d, (size_t) n); }
};
inline juce::Font font(float h, bool bold = false) { juce::SharedResourcePointer<Fonts> f; return juce::Font(juce::FontOptions(bold ? f->bold : f->text).withHeight(h * 1.12f)); }
inline juce::Font digits(float h) { juce::SharedResourcePointer<Fonts> f; return juce::Font(juce::FontOptions(f->digits).withHeight(h)); } // todos os algarismos com a mesma largura
// Número em português, com vírgula. "sign" força o + nos positivos.
inline juce::String num(float v, int places = 1, bool sign = false) {
    if (v < -70) return "--";
    if (std::abs(v) < .5f * std::pow(10.0f, (float) -places)) v = 0;
    return (sign && v > 0 ? "+" : "") + (places > 0 ? juce::String(v, places) : juce::String(juce::roundToInt(v))).replaceCharacter('.', ',').replace("-", T8("−"));
}
// Lista em português: "grave, médio e agudo".
inline juce::String list(juce::StringArray a) { if (a.size() < 2) return a.joinIntoString({}); const auto last = a[a.size() - 1]; a.remove(a.size() - 1); return a.joinIntoString(", ") + " e " + last; }

// ---- Peças do aparelho ----
inline void screw(juce::Graphics& g, juce::Point<float> c, float angle, float r = 6) {
    const auto b = juce::Rectangle<float>(r * 2, r * 2).withCentre(c); g.setColour(juce::Colours::black.withAlpha(.55f)); g.fillEllipse(b.expanded(1.5f).translated(0, .6f));
    g.setGradientFill({Colour(0xff8d9197), b.getX(), b.getY(), Colour(0xff4a4d52), b.getRight(), b.getBottom(), false}); g.fillEllipse(b);
    juce::Path p; p.addRectangle(-r * .72f, -1.0f, r * 1.44f, 2.0f); p.addRectangle(-1.0f, -r * .72f, 2.0f, r * 1.44f); g.setColour(Colour(0xff1c1e21)); g.fillPath(p, juce::AffineTransform::rotation(angle).translated(c));
}
// Ruído suave de 0 a 1.
inline float noise(float x, float y, juce::uint32 seed) {
    const int ix = (int) std::floor(x), iy = (int) std::floor(y); const float fx = x - (float) ix, fy = y - (float) iy, u = fx * fx * (3 - 2 * fx), v = fy * fy * (3 - 2 * fy);
    const auto h = [seed](int a, int b) { auto n = (juce::uint32) a * 374761393u + (juce::uint32) b * 668265263u + seed * 2246822519u; n = (n ^ (n >> 13)) * 1274126177u; return (float) ((n ^ (n >> 16)) & 0xffff) / 65535.0f; };
    const float a = h(ix, iy), b = h(ix + 1, iy), c = h(ix, iy + 1), d = h(ix + 1, iy + 1); return a + (b - a) * u + (c - a + (a - b - c + d) * u) * v;
}
// Tábuas de madeira rústica: veios, poros, nós e emendas, com verniz fosco escuro.
inline juce::Image woodPlanks(int w, int h) {
    juce::Image im(juce::Image::RGB, w, h, false); juce::Image::BitmapData px(im, juce::Image::BitmapData::writeOnly); const int boards = juce::jmax(2, h / 150); const float bh = (float) h / (float) boards;
    struct Knot { float x, y, r; }; juce::Random rnd(21); std::vector<std::vector<Knot>> knots((size_t) boards); for (auto& k : knots) for (int i = 0; i < 1 + w / 700; ++i) k.push_back({rnd.nextFloat() * (float) w, (.2f + .6f * rnd.nextFloat()) * bh, 7 + 9 * rnd.nextFloat()});
    for (int y = 0; y < h; ++y) {
        const int b = juce::jmin(boards - 1, (int) ((float) y / bh)); const float ly = (float) y - (float) b * bh; const auto seed = (juce::uint32) (b * 17 + 3); const float tone = .86f + .28f * noise((float) b * 3.7f, .5f, 9); auto* line = px.getLinePointer(y);
        for (int x = 0; x < w; ++x) {
            const float fx = (float) x; float bend = 26 * noise(fx * .0035f, ly * .012f, seed) + 5 * noise(fx * .013f, ly * .05f, seed + 1), dark = 0;
            for (auto& k : knots[(size_t) b]) { const float dx = (fx - k.x) * .42f, dy = ly - k.y, d = std::sqrt(dx * dx + dy * dy); bend += (dy < 0 ? -1.0f : 1.0f) * k.r * 1.5f * std::exp(-d / (k.r * 1.5f)); dark = juce::jmax(dark, std::exp(-d * d / (k.r * k.r * .3f))); }
            const float rings = .5f + .5f * std::sin((ly + bend) * (.3f + .22f * noise(fx * .0015f, ly * .04f, seed + 5))), fine = noise(fx * .02f, (ly + bend) * 1.3f, seed + 2), fibre = noise(fx * .045f, (float) y * 1.9f, seed + 3), pore = noise(fx * .07f, (float) y * .95f, seed + 4);
            float v = .30f + .17f * rings * rings + .24f * fine + .18f * fibre; if (pore > .80f) v -= (pore - .80f) * 1.1f; v *= tone * (1 - .72f * dark);
            const float edge = juce::jmin(ly, bh - ly); v *= edge < 1.3f ? .22f : edge < 4 ? .72f + .07f * edge : 1.0f; if (ly >= 1.3f && ly < 2.6f) v *= 1.25f;
            v *= 1 - .16f * (float) y / (float) h; const auto to = [](float q) { return (juce::uint8) juce::jlimit(0, 255, (int) q); };
            auto* q = reinterpret_cast<juce::PixelRGB*>(line + x * px.pixelStride); q->setARGB(255, to(v * 178 + 6), to(v * 116 + 4), to(v * 72 + 3)); // nogueira
        }
    }
    return im;
}
struct Plates { std::map<std::pair<int, int>, juce::Image> made; const juce::Image& get(int w, int h) { auto& im = made[{w, h}]; if (im.isNull()) im = woodPlanks(w, h); return im; } }; // uma imagem por tamanho, dividida entre as janelas abertas
inline void plateEdge(juce::Graphics& g, juce::Rectangle<int> r) {
    g.setColour(juce::Colours::white.withAlpha(.14f)); g.fillRect(r.withHeight(1)); g.setColour(juce::Colours::black.withAlpha(.6f)); g.fillRect(r.withTop(r.getBottom() - 2));
    const auto in = r.toFloat().reduced(16, 14); screw(g, in.getTopLeft(), .5f, 7); screw(g, in.getTopRight(), 1.1f, 7); screw(g, in.getBottomLeft(), .2f, 7); screw(g, in.getBottomRight(), .8f, 7);
}
// Texto gravado na chapa.
inline void engraved(juce::Graphics& g, const juce::String& t, juce::Rectangle<int> r, float size, Colour c, juce::Justification j = juce::Justification::centredLeft) { g.setFont(font(size, true)); g.setColour(juce::Colours::black.withAlpha(.7f)); g.drawText(t, r.translated(0, -1), j); g.setColour(c); g.drawText(t, r, j); }
// Encaixe na madeira: borda escura em volta e um fio de luz embaixo.
inline void inlay(juce::Graphics& g, juce::Rectangle<float> f, float radius) { for (int i = 3; i > 0; --i) { g.setColour(juce::Colours::black.withAlpha(.2f)); g.fillRoundedRectangle(f.expanded((float) i), radius + (float) i); } g.setColour(juce::Colours::white.withAlpha(.13f)); g.drawRoundedRectangle(f.expanded(2.5f).translated(0, 1), radius + 2, 1); }
// Painel rebaixado: a mesma borda e o mesmo raio em toda seção.
inline void card(juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title = {}) {
    const auto f = r.toFloat(); inlay(g, f, 8); g.setGradientFill({Colour(0xff1b1d20), 0, f.getY(), Colour(0xff25282c), 0, f.getBottom(), false}); g.fillRoundedRectangle(f, 8);
    g.setGradientFill({juce::Colours::black.withAlpha(.45f), 0, f.getY(), juce::Colours::transparentBlack, 0, f.getY() + 9, false}); g.fillRoundedRectangle(f.withHeight(24), 8); g.setColour(juce::Colours::black.withAlpha(.75f)); g.drawRoundedRectangle(f.reduced(.5f), 8, 1);
    if (title.isNotEmpty()) engraved(g, title, r.reduced(16, 0).withHeight(36), 12, col::ink2);
}
// Visor de vidro: fundo quase preto, moldura e reflexo.
inline void screen(juce::Graphics& g, juce::Rectangle<int> r, float radius = 5) {
    const auto f = r.toFloat(); g.setColour(juce::Colours::white.withAlpha(.13f)); g.drawRoundedRectangle(f.reduced(.5f).translated(0, 1), radius, 1); g.setGradientFill({Colour(0xff050706), 0, f.getY(), Colour(0xff0f1412), 0, f.getBottom(), false}); g.fillRoundedRectangle(f, radius);
    { juce::Graphics::ScopedSaveState s(g); juce::Path clip; clip.addRoundedRectangle(f.reduced(1), radius); g.reduceClipRegion(clip); juce::Path shine; shine.startNewSubPath(f.getX(), f.getY()); shine.lineTo(f.getX() + f.getWidth() * .55f, f.getY()); shine.lineTo(f.getX() + f.getWidth() * .55f - f.getHeight() * .6f, f.getBottom()); shine.lineTo(f.getX(), f.getBottom()); shine.closeSubPath(); g.setGradientFill({juce::Colours::white.withAlpha(.035f), 0, f.getY(), juce::Colours::white.withAlpha(.008f), 0, f.getBottom(), false}); g.fillPath(shine); }
    g.setColour(juce::Colours::black); g.drawRoundedRectangle(f.reduced(.5f), radius, 1.2f);
}
// Luz redonda, com brilho quando acesa.
inline void led(juce::Graphics& g, juce::Point<float> c, float r, bool on, Colour colour = col::after) {
    if (on) { g.setGradientFill({colour.withAlpha(.5f), c.x, c.y, colour.withAlpha(0.0f), c.x + r * 3, c.y, true}); g.fillEllipse(juce::Rectangle<float>(r * 6, r * 6).withCentre(c)); }
    const auto b = juce::Rectangle<float>(r * 2, r * 2).withCentre(c); g.setColour(juce::Colours::black.withAlpha(.8f)); g.fillEllipse(b.expanded(1)); g.setColour(on ? colour : Colour(0xff2b3230)); g.fillEllipse(b); g.setColour(juce::Colours::white.withAlpha(on ? .55f : .1f)); g.fillEllipse(b.reduced(r * .55f).translated(-r * .2f, -r * .25f));
}
// Barra de segmentos. value de 0 a 1; over acende o último segmento em vermelho.
inline void ledBar(juce::Graphics& g, juce::Rectangle<float> r, int n, float value, bool over = false) {
    const float w = r.getWidth() / (float) n; const int lit = juce::roundToInt(juce::jlimit(0.0f, 1.0f, value) * (float) n);
    for (int i = 0; i < n; ++i) { const bool on = i < lit; const auto s = juce::Rectangle<float>(r.getX() + w * (float) i, r.getY(), w - 1.5f, r.getHeight()); g.setColour(over && i == n - 1 ? col::clip : on ? col::after.withMultipliedBrightness(.72f + .28f * (float) i / (float) n) : Colour(0xff1b2421)); g.fillRoundedRectangle(s, 1); }
}
// Legenda: marca colorida e texto em cor de texto. Devolve a largura usada.
inline int legend(juce::Graphics& g, int x, int y, Colour c, const juce::String& t, bool dashed = false) {
    g.setColour(c); if (dashed) { const float d[]{4, 3}; g.drawDashedLine({(float) x, (float) y + 8, (float) x + 16, (float) y + 8}, d, 2, 1.5f); } else g.fillRoundedRectangle((float) x, (float) y + 6.5f, 16, 3, 1.5f);
    g.setFont(font(12)); g.setColour(col::ink2); const int w = (int) std::ceil(juce::GlyphArrangement::getStringWidth(g.getCurrentFont(), t)) + 4; g.drawText(t, x + 21, y, w, 16, juce::Justification::centredLeft); return w + 37;
}
// Tampa do knob: borda serrilhada e topo de alumínio torneado. A luz não gira com ele, então uma imagem por tamanho basta.
inline juce::Image knobCap(int d) {
    const int px = d * 2; juce::Image im(juce::Image::ARGB, px, px, true); juce::Graphics g(im); const float R = (float) px / 2, cx = R, cy = R; const auto full = juce::Rectangle<float>(0, 0, (float) px, (float) px);
    const auto body = full.reduced(R * .13f).translated(0, -R * .05f); const float r = body.getWidth() / 2; const juce::Point<float> c = body.getCentre();
    for (int i = 0; i < 10; ++i) { g.setColour(juce::Colours::black.withAlpha(.085f)); g.fillEllipse(body.expanded((float) i * R * .012f).translated(0, R * .1f)); } // sombra
    juce::Path teeth; for (int i = 0; i <= 288; ++i) { const float a = juce::MathConstants<float>::twoPi * (float) i / 288, q = r * (i % 4 < 2 ? 1.0f : .955f); const auto p = c.getPointOnCircumference(q, a); if (i) teeth.lineTo(p); else teeth.startNewSubPath(p); } teeth.closeSubPath();
    g.setGradientFill({Colour(0xff5b6066), c.x - r * .5f, c.y - r, Colour(0xff0d0e10), c.x + r * .4f, c.y + r, false}); g.fillPath(teeth); g.setColour(juce::Colours::black.withAlpha(.6f)); g.strokePath(teeth, juce::PathStrokeType(1.2f));
    const float t = r * .8f; g.setColour(juce::Colours::black.withAlpha(.65f)); g.fillEllipse(juce::Rectangle<float>(t * 2 + 5, t * 2 + 5).withCentre(c));
    const int n = 180; for (int i = 0; i < n; ++i) { // reflexo em leque do metal torneado
        const float a = juce::MathConstants<float>::twoPi * (float) i / (float) n, s = std::pow(std::abs(std::cos(a + .55f)), 5.0f), s2 = std::pow(std::abs(std::cos(a - .85f)), 12.0f); const float v = .27f + .36f * s + .12f * s2 + .05f * std::cos(a); juce::Path p; p.addPieSegment(juce::Rectangle<float>(t * 2, t * 2).withCentre(c), a, a + juce::MathConstants<float>::twoPi / (float) n * 1.6f, 0); g.setColour(Colour::fromFloatRGBA(v * .97f, v * .99f, v * 1.02f, 1)); g.fillPath(p); }
    for (float q = t * .12f; q < t; q += 3.2f) { g.setColour((((int) (q * 7)) % 2 ? juce::Colours::white : juce::Colours::black).withAlpha(.045f)); g.drawEllipse(juce::Rectangle<float>(q * 2, q * 2).withCentre(c), 1.2f); }
    g.setGradientFill({juce::Colours::white.withAlpha(.6f), c.x, c.y - t, juce::Colours::black.withAlpha(.5f), c.x, c.y + t, false}); g.drawEllipse(juce::Rectangle<float>(t * 2 - 2, t * 2 - 2).withCentre(c), 2.4f); juce::ignoreUnused(cx, cy); return im;
}
class LookAndFeel : public juce::LookAndFeel_V4 {
public:
    LookAndFeel() {
        setColour(juce::ComboBox::backgroundColourId, col::screen); setColour(juce::ComboBox::outlineColourId, col::cardLine); setColour(juce::ComboBox::textColourId, col::ink); setColour(juce::ComboBox::arrowColourId, col::ink2);
        setColour(juce::PopupMenu::backgroundColourId, Colour(0xff17191c)); setColour(juce::PopupMenu::textColourId, col::ink); setColour(juce::PopupMenu::highlightedBackgroundColourId, col::action); setColour(juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour(juce::TextButton::buttonColourId, col::raised); setColour(juce::TextButton::buttonOnColourId, col::raised); setColour(juce::TextButton::textColourOffId, col::ink2); setColour(juce::TextButton::textColourOnId, col::ink);
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack); setColour(juce::Slider::textBoxTextColourId, col::ink); setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour(juce::Label::textColourId, col::ink2); setColour(juce::TooltipWindow::backgroundColourId, Colour(0xff17191c)); setColour(juce::TooltipWindow::textColourId, col::ink);
        setColour(juce::TextEditor::backgroundColourId, col::screen); setColour(juce::TextEditor::textColourId, col::ink); setColour(juce::TextEditor::highlightColourId, col::action);
    }
    juce::Font getPopupMenuFont() override { return font(14); }
    void drawPopupMenuSectionHeader(juce::Graphics& g, const juce::Rectangle<int>& r, const juce::String& t) override { g.setFont(font(12, true)); g.setColour(col::after); g.drawFittedText(t, r.reduced(12, 0).withTrimmedBottom(3), juce::Justification::bottomLeft, 1); }
    // Knob com anel de LEDs. Propriedades: "shown" (0 a 1, valor que está valendo) e "touched" (anel branco: o usuário mexeu).
    void drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override {
        auto& props = s.getProperties(); if (props.contains("shown")) pos = juce::jlimit(0.0f, 1.0f, (float) props["shown"]); const bool touched = props.getWithDefault("touched", false);
        auto r = juce::Rectangle<int>(x, y, w, h).toFloat(); const float d = juce::jmin(r.getWidth(), r.getHeight()) - 2; r = r.withSizeKeepingCentre(d, d); const auto c = r.getCentre(); const float a = a0 + pos * (a1 - a0), ring = d / 2 - 4; const Colour lamp = touched ? Colours::white : col::after;
        constexpr int leds = 25; for (int i = 0; i < leds; ++i) { const float at = (float) i / (leds - 1); led(g, c.getPointOnCircumference(ring, a0 + at * (a1 - a0)), 1.9f, s.isEnabled() && at <= pos + .001f && (pos > .004f), lamp); }
        const int cap = juce::roundToInt(d - 19); auto& im = caps[cap]; if (im.isNull()) im = knobCap(cap); const auto k = juce::Rectangle<float>((float) cap, (float) cap).withCentre(c); g.setImageResamplingQuality(juce::Graphics::highResamplingQuality); g.setOpacity(1); g.drawImage(im, k);
        const auto top = c.translated(0, -(float) cap * .025f); const float t = (float) cap / 2 * .87f; juce::Path p; p.addRoundedRectangle(-1.7f, -t * .93f, 3.4f, t * .5f, 1.5f); const auto turn = juce::AffineTransform::rotation(a).translated(top); g.setColour(Colours::black.withAlpha(.7f)); g.strokePath(p, juce::PathStrokeType(2), turn); g.setColour(lamp); g.fillPath(p, turn);
        if (s.isMouseOverOrDragging() || s.hasKeyboardFocus(true)) { g.setColour(Colours::white.withAlpha(.07f)); g.fillEllipse(juce::Rectangle<float>(t * 2, t * 2).withCentre(top)); }
    }
    void drawLinearSlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider& s) override { // fader deitado
        const float cy = (float) y + (float) h / 2; const auto slot = juce::Rectangle<float>((float) x, cy - 2, (float) w, 4); g.setColour(Colours::white.withAlpha(.1f)); g.fillRoundedRectangle(slot.translated(0, 1), 2); g.setColour(Colours::black); g.fillRoundedRectangle(slot, 2); g.setColour(col::ink3.withAlpha(.6f)); g.fillRect((float) x + (float) w / 2 - .5f, cy - 8, 1.0f, 4.0f);
        if (std::abs(s.getValue()) > .04) { const float mid = (float) x + (float) w / 2; g.setColour(col::after); g.fillRect(juce::Rectangle<float>(juce::jmin(mid, pos), cy - 1, std::abs(pos - mid), 2)); }
        const auto k = juce::Rectangle<float>(12, 18).withCentre({pos, cy}); g.setColour(Colours::black.withAlpha(.5f)); g.fillRoundedRectangle(k.translated(0, 1.5f).expanded(.6f), 2.5f); g.setGradientFill({Colour(0xff989da3), k.getX(), 0, Colour(0xff45494e), k.getRight(), 0, false}); g.fillRoundedRectangle(k, 2.5f); g.setColour(Colour(0xff101214)); g.fillRect(k.getCentreX() - .8f, k.getY() + 2, 1.6f, k.getHeight() - 4);
    }
    int getSliderThumbRadius(juce::Slider& s) override { return s.isRotary() ? LookAndFeel_V4::getSliderThumbRadius(s) : 7; }
    juce::Label* createSliderTextBox(juce::Slider& s) override { auto* l = LookAndFeel_V4::createSliderTextBox(s); l->setFont(digits(s.isRotary() ? 14.5f : 13.0f)); l->getProperties().set("screen", s.isRotary()); l->setJustificationType(s.isRotary() ? juce::Justification::centred : juce::Justification::centredRight); for (auto id : {juce::Label::outlineColourId, juce::Label::backgroundColourId}) l->setColour(id, Colours::transparentBlack); l->setColour(juce::Label::textColourId, col::ink); return l; }
    void drawLabel(juce::Graphics& g, juce::Label& l) override { if ((bool) l.getProperties().getWithDefault("screen", false)) screen(g, l.getLocalBounds().withTrimmedBottom(1), 3); LookAndFeel_V4::drawLabel(g, l); }
    // Botão de borracha. Com "lamp", tem uma luz que acende quando ligado; com "main", é o botão principal, retroiluminado.
    void drawButtonBackground(juce::Graphics& g, juce::Button& b, const Colour&, bool hover, bool down) override {
        const bool main = b.getProperties().getWithDefault("main", false), lamp = b.getProperties().getWithDefault("lamp", false), on = b.getToggleState(), press = down || (lamp && on), live = b.isEnabled(); auto r = b.getLocalBounds().toFloat().reduced(2, 1).withTrimmedBottom(3); const float q = main ? 8.0f : 6.0f;
        g.setColour(Colours::black.withAlpha(.7f)); g.fillRoundedRectangle(r.expanded(1.5f).withTrimmedBottom(-2), q + 1); if (press) r = r.translated(0, 1.5f);
        if (main && live) { for (int i = 4; i > 0; --i) { g.setColour(col::after.withAlpha(hover ? .07f : .045f)); g.fillRoundedRectangle(r.expanded((float) i * 1.6f), q + (float) i * 1.6f); } }
        Colour hi = main && live ? Colour(0xff21b67c) : press ? Colour(0xff2b2e32) : Colour(0xff4b4f55), lo = main && live ? Colour(0xff0c6b47) : press ? Colour(0xff33363b) : Colour(0xff2a2d31); if (hover && live) { hi = hi.brighter(.12f); lo = lo.brighter(.12f); } if (!live) { hi = Colour(0xff303338); lo = Colour(0xff272a2e); }
        g.setGradientFill({hi, 0, r.getY(), lo, 0, r.getBottom(), false}); g.fillRoundedRectangle(r, q); g.setColour(Colours::white.withAlpha(live ? .22f : .07f)); g.fillRect(r.reduced(q, 0).withHeight(1)); if (b.hasKeyboardFocus(true)) { g.setColour(Colours::white.withAlpha(.35f)); g.drawRoundedRectangle(r, q, 1); }
        if (lamp) led(g, {r.getX() + 13, r.getCentreY()}, 3, on && live);
    }
    void drawButtonText(juce::Graphics& g, juce::TextButton& b, bool, bool down) override {
        const bool main = b.getProperties().getWithDefault("main", false), lamp = b.getProperties().getWithDefault("lamp", false), on = b.getToggleState(); auto r = b.getLocalBounds().withTrimmedBottom(3).translated(0, down || (lamp && on) ? 1 : 0); if (lamp) r = r.withTrimmedLeft(22).withTrimmedRight(6); else r = r.reduced(6, 0);
        g.setFont(getTextButtonFont(b, b.getHeight())); const auto t = b.getButtonText(); g.setColour(Colours::black.withAlpha(.5f)); g.drawFittedText(t, r.translated(0, main ? 1 : -1), juce::Justification::centred, 1, .8f); g.setColour(!b.isEnabled() ? col::ink3.withAlpha(.55f) : main ? Colours::white : on ? col::ink : col::ink2); g.drawFittedText(t, r, juce::Justification::centred, 1, .8f);
    }
    juce::Font getTextButtonFont(juce::TextButton&, int h) override { return font(h > 46 ? 17.0f : 13.0f, true); }
    juce::Font getComboBoxFont(juce::ComboBox&) override { return font(13, true); }
    void drawComboBox(juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& b) override {
        screen(g, {0, 0, w, h - 1}, 4); if (b.hasKeyboardFocus(true) || b.isMouseOver(true)) { g.setColour(Colours::white.withAlpha(.2f)); g.drawRoundedRectangle(juce::Rectangle<int>(w, h - 1).toFloat().reduced(1), 4, 1); }
        juce::Path p; const float x = (float) w - 14, y = (float) h / 2 - 2; p.addTriangle(x - 4, y, x + 4, y, x, y + 5); g.setColour(b.isEnabled() ? col::ink2 : col::ink3.withAlpha(.3f)); g.fillPath(p);
    }
    void positionComboBoxText(juce::ComboBox& b, juce::Label& l) override { l.setBounds(6, 0, b.getWidth() - 28, b.getHeight() - 1); l.setFont(getComboBoxFont(b)); }
    void drawScrollbar(juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical, int start, int size, bool over, bool down) override {
        const auto r = juce::Rectangle<int>(x, y, w, h).toFloat(); g.setColour(Colours::black.withAlpha(.5f)); g.fillRoundedRectangle(r, 3); if (size <= 0) return; const auto t = (vertical ? r.withY((float) start).withHeight((float) size) : r.withX((float) start).withWidth((float) size)).reduced(1); g.setColour(over || down ? Colour(0xff7b8086) : Colour(0xff565a60)); g.fillRoundedRectangle(t, 2.5f);
    }
private:
    std::map<int, juce::Image> caps; juce::SharedResourcePointer<Fonts> keep; // segura as fontes enquanto a janela existir
};
}
