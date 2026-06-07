#include "PluginProcessor.h"
#include "PluginEditor.h"

class ReverbEngine
{
public:
    virtual ~ReverbEngine() = default;
    virtual void prepare(const juce::dsp::ProcessSpec& spec) = 0;
    virtual void process(juce::AudioBuffer<float>& buffer,
        const juce::AudioProcessorValueTreeState& params, bool cleanMode) = 0;
    virtual void reset() = 0;
};

struct DelayLine
{
    std::vector<float> buf;
    int writePos = 0, size = 0;
    void prepare(int n) { size = n; buf.assign(n, 0.f); writePos = 0; }
    void reset() { std::fill(buf.begin(), buf.end(), 0.f); writePos = 0; }
    void write(float x) { buf[writePos] = x; if (++writePos >= size) writePos = 0; }
    float read(int d) const {
        d = juce::jlimit(1, size - 1, d);
        int r = writePos - d; if (r < 0) r += size; return buf[r];
    }
};

struct AllpassSection {
    DelayLine dl; float gain = 0.7f;
    void prepare(int d, float g = 0.7f) { dl.prepare(juce::jmax(d, 2) + 4); dl.reset(); gain = g; }
    void reset() { dl.reset(); }
    float process(float x) {
        float delayed = dl.read(dl.size - 1);
        float w = x - gain * delayed; dl.write(w); return delayed + gain * w;
    }
};

struct CombFilter {
    DelayLine dl; float feedback = 0.f, dampCoeff = 0.5f, lastOut = 0.f;
    void prepare(int d) { dl.prepare(juce::jmax(d, 2) + 4); dl.reset(); lastOut = 0.f; }
    void reset() { dl.reset(); lastOut = 0.f; }
    float process(float x) {
        float delayed = dl.read(dl.size - 1);
        float filtered = delayed + dampCoeff * (lastOut - delayed); lastOut = filtered;
        float fed = juce::jlimit(-1.f, 1.f, x + filtered * feedback);
        dl.write(fed); return delayed;
    }
};

struct PreDelayLine {
    DelayLine dl;
    void prepare(double sr) { dl.prepare(static_cast<int>(sr * 0.15) + 4); dl.reset(); }
    void reset() { dl.reset(); }
    float process(float x, int d) { dl.write(x); return dl.read(juce::jmax(d, 1)); }
};

class ConfigurableReverbEngine : public ReverbEngine
{
public:
    struct Config {
        std::array<float, 8> combDelayMs = { 29.7f,37.1f,41.1f,43.7f,47.3f,53.5f,59.1f,67.3f };
        float maxFeedback = 0.84f, minFeedback = 0.f;
        std::array<float, 4> apDelayMs = { 5.f,1.7f,0.85f,0.35f };
        float apGain = 0.70f, stereoSpreadMs = 0.37f;
        bool  isGated = false, isReverseSwell = false;
        float dampingBias = 0.f, inputGain = 0.45f;
    };

    ConfigurableReverbEngine(Config cfg) :config(cfg) {}

    void prepare(const juce::dsp::ProcessSpec& spec) override {
        sampleRate = spec.sampleRate;
        for (int ch = 0; ch < 2; ++ch) {
            preDelay[ch].prepare(sampleRate);
            for (int i = 0; i < 4; ++i) {
                int s = static_cast<int>(config.apDelayMs[i] * 0.001 * sampleRate);
                allpass[ch][i].prepare(s, config.apGain);
            }
            float sp = (ch == 1) ? config.stereoSpreadMs : 0.f;
            for (int i = 0; i < 8; ++i) {
                int s = static_cast<int>((config.combDelayMs[i] + sp) * 0.001 * sampleRate);
                comb[ch][i].prepare(s);
            }
        }
        envelope = 0.f;
    }

    void process(juce::AudioBuffer<float>& buffer,
        const juce::AudioProcessorValueTreeState& params, bool) override
    {
        const int N = buffer.getNumSamples();
        const int C = juce::jmin(buffer.getNumChannels(), 2);

        float decay = params.getRawParameterValue("decay")->load();
        float gateT = params.getRawParameterValue("gateTime")->load();
        float preDelMs = params.getRawParameterValue("preDelay")->load();
        float damping = params.getRawParameterValue("damping")->load();
        float lofi = params.getRawParameterValue("lofi")->load();

        float fb = juce::jlimit(0.f, config.maxFeedback,
            juce::jmap(decay, 0.1f, 9.9f, config.minFeedback, config.maxFeedback));
        float damp = juce::jlimit(0.f, 0.95f, damping * 0.8f + config.dampingBias);

        for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < 8; ++i) {
            comb[ch][i].feedback = fb; comb[ch][i].dampCoeff = damp;
        }

        int pdSamples = juce::jlimit(0, (int)(sampleRate * 0.14),
            static_cast<int>(preDelMs * 0.001 * sampleRate));

        float relStep = 1.f;
        if (config.isGated || config.isReverseSwell) {
            relStep = juce::jlimit(0.0001f, 1.f, (gateT > 0.001f) ?
                static_cast<float>(1.0 / (gateT * sampleRate)) : 1.f);
        }

        for (int ch = 0; ch < C; ++ch) {
            auto* io = buffer.getWritePointer(ch);
            for (int i = 0; i < N; ++i) {
                float x = io[i] * config.inputGain;
                if (lofi < 0.999f) {
                    float sc = std::pow(2.f, juce::jmap(lofi, 0.f, 1.f, 12.f, 24.f) - 1.f);
                    x = std::round(x * sc) / sc;
                }
                x = preDelay[ch].process(x, pdSamples);
                for (int j = 0; j < 4; ++j) x = allpass[ch][j].process(x);
                float wet = 0.f;
                for (int j = 0; j < 8; ++j) wet += comb[ch][j].process(x * 0.125f);

                if (config.isGated) {
                    envelope = std::max(envelope - relStep, 0.f);
                    if (std::abs(io[i]) > 0.05f) envelope = juce::jmin(1.f, envelope + 0.35f);
                    wet *= envelope;
                }
                else if (config.isReverseSwell) {
                    float atk = 1.f / (0.8f * (float)sampleRate);
                    float tgt = (std::abs(io[i]) > 0.05f) ? 1.f : 0.f;
                    if (envelope < tgt) envelope = std::min(1.f, envelope + atk);
                    else             envelope = std::max(0.f, envelope - relStep * 5.f);
                    wet *= envelope;
                }
                io[i] = wet;
            }
        }
    }

    void reset() override {
        for (int ch = 0; ch < 2; ++ch) {
            preDelay[ch].reset();
            for (int j = 0; j < 4; ++j) allpass[ch][j].reset();
            for (int j = 0; j < 8; ++j) comb[ch][j].reset();
        }
        envelope = 0.f;
    }

private:
    Config config; double sampleRate = 44100.0; float envelope = 0.f;
    PreDelayLine   preDelay[2];
    AllpassSection allpass[2][4];
    CombFilter     comb[2][8];
};

// ==================== Processor ====================
RMX16AudioProcessor::RMX16AudioProcessor()
    : AudioProcessor(BusesProperties()
        .withInput("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
    apvts(*this, nullptr, juce::Identifier("RMX16Params"), createParameterLayout())
{
    engines.resize(static_cast<int>(Program::count));
    using C = ConfigurableReverbEngine::Config;
    auto mk = [&](int i, C c) { engines[i] = std::make_unique<ConfigurableReverbEngine>(c); };

    { C c; c.combDelayMs = { 19.01f,22.37f,25.31f,27.89f,31.57f,35.09f,38.71f,43.01f }; c.maxFeedback = 0.55f; c.apDelayMs = { 4.f,1.4f,0.68f,0.28f }; c.dampingBias = 0.05f; c.inputGain = 0.45f; mk(0, c); }
    { C c; c.combDelayMs = { 29.13f,34.57f,41.03f,44.27f,48.97f,54.41f,59.71f,67.43f }; c.maxFeedback = 0.72f; c.apDelayMs = { 5.5f,1.8f,0.9f,0.38f }; c.dampingBias = 0.15f; c.inputGain = 0.45f; mk(1, c); }
    { C c; c.combDelayMs = { 53.11f,62.87f,70.19f,79.43f,88.67f,97.31f,107.1f,123.7f }; c.maxFeedback = 0.88f; c.apDelayMs = { 12.f,4.1f,2.05f,0.82f }; c.dampingBias = 0.50f; c.inputGain = 0.40f; mk(2, c); }
    { C c; c.combDelayMs = { 57.01f,68.29f,77.53f,87.19f,95.81f,107.3f,119.9f,139.1f }; c.maxFeedback = 0.90f; c.apDelayMs = { 14.f,4.8f,2.3f,0.94f }; c.dampingBias = 0.20f; c.inputGain = 0.40f; mk(3, c); }
    { C c; c.combDelayMs = { 25.31f,26.83f,29.17f,30.97f,32.57f,35.11f,37.73f,40.01f }; c.maxFeedback = 0.83f; c.apDelayMs = { 3.8f,1.2f,0.55f,0.22f }; c.apGain = 0.75f; c.dampingBias = 0.f; c.inputGain = 0.45f; mk(4, c); }
    { C c; c.combDelayMs = { 24.01f,28.53f,33.17f,37.09f,41.53f,46.01f,51.37f,57.71f }; c.maxFeedback = 0.76f; c.apDelayMs = { 5.f,1.7f,0.85f,0.34f }; c.dampingBias = 0.15f; c.isGated = true; c.inputGain = 0.45f; mk(5, c); }
    { C c; c.combDelayMs = { 17.03f,20.29f,23.57f,26.71f,30.13f,33.79f,37.91f,43.09f }; c.maxFeedback = 0.79f; c.apDelayMs = { 3.5f,1.1f,0.56f,0.23f }; c.dampingBias = 0.15f; c.isGated = true; c.inputGain = 0.45f; mk(6, c); }
    { C c; c.combDelayMs = { 35.07f,42.31f,49.19f,55.73f,62.47f,71.03f,80.59f,93.17f }; c.maxFeedback = 0.80f; c.apDelayMs = { 8.f,2.7f,1.35f,0.54f }; c.dampingBias = 0.25f; c.isReverseSwell = true; c.inputGain = 0.45f; mk(7, c); }

    apvts.addParameterListener("program", this);
}

juce::AudioProcessorValueTreeState::ParameterLayout RMX16AudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add(std::make_unique<juce::AudioParameterChoice>("program", "Program",
        juce::StringArray{ "Ambience","Room","Hall 1","Hall 2","Plate","NonLin 1","NonLin 2","Reverse" }, 0));
    layout.add(std::make_unique<juce::AudioParameterFloat>("preDelay", "Pre-Delay", juce::NormalisableRange<float>(0, 100, 1), 15));
    layout.add(std::make_unique<juce::AudioParameterFloat>("decay", "Decay", juce::NormalisableRange<float>(0.1f, 9.9f, 0.1f), 2.5f));
    layout.add(std::make_unique<juce::AudioParameterFloat>("damping", "Damping", juce::NormalisableRange<float>(0, 1, 0.01f), 0.5f));
    layout.add(std::make_unique<juce::AudioParameterFloat>("gateTime", "Gate Time", juce::NormalisableRange<float>(0.01f, 0.5f, 0.01f), 0.15f));
    layout.add(std::make_unique<juce::AudioParameterFloat>("dryWet", "Dry/Wet", juce::NormalisableRange<float>(0, 1, 0.01f), 0.7f));
    layout.add(std::make_unique<juce::AudioParameterFloat>("lofi", "Lo-Fi", juce::NormalisableRange<float>(0, 1, 0.01f), 0));
    layout.add(std::make_unique<juce::AudioParameterFloat>("width", "Width", juce::NormalisableRange<float>(0, 1, 0.01f), 0.5f));
    layout.add(std::make_unique<juce::AudioParameterBool>("cleanMode", "Clean Mode", false));
    return layout;
}

void RMX16AudioProcessor::prepareToPlay(double sr, int spb)
{
    spec.sampleRate = sr; spec.maximumBlockSize = spb; spec.numChannels = getTotalNumInputChannels();
    for (auto& e : engines) if (e) e->prepare(spec);
    dryBuffer.setSize(spec.numChannels, spb);
}

void RMX16AudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    if (spec.sampleRate == 0.0) return;
    const int C = buffer.getNumChannels(), N = buffer.getNumSamples();

    if (dryBuffer.getNumChannels() < C || dryBuffer.getNumSamples() < N)
        dryBuffer.setSize(C, N, false, true, true);
    for (int ch = 0; ch < C; ++ch)
        juce::FloatVectorOperations::copy(dryBuffer.getWritePointer(ch), buffer.getReadPointer(ch), N);

    bool  clean = apvts.getRawParameterValue("cleanMode")->load() > 0.5f;
    float dryWet = apvts.getRawParameterValue("dryWet")->load();
    float width = apvts.getRawParameterValue("width")->load();
    int   prog = currentProgramIndex.load(std::memory_order_acquire);

    if (prog >= 0 && prog < (int)Program::count)
        if (auto* e = engines[prog].get()) e->process(buffer, apvts, clean);

    // M/S width
    if (C >= 2) {
        float wg = width * 2.f;
        auto* L = buffer.getWritePointer(0), * R = buffer.getWritePointer(1);
        for (int i = 0; i < N; ++i) {
            float m = (L[i] + R[i]) * 0.5f, s = (L[i] - R[i]) * 0.5f * wg;
            L[i] = m + s; R[i] = m - s;
        }
    }

    // Dry/wet
    for (int ch = 0; ch < C; ++ch) {
        float* w = buffer.getWritePointer(ch);
        const float* d = dryBuffer.getReadPointer(ch);
        for (int i = 0; i < N; ++i) w[i] = d[i] * (1.f - dryWet) + w[i] * dryWet;
    }

    // Peak metering for LED strip
    float peak = 0.f;
    for (int ch = 0; ch < C; ++ch) peak = juce::jmax(peak, buffer.getMagnitude(ch, 0, N));
    float prev = outputLevel.load(std::memory_order_relaxed);
    outputLevel.store((peak > prev) ? peak : prev * 0.97f, std::memory_order_relaxed);
}

void RMX16AudioProcessor::parameterChanged(const juce::String& id, float v)
{
    if (id == "program") {
        int p = static_cast<int>(v);
        currentProgramIndex.store(p, std::memory_order_release);
        if (p >= 0 && p < (int)Program::count) if (auto* e = engines[p].get()) e->reset();
    }
}

int  RMX16AudioProcessor::getNumPrograms() { return (int)Program::count; }
int  RMX16AudioProcessor::getCurrentProgram() { return currentProgramIndex.load(std::memory_order_acquire); }
void RMX16AudioProcessor::setCurrentProgram(int i) {
    if (i < 0 || i >= (int)Program::count) return;
    if (auto* p = apvts.getParameter("program"))
        p->setValueNotifyingHost((float)i / (float)((int)Program::count - 1));
}
const juce::String RMX16AudioProcessor::getProgramName(int i) {
    static const juce::String n[] = { "Ambience","Room","Hall 1","Hall 2","Plate","NonLin 1","NonLin 2","Reverse" };
    return (i >= 0 && i < (int)Program::count) ? n[i] : juce::String{};
}
void RMX16AudioProcessor::changeProgramName(int, const juce::String&) {}

void RMX16AudioProcessor::getStateInformation(juce::MemoryBlock& d) {
    auto s = apvts.copyState(); std::unique_ptr<juce::XmlElement> x(s.createXml()); copyXmlToBinary(*x, d);
}
void RMX16AudioProcessor::setStateInformation(const void* d, int sz) {
    auto x = std::unique_ptr<juce::XmlElement>(getXmlFromBinary(d, sz));
    if (x && x->hasTagName(apvts.state.getType())) apvts.replaceState(juce::ValueTree::fromXml(*x));
}

RMX16AudioProcessor::~RMX16AudioProcessor() {}
void RMX16AudioProcessor::releaseResources() { for (auto& e : engines) if (e) e->reset(); }
juce::AudioProcessorEditor* RMX16AudioProcessor::createEditor() { return new RMX16AudioProcessorEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RMX16AudioProcessor(); }