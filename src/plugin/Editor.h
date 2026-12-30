#pragma once
#include "Processor.h"
#include "../ui/XTheme.h"
class CurveView final : public juce::Component { // espectro médio de antes e depois, no mesmo volume
public:
    void set(const xm::Curve& before, const xm::Curve& after, float matchDb, bool ok); // matchDb: soma no depois para igualar o volume
    void paint(juce::Graphics&) override;
private:
    xm::Curve a{}, b{}; bool valid = false;
};
class StepList final : public juce::Component { // "o que foi feito", uma etapa por linha
public:
    void set(std::vector<xm::Step>);
    int wantedHeight() const { return (int) steps.size() * rowHeight; }
    void paint(juce::Graphics&) override;
    static constexpr int rowHeight = 41;
private:
    std::vector<xm::Step> steps;
};
class ChannelRow final : public juce::Component { // uma linha da tabela da Central
public:
    explicit ChannelRow(std::shared_ptr<Node>);
    void refresh();
    void resized() override;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override { if (onSelect) onSelect(); }
    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }
    struct Columns { juce::Rectangle<int> name, type, preset, gain, lamps, offset, meter; };
    static constexpr int numLamps = 5, lampWidth = 38; // EQ, saturação, compressão, punch e pump
    static Columns columns(juce::Rectangle<int>); // usado também no cabeçalho
    const std::shared_ptr<Node> node; std::function<void()> onSelect; bool selected = false;
    static constexpr int height = 42;
private:
    juce::Label name; juce::ComboBox type, preset; juce::Slider offset; Columns at;
};
class ChannelGraph final : public juce::Component, private juce::Timer { // espectro do canal e curva do EQ para arrastar
public:
    explicit ChannelGraph(MixProcessor&);
    ~ChannelGraph() override;
    void paint(juce::Graphics&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
private:
    void timerCallback() override;
    juce::Rectangle<float> area() const { return getLocalBounds().toFloat().reduced(16, 10).withTrimmedTop(26).withTrimmedBottom(18).withTrimmedRight(30); }
    float xOf(double hz) const; float yOf(float db) const;
    int bandAt(juce::Point<float>) const;
    juce::RangedAudioParameter* param(int band) const;
    MixProcessor& processor; std::array<float, 120> specIn{}, specOut{}; int hover = -1, drag = -1; float dragStart = 0;
};
class MixView final : public juce::Component, private juce::Timer { // a janela em tamanho fixo; MixEditor só aumenta ou diminui
public:
    explicit MixView(MixProcessor&);
    ~MixView() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void choose(const std::shared_ptr<Node>& n) { chosen = n; showDetails(); }
    std::function<void()> onNewSize; // a troca entre Canal e Central muda o tamanho
private:
    void timerCallback() override;
    void rebuild(); void showDetails(); void layoutSteps(); void paintTiles(juce::Graphics&); void paintMeters(juce::Graphics&); void paintTable(juce::Graphics&); void refreshChannel(); void refreshHub();
    juce::String stripText(int, double) const; juce::String help() const;
    MixProcessor& processor; xui::LookAndFeel theme; juce::SharedResourcePointer<xui::Plates> plates; juce::Image plate;
    using APVTS = juce::AudioProcessorValueTreeState;
    struct Knob { juce::Slider slider; juce::Label label, about; juce::String help; std::unique_ptr<APVTS::SliderAttachment> attach; };
    std::array<Knob, 6> knobs; std::array<Knob, 7> strip; ChannelGraph graph; juce::ComboBox role, style, type, preset; std::unique_ptr<APVTS::ComboBoxAttachment> roleAttach, styleAttach;
    juce::TextButton mix, add, hearBefore, hearAfter, match, back; juce::Label status, helpLine, name, detailTitle, detailNote; juce::Viewport view, stepView; juce::Component list; std::vector<std::unique_ptr<ChannelRow>> rows;
    CurveView curves; StepList steps; std::weak_ptr<Node> chosen; std::vector<juce::Rectangle<int>> groups;
    juce::Rectangle<int> meterCard, headArea, tableCard, detailCard, graphCard, tiles, lcd; bool hub = false, withCurves = false;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MixView)
};
class MixEditor final : public juce::AudioProcessorEditor {
public:
    explicit MixEditor(MixProcessor&);
    void resized() override;
    MixView view;
private:
    void fit(); MixProcessor& processor; juce::ComponentBoundsConstrainer limits; juce::TooltipWindow tips{this, 600}; bool fitting = false;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MixEditor)
};
