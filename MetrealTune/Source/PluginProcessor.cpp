#include "PluginEditor.h"

static juce::AudioProcessorValueTreeState::ParameterLayout layout() {
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto F = [&](const char* id, float lo, float hi, float def) {
        l.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { id, 1 }, id, juce::NormalisableRange<float>(lo, hi, 0.1f), def)); };
    auto C = [&](const char* id, juce::StringArray items, int def) {
        l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { id, 1 }, id, items, def)); };
    auto B = [&](const juce::String& id, bool def) {
        l.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID { id, 1 }, id, def)); };
    F("speed", -10, 10, 7); F("flex", 0, 100, 0); F("vibrato", 0, 150, 0); F("sustain", 0, 100, 0); F("amount", 0, 100, 100); F("tone", 0, 100, 0);
    F("tracking", 0, 100, 50); F("formant", -6, 6, 0); F("ref", 415, 466, 440); F("detune", -100, 100, 0); F("octave", -1, 1, 0);
    C("scale", { "chromatic", "major", "minor", "custom" }, 0);
    C("root", { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" }, 4);
    C("stab", { "None", "Short", "Mid", "Long" }, 1);
    C("range", { "All", "Low voice", "Mid voice", "High voice" }, 0);
    C("select", { "Note", "Major Hold", "Minor Hold" }, 0);
    B("stabon", true); B("low", false); B("modern", true); B("preserve", true); B("bypass", false); B("midi", false);
    for (int i = 0; i < 12; ++i) B("n" + juce::String(i), true);
    return l;
}

TuneProcessor::TuneProcessor()
    : AudioProcessor(BusesProperties().withInput("In", juce::AudioChannelSet::stereo()).withOutput("Out", juce::AudioChannelSet::stereo())),
      apvts(*this, &undo, "MetrealTune", layout()) { startTimerHz(10); }

bool TuneProcessor::isBusesLayoutSupported(const BusesLayout& b) const {
    const auto in = b.getMainInputChannelSet(), out = b.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::stereo() && (in == out || in == juce::AudioChannelSet::mono()))
        || (out == juce::AudioChannelSet::mono() && in == out);
}

void TuneProcessor::prepareToPlay(double sr, int) {
    sampleRate = sr; detector.prepare(sr);
    shifter.prepare(latencyFor(false));
    latency = latencyFor(get("low") > 0.5f); shifter.reset(latency);
    setLatencySamples(latency);
    for (auto* s : { &amount, &bypass, &tone }) s->reset(sr, 0.03);
    target = candidate = -1; corr = 0;
    periodLine.assign((size_t)latencyFor(false), 0.0f); semiLine = periodLine; linePos = 0; std::fill(std::begin(midiHeld), std::end(midiHeld), false);
}

void TuneProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    for (const auto m : midi) {
        const auto* d = m.data; if (m.numBytes < 3) continue;
        const int type = d[0] & 0xF0;
        if (type == 0x90 || type == 0x80) midiHeld[d[1] & 127] = type == 0x90 && d[2] > 0;
        if (type == 0xB0 && d[1] == 123) std::fill(std::begin(midiHeld), std::end(midiHeld), false);
    }
    const int ins = getTotalNumInputChannels(), outs = getTotalNumOutputChannels(), len = buffer.getNumSamples();
    const bool low = get("low") > 0.5f;
    if (latency != latencyFor(low)) { latency = latencyFor(low); shifter.reset(latency); }

    const int scale = (int)get("scale"), root = (int)get("root");
    unsigned notes = 0;
    if (scale == 3) { for (int i = 0; i < 12; ++i) if (apvts.getRawParameterValue(noteIds[i])->load() > 0.5f) notes |= 1u << i; }
    else notes = ScaleEngine::mask(scale, root);

    static constexpr float lows[] { 60, 60, 100, 180 }, highs[] { 1000, 350, 600, 1000 };
    const int range = (int)get("range"), stab = get("stabon") > 0.5f ? (int)get("stab") : 0;
    static constexpr double stabSec[] { 0.0, 0.03, 0.07, 0.15 };
    const float ref = get("ref") * std::pow(2.0f, get("detune") / 1200.0f), sens = get("tracking") / 100.0f;
    const float speed = get("speed"), sustain = get("sustain") / 100.0f, formant = get("formant");
    const float octave = std::round(get("octave")) * 12.0f;
    const bool preserve = get("preserve") > 0.5f, modern = get("modern") > 0.5f, useMidi = get("midi") > 0.5f;
    amount.setTargetValue(get("amount") / 100.0f);
    bypass.setTargetValue(get("bypass") > 0.5f ? 1.0f : 0.0f);
    tone.setTargetValue(get("tone") / 100.0f * 0.2f);
    bool anyMidi = false; if (useMidi) for (bool h : midiHeld) anyMidi |= h;

    float* L = buffer.getWritePointer(0);
    float* R = outs > 1 ? buffer.getWritePointer(1) : nullptr;
    float inPeak = 0, outPeak = 0;
    for (int i = 0; i < len; ++i) {
        const float l = L[i], r = (R != nullptr && ins > 1) ? R[i] : l;
        detector.push(0.5f * (l + r), lows[range], highs[range], sens);
        const float f = detector.getFrequency();
        const bool voiced = f > 0;
        float midiIn = -1, wanted = 0, wobble = 0;
        if (voiced) {
            midiIn = 69.0f + 12.0f * std::log2(f / ref);
            int next = ScaleEngine::nearest(midiIn, notes);
            if (anyMidi) {
                unsigned m = 0; for (int k = 0; k < 128; ++k) if (midiHeld[k]) m |= 1u << (k % 12);
                next = ScaleEngine::nearest(midiIn, m);
            }
            if (next != candidate) { candidate = next; candidateTime = 0; }
            const bool better = target < 0 || ! ((notes >> (target % 12)) & 1u) || anyMidi
                || std::abs(midiIn - (float)next) + 0.2f < std::abs(midiIn - (float)target);   // no flutter between notes
            if (target < 0 || (next != target && better && ++candidateTime > stabSec[stab] * sampleRate)) { target = next; held = 0; }
            ++held;
            if (held <= 1 || std::abs(midiIn - centre) > 0.9f) centre = midiIn;
            centre += (float)(1.0 / (0.12 * sampleRate)) * (midiIn - centre);
            wobble = midiIn - centre;
            if (target >= 0) wanted = (float)target - centre;
            const float flex = get("flex") / 100.0f;   // only pull once the singer is near the note
            if (flex > 0) wanted *= juce::jlimit(0.0f, 1.0f, (1.1f - flex - std::abs(wanted)) / 0.25f);
        } else { target = candidate = -1; held = 0; }

        // retune time: +10 = instant, -10 = 200 ms. Sustain slows it on held notes.
        const float u = (10.0f - speed) / 20.0f;
        double tau = 0.2 * u * u * u;
        if (held > 0.2 * sampleRate) tau = (tau + 0.02 * sustain) * (1.0 + 8.0 * sustain);
        const float a = tau > 0 ? (float)(1.0 - std::exp(-1.0 / (tau * sampleRate))) : 1.0f;
        corr += a * (wanted - corr);

        const float semis = voiced ? (corr + (get("vibrato") / 100.0f - 1.0f) * wobble) * amount.getNextValue() + octave : 0.0f;
                        float wl, wr, dl, dr;
        const size_t size = periodLine.size(), lag = (size_t)juce::jlimit(0, (int)size - 1, latency.load() - (int)(0.034 * sampleRate));
        periodLine[linePos] = voiced ? (float)sampleRate / f : 0.0f; semiLine[linePos] = semis;
        const size_t rd = (linePos + size - lag) % size; linePos = (linePos + 1) % size;
        const float period = periodLine[rd];
        const bool on = period > 0;
        const float useRatio = on ? std::min(2.0f, std::max(0.5f, std::pow(2.0f, semiLine[rd] / 12.0f))) : 1.0f;
        shifter.process(l, r, on ? period : (float)sampleRate * 0.005f, on, useRatio, FormantProcessor::readRate(preserve, formant, useRatio), modern, wl, wr, dl, dr);

        float guide = 0; const float g = tone.getNextValue();
        if (target >= 0 && voiced) {
            phase += ref * std::pow(2.0, (target - 69) / 12.0) / sampleRate; phase -= std::floor(phase);
            guide = g * (float)std::sin(phase * juce::MathConstants<double>::twoPi);
        }
        const float b = bypass.getNextValue();
        const float yl = (wl + guide) * (1 - b) + dl * b, yr = (wr + guide) * (1 - b) + dr * b;
        L[i] = R != nullptr ? yl : 0.5f * (yl + yr);
        if (R != nullptr) R[i] = yr;
        inPeak = std::max(inPeak, std::abs(l)); outPeak = std::max(outPeak, std::abs(yl));

        if (++frameClock >= (int)(sampleRate / 30)) {
            frameClock = 0;
            const Frame fr { midiIn, voiced ? midiIn + semis : -1.0f };
            telemetry.push(fr); inNote = fr.in; outNote = fr.out;
        }
    }
    inLevel = inPeak; outLevel = outPeak;
}

void TuneProcessor::set(const juce::String& id, float value) {
    if (auto* p = apvts.getParameter(id)) p->setValueNotifyingHost(p->convertTo0to1(value));
}
void TuneProcessor::selectAB(int i) {
    if (i == ab) return;
    abState[ab] = apvts.copyState(); ab = i;
    if (abState[ab].isValid()) apvts.replaceState(abState[ab].createCopy());
}
void TuneProcessor::copyAB() { abState[1 - ab] = apvts.copyState(); }
void TuneProcessor::selectSlot(int i) {
    if (i == slot) return;
    slotState[slot] = apvts.copyState(); slot = i;
    if (slotState[slot].isValid()) apvts.replaceState(slotState[slot].createCopy());
}
void TuneProcessor::factory(int i) {
    static const char* names[] { "Natural", "Hard Tune", "Gentle", "Trap Vocal", "Pop Polish", "Robot" };
    static const char* ids[] { "speed", "sustain", "amount", "flex", "vibrato" };
    static constexpr float v[6][5] { { 2, 20, 100, 20, 100 }, { 10, 0, 100, 0, 0 }, { -3, 40, 85, 35, 100 },
                                     { 9, 0, 100, 0, 20 }, { 4, 25, 100, 10, 80 }, { 10, 0, 100, 0, 0 } };
    undo.beginNewTransaction();
    for (int k = 0; k < 5; ++k) set(ids[k], v[i][k]);
    set("formant", i == 5 ? -3.0f : 0.0f); set("stab", i == 5 ? 0.0f : 1.0f); presetName = names[i];
}
void TuneProcessor::getStateInformation(juce::MemoryBlock& dest) {
    juce::XmlElement x("Session");
    x.setAttribute("ab", ab); x.setAttribute("slot", slot); x.setAttribute("preset", presetName);
    auto add = [&](const juce::String& tag, const juce::ValueTree& t) {
        if (t.isValid()) if (auto c = t.createXml()) x.createNewChildElement(tag)->addChildElement(c.release()); };
    add("current", apvts.copyState());
    for (int i = 0; i < 2; ++i) add("ab" + juce::String(i), abState[i]);
    for (int i = 0; i < 4; ++i) add("slot" + juce::String(i), slotState[i]);
    copyXmlToBinary(x, dest);
}
void TuneProcessor::setStateInformation(const void* data, int size) {
    auto x = getXmlFromBinary(data, size);
    if (x == nullptr || ! x->hasTagName("Session")) return;
    auto read = [&](const juce::String& tag) {
        auto* c = x->getChildByName(tag);
        return c != nullptr && c->getFirstChildElement() != nullptr ? juce::ValueTree::fromXml(*c->getFirstChildElement()) : juce::ValueTree(); };
    ab = juce::jlimit(0, 1, x->getIntAttribute("ab")); slot = juce::jlimit(0, 3, x->getIntAttribute("slot"));
    presetName = x->getStringAttribute("preset", presetName);
    for (int i = 0; i < 2; ++i) abState[i] = read("ab" + juce::String(i));
    for (int i = 0; i < 4; ++i) slotState[i] = read("slot" + juce::String(i));
    const auto cur = read("current"); if (cur.isValid()) apvts.replaceState(cur);
}
juce::AudioProcessorEditor* TuneProcessor::createEditor() { return new TuneEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TuneProcessor(); }
