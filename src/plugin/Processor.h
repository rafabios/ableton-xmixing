#pragma once
#include "Session.h"

class MixProcessor final : public juce::AudioProcessor, private juce::Thread, private juce::AsyncUpdater, private juce::AudioProcessorValueTreeState::Listener {
public:
    enum class Stage { idle, listening, solving };
    static constexpr double captureSeconds = 20;
    MixProcessor();
    ~MixProcessor() override;

    const std::shared_ptr<Node> node = std::make_shared<Node>();
    bool isHub() const { return node->hub; }
    bool isActiveHub() const { return activeHub; }
    // Só na Central.
    void startMix(bool add = false); // add: ouve outra parte da música só para os canais que ainda não soaram
    bool canAdd() const { return result().valid && silentChannels.load() > 0; }
    bool isAdding() const { return adding; }
    void cancelMix();
    void toggleMix() { if (stage() == Stage::listening) cancelMix(); else startMix(); }
    Stage stage() const { return currentStage.load(); }
    float captureProgress() const { return captureTarget > 0 ? juce::jlimit(0.0f, 1.0f, (float) heardSamples.load() / (float) captureTarget.load()) : 0.0f; }
    xm::Result result() const { const juce::SpinLock::ScopedLockType g(resultLock); return current; }
    juce::String message() const { const juce::ScopedLock g(textLock); return text; }
    struct Meters { std::atomic<float> shortTerm{-100}, integrated{-100}, truePeak{-100}; } meters;
    std::atomic<bool> resetMeters{false}; std::atomic<float> uiScale{1};
    // Janela do canal: espectro de entrada e saída, e "ouvir sem" no mesmo volume (só audição).
    static constexpr int scopeSize = 8192; std::array<std::atomic<float>, scopeSize> scopeIn{}, scopeOut{}; std::atomic<int> scopePos{0}, scopeUsers{0};
    std::atomic<float> compReduction{0}; std::atomic<bool> listenClean{false};
    static juce::StringArray trimIds();
    juce::AudioProcessorValueTreeState params;

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.05; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    bool isBusesLayoutSupported(const BusesLayout& b) const override { return b.getMainOutputChannelSet() == juce::AudioChannelSet::stereo() && b.getMainInputChannelSet() == juce::AudioChannelSet::stereo(); }
    void prepareToPlay(double, int) override;
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void updateTrackProperties(const TrackProperties&) override;
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;
private:
    void run() override;
    void handleAsyncUpdate() override;
    void parameterChanged(const juce::String&, float) override;
    void syncNode();
    xm::Settings settings() const;
    void say(const juce::String& s) { const juce::ScopedLock g(textLock); text = s; }
    void readTrims();
    void collect(bool add); void solveMix(bool onlyTone);
    void processChannel(juce::AudioBuffer<float>&); void processHub(juce::AudioBuffer<float>&);

    enum Param { role, type, offset, style, space, pump, width, bassTrim, peak, color, presetIndex, numParams };
    enum TrimParam { cut = xm::numBands, satTrim, compTrim, punchTrim, duckTrim, wideTrim, numTrims }; // as primeiras são as bandas do EQ
    std::array<std::atomic<float>*, numParams> raw{}; std::array<std::atomic<float>*, numTrims> trim{};
    std::atomic<Stage> currentStage{Stage::idle}; std::atomic<int> heardSamples{0}, captureTarget{0}, silentChannels{0}; std::atomic<bool> adding{false}; std::atomic<unsigned> kickSteps{xm::everyBeat}, snareSteps{0}; std::atomic<bool> wantMix{false}, restoring{false}, roleChosen{false}, wantSolve{false}, knobsDirty{false}, activeHub{false}; std::atomic<juce::uint32> changedAt{0};
    mutable juce::SpinLock resultLock; xm::Result current; juce::CriticalSection textLock; juce::String text;

    xm::Strip strip; xm::Plan active; juce::AudioBuffer<float> dry; std::vector<float> duck; xm::Trims activeTrims; float activeLoss = 0; int scopeWrite = 0; float wet = 0, duckOn = 0, duckDepth = 0, hubGain = 1, ramp = .001f, levelNow = 0, maxPeak = 0, compHold = 0;
    std::array<xm::TruePeak8, 2> tp; xm::LoudnessMeter meter;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MixProcessor)
};
