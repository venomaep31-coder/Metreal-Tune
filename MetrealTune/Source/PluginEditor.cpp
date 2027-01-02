#include "PluginEditor.h"
using juce::Colour; using R = juce::Rectangle<float>;
static const Colour ink { 0xff081014 }, panel { 0xff14232a }, mint { 0xff3ee6b4 }, gold { 0xffffc46b }, coral { 0xffff6f61 }, ice { 0xffe8fbf6 }, mute { 0xff7f9aa0 };
static const char* names[] { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" };
static void text(juce::Graphics& g, const juce::String& s, R r, float size, Colour c, bool bold = false) {
    g.setColour(c); g.setFont(juce::Font(juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain)));
    g.drawText(s, r, juce::Justification::centred);
}
static void card(juce::Graphics& g, R r, float rad, Colour base) {
    juce::Path p; p.addRoundedRectangle(r, rad);
    juce::DropShadow(juce::Colours::black.withAlpha(0.55f), 14, { 0, 6 }).drawForPath(g, p);
    g.setGradientFill({ base.brighter(0.18f), 0, r.getY(), base.darker(0.35f), 0, r.getBottom(), false }); g.fillPath(p);
    g.setColour(ice.withAlpha(0.10f)); g.drawRoundedRectangle(r.reduced(0.7f), rad, 1.0f);
}

TuneEditor::TuneEditor(TuneProcessor& p) : AudioProcessorEditor(p), canvas(p) {
    addAndMakeVisible(canvas); canvas.setBounds(0, 0, 1200, 800);
    setResizable(true, true); setResizeLimits(720, 480, 1800, 1200);
    getConstrainer()->setFixedAspectRatio(1.5); setSize(1080, 720);
}
Canvas::Canvas(TuneProcessor& pr) : p(pr) { setOpaque(true); startTimerHz(45); }
void Canvas::timerCallback() {
    Frame f;
    while (p.telemetry.pop(f)) { std::move(history.begin() + 1, history.end(), history.begin()); history.back() = f; }
    energy += 0.2f * (juce::jmin(1.0f, p.inLevel.load() * 2.5f) - energy);
    phase += 0.008f + 0.03f * energy; slide += 0.22f * (1.0f - slide);
    const float out = p.outNote.load();
    for (int i = 0; i < 12; ++i) glow[(size_t)i] *= 0.86f;
    if (out >= 0) glow[(size_t)(((int)std::lround(out) % 12 + 12) % 12)] = 1.0f;
    repaint();
}

void Canvas::paint(juce::Graphics& g) {
    hits.clear(); knobs.clear();
    auto choose = [this](const char* id, float v) { p.undo.beginNewTransaction(); p.set(id, v); };
    auto button = [&](const juce::String& s, R r, bool on, Colour c, std::function<void()> f) {
        const bool over = r.contains(mouse) && overlay == 0;
        card(g, over ? r.translated(0, -1) : r, 9, on ? c : over ? panel.brighter(0.25f) : panel);
        text(g, s, r, 14, on ? ink : ice, on); click(r, std::move(f)); };

    g.setGradientFill({ Colour(0xff17303a), 600, 250, ink, 1200, 800, true }); g.fillAll();

    // ---- header
    card(g, { 10, 8, 1180, 54 }, 14, panel);
    text(g, "METREAL TUNE", { 400, 8, 400, 54 }, 25, ice, true);
    button("Menu", { 24, 18, 72, 34 }, false, mint, [this] { open(1); });
    button(p.presetName, { 108, 18, 230, 34 }, false, mint, [this] { open(3); });
    button("Undo", { 810, 18, 66, 34 }, false, mint, [this] { p.undo.undo(); });
    button("Redo", { 884, 18, 66, 34 }, false, mint, [this] { p.undo.redo(); });
    button("A", { 972, 18, 38, 34 }, p.ab == 0, mint, [this] { p.selectAB(0); });
    button(">", { 1014, 18, 30, 34 }, false, mint, [this] { p.copyAB(); });
    button("B", { 1048, 18, 38, 34 }, p.ab == 1, mint, [this] { p.selectAB(1); });
    const bool byp = p.get("bypass") > 0.5f;
    button("Bypass", { 1100, 18, 76, 34 }, byp, coral, [=] { choose("bypass", byp ? 0.f : 1.f); });
    for (int i = 0; i < 4; ++i) button(juce::String(i + 1), { 16, 100.0f + 58.0f * (float)i, 42, 46 }, p.slot == i, gold, [this, i] { p.selectSlot(i); });

    // ---- orb
    const float cx = 360, cy = 292;
    for (int ring = 0; ring < 3; ++ring) {
        const float r = 128.0f + 34.0f * (float)ring + 12.0f * energy * (float)(ring + 1);
        for (int i = 0; i < 90; ++i) {
            const float a = (float)i / 90.0f * 6.2832f + phase * (ring == 1 ? -1.0f : 1.0f);
            const float wave = std::sin(a * (float)(3 + ring) + phase * 5.0f) * 14.0f * energy, d = r + wave;
            g.setColour((ring == 1 ? gold : mint).withAlpha(0.12f + 0.6f * std::abs(std::sin(a + phase * 2.0f)) / (float)(ring + 1)));
            g.fillEllipse(cx + d * std::cos(a) - 2, cy + d * std::sin(a) - 2, 4, 4);
        }
    }
    g.setGradientFill({ mint.withAlpha(0.35f + 0.4f * energy), cx, cy, mint.withAlpha(0.0f), cx + 150, cy, true }); g.fillEllipse(cx - 150, cy - 150, 300, 300);
    card(g, { cx - 92, cy - 92, 184, 184 }, 92, panel);
    const float in = p.inNote.load(), out = p.outNote.load();
    auto name = [](float n) { return n < 0 ? juce::String("--") : juce::String(names[((int)std::lround(n) % 12 + 12) % 12]); };
    text(g, name(out), { cx - 80, cy - 62, 160, 90 }, 72, ice, true);
    const float cents = in < 0 ? 0.0f : (in - std::round(in)) * 100.0f;
    text(g, juce::String((int)cents) + " cent", { cx - 80, cy + 28, 160, 22 }, 15, mute);
    g.setColour(mute.withAlpha(0.3f)); g.fillRoundedRectangle(cx - 55, cy + 60, 110, 5, 2);
    g.setColour(std::abs(cents) < 12 ? mint : coral); g.fillEllipse(cx - 6 + cents * 1.1f, cy + 56, 12, 12);

    // ---- knobs
    auto knob = [&](float x, float y, float r, const juce::String& id, const juce::String& label, Colour c) {
        const auto range = p.apvts.getParameterRange(id);
        const float v = p.apvts.getRawParameterValue(id)->load();
        auto& s = shown.try_emplace(id, range.start).first->second; s += 0.25f * (v - s);
        const float t = (s - range.start) / (range.end - range.start), a = -2.4f + 4.8f * t;
        const bool over = mouse.getDistanceFrom({ x, y }) < r && overlay == 0;
        for (int i = 0; i <= 30; ++i) {
            const float q = -2.4f + 4.8f * (float)i / 30.0f;
            g.setColour((float)i / 30.0f <= t + 0.001f ? c : mute.withAlpha(0.22f));
            g.drawLine(x + (r + 7) * std::sin(q), y - (r + 7) * std::cos(q), x + (r + (over ? 17 : 15)) * std::sin(q), y - (r + (over ? 17 : 15)) * std::cos(q), 3);
        }
        card(g, { x - r, y - r, 2 * r, 2 * r }, r, Colour(0xff2a424b));
        const float in2 = r * 0.74f;
        g.setGradientFill({ Colour(0xff101e24), x - in2, y - in2, Colour(0xff2d4650), x + in2, y + in2, false }); g.fillEllipse(x - in2, y - in2, 2 * in2, 2 * in2);
        g.setColour(c); g.drawLine(x + r * 0.76f * std::sin(a), y - r * 0.76f * std::cos(a), x + r * 0.96f * std::sin(a), y - r * 0.96f * std::cos(a), 5);
        text(g, juce::String(v, id == "speed" ? 1 : 0), { x - r, y - r * 0.3f, 2 * r, r * 0.6f }, r * 0.42f, ice, true);
        text(g, label, { x - r - 20, y + r + 16, 2 * r + 40, 18 }, 14, mute);
        knobs.push_back({ { x - r, y - r, 2 * r, 2 * r }, id });
        click({ x - r, y - r, 2 * r, 2 * r }, [this, id] { dragId = id; dragStart = p.apvts.getRawParameterValue(id)->load(); });
    };
    knob(700, 185, 74, "speed", "Retune Speed", mint);
    knob(1050, 185, 74, "amount", "Amount", gold);
    knob(875, 175, 48, "sustain", "Sustain", mint);
    knob(650, 390, 46, "flex", "Flex", gold);
    knob(800, 390, 46, "vibrato", "Vibrato", coral);
    knob(950, 390, 46, "formant", "Formant", mint);
    knob(1100, 390, 46, "tone", "Tone Volume", gold);

    // ---- strip
    card(g, { 10, 482, 1180, 52 }, 12, panel);
    const char* sel[] { "Note", "Major Hold", "Minor Hold" };
    for (int i = 0; i < 3; ++i) button(sel[i], { 24.0f + 112.0f * (float)i, 491, 104, 34 }, (int)p.get("select") == i, mint, [=] { choose("select", (float)i); });
    const char* st[] { "None", "Short", "Mid", "Long" };
    for (int i = 0; i < 4; ++i) button(st[i], { 400.0f + 76.0f * (float)i, 491, 70, 34 }, (int)p.get("stab") == i, gold, [=] { choose("stab", (float)i); });
    const bool son = p.get("stabon") > 0.5f, low = p.get("low") > 0.5f;
    button("Note Stabilizer", { 720, 491, 150, 34 }, son, gold, [=] { choose("stabon", son ? 0.f : 1.f); });
    button("Low Latency", { 1040, 491, 136, 34 }, low, coral, [=] { choose("low", low ? 0.f : 1.f); });

    // ---- heatmap, key, keyboard
    card(g, { 165, 546, 850, 58 }, 10, ink);
    for (int i = 0; i < 120; ++i) {
        const float x = 170.0f + 7.0f * (float)i;
        auto dot = [&](float n, Colour c) { if (n >= 0) { g.setColour(c); g.fillRoundedRectangle(x, 594.0f - 3.6f * std::fmod(n, 12.0f), 6, 4, 2); } };
        dot(history[(size_t)i].in, mute.withAlpha(0.6f)); dot(history[(size_t)i].out, mint.withAlpha(0.3f + 0.7f * (float)i / 120.0f));
    }
    const int root = (int)p.get("root"), scale = (int)p.get("scale");
    const char* scales[] { "Chromatic", "Major", "Minor", "Custom" };
    button("", { 16, 546, 138, 200 }, false, mint, [this] { open(2); });
    text(g, names[root], { 16, 580, 138, 80 }, 66, ice, true); text(g, scales[scale], { 16, 662, 138, 24 }, 17, mint);
    text(g, "change key", { 16, 700, 138, 20 }, 12, mute);
    unsigned mask = 0;
    if (scale == 3) { for (int i = 0; i < 12; ++i) if (p.get(noteIds[i]) > 0.5f) mask |= 1u << i; }
    else mask = ScaleEngine::mask(scale, root);
    for (int i = 0; i < 12; ++i) {
        const bool on = (mask >> i) & 1u, black = juce::String(names[i]).containsChar('#');
        const float lit = glow[(size_t)i];
        const R k(165.0f + 71.0f * (float)i, 616.0f + 3.0f * lit, 68, black ? 112.0f : 158.0f);
        const Colour base = black ? (on ? Colour(0xff1f5c52) : Colour(0xff101a1f)) : (on ? Colour(0xffbfeee0) : Colour(0xff44575d));
        card(g, k, 9, base.interpolatedWith(gold, lit));
        text(g, names[i], k.withTrimmedTop(k.getHeight() - 30), 15, black ? ice : ink, true);
        click(k, [=] {
            const int select = (int)p.get("select");
            p.undo.beginNewTransaction();
            if (select == 0) {
                for (int n = 0; n < 12; ++n) p.set(noteIds[n], (float)((mask >> n) & 1u));
                p.set(noteIds[i], on ? 0.f : 1.f); p.set("scale", 3);
            } else { p.set("root", (float)i); p.set("scale", (float)select); }
        });
    }
    card(g, { 1030, 546, 160, 200 }, 12, panel);
    text(g, "Detected", { 1030, 556, 160, 20 }, 13, mute); text(g, name(in) + "  >  " + name(out), { 1030, 578, 160, 30 }, 22, ice, true);
    const float peaks[] { p.inLevel.load(), p.outLevel.load() };
    for (int i = 0; i < 2; ++i) {
        const float y = 626.0f + 24.0f * (float)i;
        text(g, i == 0 ? "IN" : "OUT", { 1038, y - 6, 32, 18 }, 11, mute);
        g.setColour(ink); g.fillRoundedRectangle(1076, y, 100, 7, 3);
        g.setColour(peaks[i] > 0.95f ? coral : mint); g.fillRoundedRectangle(1076, y, 100.0f * juce::jmin(1.0f, std::sqrt(peaks[i])), 7, 3);
    }
    text(g, "Pitch Reference (drag)", { 1030, 686, 160, 18 }, 12, mute);
    text(g, juce::String(p.get("ref"), 1) + " Hz", { 1030, 708, 160, 26 }, 19, gold, true);
    click({ 1030, 686, 160, 52 }, [this] { dragId = "ref"; dragStart = p.get("ref"); });
    if (overlay != 0) overlayPanel(g);
}

// 1 = settings drawer, 2 = key picker, 3 = presets
void Canvas::overlayPanel(juce::Graphics& g) {
    hits.clear(); knobs.clear();
    g.setColour(juce::Colours::black.withAlpha(0.65f * slide)); g.fillAll();
    click({ 0, 0, 1200, 800 }, [this] { overlay = 0; });
    const R box = overlay == 1 ? R(-420 + 430 * slide, 72, 410, 660) : R(300, 140 + 40 * (1 - slide), 600, 480);
    card(g, box, 18, panel); click(box, [] {});
    auto item = [&](const juce::String& s, R r, bool on, std::function<void()> f) {
        card(g, r, 9, on ? mint : r.contains(mouse) ? panel.brighter(0.4f) : panel.brighter(0.12f));
        text(g, s, r, 15, on ? ink : ice, on); click(r, std::move(f)); };
    text(g, overlay == 1 ? "SETTINGS" : overlay == 2 ? "KEY" : "PRESETS", box.withHeight(52), 20, ice, true);
    const float x = box.getX() + 20, y = box.getY() + 62;
    if (overlay == 2) {
        const int root = (int)p.get("root"), scale = (int)p.get("scale");
        auto pick = [this](int r, int s) { p.undo.beginNewTransaction(); p.set("root", (float)r); p.set("scale", (float)s); overlay = 0; };
        for (int s = 1; s <= 2; ++s)
            for (int i = 0; i < 12; ++i)
                item(juce::String(names[i]) + (s == 1 ? " Major" : " Minor"), { x + 142.0f * (float)(i % 4), y + 54.0f * (float)(i / 4) + 172.0f * (float)(s - 1), 134, 44 },
                     scale == s && root == i, [=] { pick(i, s); });
        item("Chromatic", { x, y + 350, 560, 44 }, scale == 0, [=] { pick(root, 0); });
    } else if (overlay == 3) {
        const char* f[] { "Natural", "Hard Tune", "Gentle", "Trap Vocal", "Pop Polish", "Robot" };
        for (int i = 0; i < 6; ++i) item(f[i], { x + 285.0f * (float)(i % 2), y + 70.0f * (float)(i / 2), 275, 58 }, p.presetName == f[i], [this, i] { p.factory(i); overlay = 0; });
        item("Load preset...", { x, y + 300, 275, 48 }, false, [this] { overlay = 0; file(false); });
        item("Save preset...", { x + 285, y + 300, 275, 48 }, false, [this] { overlay = 0; file(true); });
    } else {
        int row = 0;
        auto setting = [&](const juce::String& label, const char* id, std::vector<std::pair<float, juce::String>> opts) {
            const float v = p.get(id); size_t at = 0;
            for (size_t i = 1; i < opts.size(); ++i) if (std::abs(opts[i].first - v) < std::abs(opts[at].first - v)) at = i;
            const float next = opts[(at + 1) % opts.size()].first;
            item(label + ":  " + opts[at].second, { x, y + 58.0f * (float)row++, 370, 48 }, false, [this, id, next] { p.undo.beginNewTransaction(); p.set(id, next); });
        };
        setting("Engine", "modern", { { 0, "Classic" }, { 1, "Modern HQ" } });
        setting("Formant preserve", "preserve", { { 0, "Off" }, { 1, "On" } });
        setting("MIDI override", "midi", { { 0, "Off" }, { 1, "On" } });
        setting("Voice range", "range", { { 0, "All" }, { 1, "Low" }, { 2, "Mid" }, { 3, "High" } });
        setting("Tracking", "tracking", { { 20, "Strict" }, { 50, "Normal" }, { 80, "Relaxed" } });
        setting("Octave", "octave", { { -1, "-1" }, { 0, "0" }, { 1, "+1" } });
        setting("Detune", "detune", { { -50, "-50 cent" }, { -25, "-25 cent" }, { 0, "0" }, { 25, "+25 cent" }, { 50, "+50 cent" } });
        text(g, "Double-click a knob to reset. Mouse wheel for fine steps.", { x, y + 420, 370, 30 }, 13, mute);
    }
}

void Canvas::mouseDoubleClick(const juce::MouseEvent& e) {
    for (auto& k : knobs) if (k.first.contains(e.position)) {
        auto* prm = p.apvts.getParameter(k.second);
        p.undo.beginNewTransaction(); prm->setValueNotifyingHost(prm->getDefaultValue());
    }
}
void Canvas::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) {
    for (auto& k : knobs) if (k.first.contains(e.position)) {
        auto* prm = p.apvts.getParameter(k.second);
        prm->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, prm->getValue() + (w.deltaY > 0 ? 0.02f : -0.02f)));
    }
}
void Canvas::mouseDown(const juce::MouseEvent& e) {
    for (auto it = hits.rbegin(); it != hits.rend(); ++it)
        if (it->first.contains(e.position)) {
            auto action = it->second; action();
            if (dragId.isNotEmpty()) { p.undo.beginNewTransaction(); p.apvts.getParameter(dragId)->beginChangeGesture(); }
            return;
        }
}
void Canvas::mouseDrag(const juce::MouseEvent& e) {
    if (dragId.isEmpty()) return;
    const auto range = p.apvts.getParameterRange(dragId);
    const float delta = (float)(e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY());
    p.set(dragId, juce::jlimit(range.start, range.end, dragStart + delta * (range.end - range.start) / 250.0f));
}
void Canvas::mouseUp(const juce::MouseEvent&) {
    if (dragId.isNotEmpty()) p.apvts.getParameter(dragId)->endChangeGesture();
    dragId.clear();
}

void Canvas::file(bool save) {
    chooser = std::make_unique<juce::FileChooser>("Preset", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.mtune");
    const int flags = save ? (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting)
                           : juce::FileBrowserComponent::openMode;
    chooser->launchAsync(flags | juce::FileBrowserComponent::canSelectFiles, [this, save](const juce::FileChooser& fc) {
        auto f = fc.getResult(); if (f == juce::File()) return;
        if (save) { f = f.withFileExtension("mtune"); if (auto x = p.apvts.copyState().createXml()) x->writeTo(f); }
        else if (auto x = juce::parseXML(f)) {
            if (! x->hasTagName(p.apvts.state.getType())) return;
            p.undo.beginNewTransaction(); p.apvts.replaceState(juce::ValueTree::fromXml(*x));
        }
        p.presetName = f.getFileNameWithoutExtension();
    });
}
