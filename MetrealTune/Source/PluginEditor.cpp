#include "PluginEditor.h"
using juce::Colour; using R = juce::Rectangle<float>;
static const Colour violet { 0xff9b6cff }, lav { 0xffc7b5ff }, pink { 0xffff4f9a }, cyan { 0xff45d9ff }, amber { 0xffffa53d }, grey { 0xff8d8a99 };
static const char* names[] { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" };

TuneEditor::TuneEditor(TuneProcessor& p) : AudioProcessorEditor(p), canvas(p) {
    addAndMakeVisible(canvas); canvas.setBounds(0, 0, 1200, 800);
    setResizable(true, true); setResizeLimits(720, 480, 1800, 1200);
    getConstrainer()->setFixedAspectRatio(1.5);
    setSize(960, 640);
}
Canvas::Canvas(TuneProcessor& pr) : p(pr) { startTimerHz(30); }
void Canvas::timerCallback() {
    Frame f;
    while (p.telemetry.pop(f)) { std::move(history.begin() + 1, history.end(), history.begin()); history.back() = f; }
    repaint();
}

void Canvas::paint(juce::Graphics& g) {
    hits.clear();
    auto text = [&](const juce::String& s, R r, float size, Colour c, int just = juce::Justification::centred, bool bold = false) {
        g.setColour(c); g.setFont(juce::Font(juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain))); g.drawText(s, r, just); };
    auto pill = [&](const juce::String& s, R r, bool on, Colour c, std::function<void()> f) {
        const float rad = r.getHeight() / 2; const Colour base = on ? c : Colour(0xff2b2935);
        g.setColour(juce::Colours::black.withAlpha(0.45f)); g.fillRoundedRectangle(r.translated(0, 3), rad);
        g.setGradientFill({ base.brighter(0.35f), 0, r.getY(), base.darker(0.25f), 0, r.getBottom(), false }); g.fillRoundedRectangle(r, rad);
        g.setColour(juce::Colours::white.withAlpha(0.16f)); g.drawRoundedRectangle(r.reduced(0.7f), rad, 1);
        text(s, r, 14, on ? Colour(0xff15121c) : grey, juce::Justification::centred, on); click(r, std::move(f)); };
    auto arc = [&](float cx, float cy, float rad, float from, float to, Colour c, float w) {
        juce::Path a; a.addCentredArc(cx, cy, rad, rad, 0, from, to, true);
        g.setColour(c); g.strokePath(a, juce::PathStrokeType(w)); };
    auto choose = [this](const char* id, float v) { p.undo.beginNewTransaction(); p.set(id, v); };

    g.setGradientFill({ Colour(0xff211f2b), 430, 260, Colour(0xff0b0a0f), 1150, 800, true }); g.fillAll();
    juce::Path sweep; sweep.addQuadrilateral(760, 60, 1200, 60, 1200, 530, 520, 530);
    g.setColour(Colour(0xff1c1d27)); g.fillPath(sweep);

    // ---- top bar
    g.setGradientFill({ Colour(0xff292733), 0, 0, Colour(0xff0e0d12), 0, 60, false }); g.fillRect(0, 0, 1200, 60);
    g.setGradientFill({ Colour(0xffe8e8ee), 14, 12, Colour(0xff55545e), 50, 48, false }); g.fillRect(14, 12, 36, 36);
    text("M", { 14, 12, 36, 36 }, 24, Colour(0xff15141a), juce::Justification::centred, true);
    g.setColour(grey); for (int i = 0; i < 3; ++i) g.fillRect(68.0f, 22.0f + 7.0f * (float)i, 22.0f, 2.0f);
    click({ 62, 14, 34, 32 }, [this] { menu(); });
    pill("~  " + p.presetName, { 108, 16, 220, 28 }, false, violet, [this] { presetMenu(); });
    text(juce::String::charToString(0x25B2), { 334, 14, 26, 16 }, 11, grey); text(juce::String::charToString(0x25BC), { 334, 31, 26, 16 }, 11, grey);
    click({ 334, 14, 26, 16 }, [this] { p.factory(0); }); click({ 334, 31, 26, 16 }, [this] { p.factory(1); });
    g.setColour(grey); g.drawRect(R(370, 20, 20, 20), 2); g.fillRect(374, 20, 12, 7); click({ 366, 16, 28, 28 }, [this] { file(true); });
    text("Metreal Tune", { 400, 0, 400, 60 }, 28, juce::Colours::white, juce::Justification::centred, true);
    auto top = [&](const juce::String& s, float x, float w, bool on, std::function<void()> f) {
        text(s, { x, 14, w, 32 }, 15, on ? violet : grey); click({ x, 14, w, 32 }, std::move(f)); };
    top("Undo", 850, 50, false, [this] { p.undo.undo(); });
    top("Redo", 904, 50, false, [this] { p.undo.redo(); });
    top("Byp", 964, 40, p.get("bypass") > 0.5f, [=] { choose("bypass", p.get("bypass") > 0.5f ? 0.f : 1.f); });
    top("A", 1020, 22, p.ab == 0, [this] { p.selectAB(0); });
    top(">", 1044, 20, false, [this] { p.copyAB(); });
    top("B", 1066, 22, p.ab == 1, [this] { p.selectAB(1); });
    top("Info", 1130, 50, false, [this] { menu(); });

    // ---- left rail
    g.setColour(Colour(0xff0e0d12)); g.fillRect(0, 60, 58, 470);
    g.setColour(lav); for (int i = 0; i < 4; ++i) g.fillRect(17.0f + 14.0f * (float)(i % 2), 80.0f + 14.0f * (float)(i / 2), 10.0f, 10.0f);
    for (int i = 0; i < 4; ++i) {
        const float y = 150.0f + 70.0f * (float)i;
        g.setColour(p.slot == i ? cyan : Colour(0xff285a78)); g.fillRect(20.0f, y, 18.0f, 3.0f);
        text(juce::String(i + 1), { 10, y + 8, 38, 30 }, 20, p.slot == i ? juce::Colours::white : grey);
        click({ 6, y, 46, 42 }, [this, i] { p.selectSlot(i); });
    }
    g.setColour(grey); g.drawEllipse(21, 480, 16, 16, 2);

    // ---- orbital visualiser
    const float cx = 430, cy = 295, level = juce::jmin(1.0f, p.inLevel.load() * 2.0f);
    const float spin = (float)(juce::Time::getMillisecondCounter() % 60000) / 60000.0f * 6.2832f;
    juce::Random rnd(7);
    for (int i = 0; i < 900; ++i) {
        const float a = rnd.nextFloat() * 6.2832f + spin, d = 140 + std::pow(rnd.nextFloat(), 2.0f) * (65 + 25 * level);
        g.setColour((i % 3 == 0 ? cyan : lav).withAlpha(0.15f + 0.5f * rnd.nextFloat()));
        g.fillEllipse(cx + d * std::cos(a), cy + d * std::sin(a), 2, 2);
    }
    for (int i = 4; i > 0; --i) { g.setColour(violet.withAlpha(0.08f)); g.drawEllipse(cx - 122, cy - 122, 244, 244, 5.0f * (float)i); }
    g.setColour(lav); g.drawEllipse(cx - 122, cy - 122, 244, 244, 3);
    auto nebula = [&](float x, float y, float r, Colour c) {
        g.setGradientFill({ c.withAlpha(0.65f), x, y, c.withAlpha(0.0f), x + r, y, true }); g.fillEllipse(x - r, y - r, 2 * r, 2 * r); };
    nebula(cx - 30, cy + 15, 95, cyan); nebula(cx + 30, cy - 15, 100, pink); nebula(cx, cy, 80 + 20 * level, violet);
    juce::Path bolt; bolt.startNewSubPath(cx + 14, cy - 58); bolt.lineTo(cx - 30, cy + 8); bolt.lineTo(cx - 2, cy + 8);
    bolt.lineTo(cx - 16, cy + 58); bolt.lineTo(cx + 32, cy - 12); bolt.lineTo(cx + 4, cy - 12); bolt.closeSubPath();
    g.setGradientFill({ pink, cx, cy - 58, violet, cx, cy + 58, false }); g.fillPath(bolt);
    g.setColour(juce::Colours::white.withAlpha(0.8f)); g.strokePath(bolt, juce::PathStrokeType(1.5f));

    // ---- gauges
    auto gauge = [&](float x, float y, float r, const char* id, const char* label, float lo, float hi, int decimals) {
        const float v = p.get(id), t = (v - lo) / (hi - lo), a0 = -2.4f, a1 = 2.4f;
        for (int i = 8; i > 0; --i) { g.setColour(juce::Colours::black.withAlpha(0.07f)); const float e = r + 14 + (float)i * 2; g.fillEllipse(x - e, y - e + 8, 2 * e, 2 * e); }
        g.setGradientFill({ Colour(0xff4a4758), x - r, y - r, Colour(0xff0c0b10), x + r, y + r, false }); g.fillEllipse(x - r - 14, y - r - 14, 2 * r + 28, 2 * r + 28);
        g.setGradientFill({ Colour(0xff34313f), x - r * 0.4f, y - r * 0.6f, Colour(0xff100f15), x + r * 0.7f, y + r, true }); g.fillEllipse(x - r, y - r, 2 * r, 2 * r);
        g.setColour(juce::Colours::white.withAlpha(0.14f)); g.drawEllipse(x - r + 1, y - r + 1, 2 * r - 2, 2 * r - 2, 1.2f);
        for (int i = 0; i < 24; ++i) { const float s = a0 + (a1 - a0) * (float)i / 24.0f; arc(x, y, r + 7, s, s + 0.14f, pink.withAlpha(0.8f), 5); }
        arc(x, y, r - 6, a0, a1, lav.withAlpha(0.2f), 5);
        g.setGradientFill({ cyan, x - r, y, violet, x + r, y, false });
        juce::Path pa; pa.addCentredArc(x, y, r - 6, r - 6, 0, a0, a0 + (a1 - a0) * t, true); g.strokePath(pa, juce::PathStrokeType(5));
        g.setColour(violet.withAlpha(0.22f)); g.strokePath(pa, juce::PathStrokeType(13));
        const float an = a0 + (a1 - a0) * t, px = x + (r - 6) * std::sin(an), py = y - (r - 6) * std::cos(an);
        g.setColour(juce::Colours::white); g.fillEllipse(px - 4, py - 4, 8, 8);
        text(juce::String(v, decimals), { x - r, y - r * 0.45f, 2 * r, r * 0.6f }, r * 0.46f, juce::Colours::white, juce::Justification::centred, true);
        text(label, { x - r, y + r * 0.2f, 2 * r, 20 }, 15, grey);
        click({ x - r, y - r, 2 * r, 2 * r }, [this, id] { dragId = id; dragStart = p.get(id); });
    };
    gauge(805, 190, 92, "speed", "Speed", -10, 10, 1);
    gauge(1070, 170, 52, "sustain", "Sustain", 0, 100, 0);
    gauge(1015, 390, 92, "amount", "Amount", 0, 100, 0);
    gauge(725, 440, 46, "flex", "Flex", 0, 100, 0);

    // ---- control strip
    g.setGradientFill({ Colour(0xff24222d), 0, 530, Colour(0xff0c0b10), 0, 580, false }); g.fillRect(0, 530, 1200, 50);
    g.setColour(juce::Colours::white.withAlpha(0.09f)); g.fillRect(0, 530, 1200, 1);
    text("Select", { 70, 540, 60, 30 }, 14, grey);
    const char* sel[] { "Note", "Major Hold", "Minor Hold" };
    for (int i = 0; i < 3; ++i) pill(sel[i], { 135.0f + 108.0f * (float)i, 541, 100, 28 }, (int)p.get("select") == i, violet, [=] { choose("select", (float)i); });
    const char* st[] { "None", "Short", "Mid", "Long" };
    for (int i = 0; i < 4; ++i) pill(st[i], { 495.0f + 72.0f * (float)i, 541, 66, 28 }, (int)p.get("stab") == i, amber, [=] { choose("stab", (float)i); });
    pill("Note Stabilizer", { 800, 541, 140, 28 }, p.get("stabon") > 0.5f, amber, [=] { choose("stabon", p.get("stabon") > 0.5f ? 0.f : 1.f); });
    const bool low = p.get("low") > 0.5f;
    text("Low Latency", { 1000, 540, 110, 30 }, 14, grey);
    g.setColour(low ? amber : Colour(0xff35323f)); g.fillRoundedRectangle(1120, 543, 50, 24, 12);
    g.setColour(juce::Colours::white); g.fillEllipse(low ? 1148.0f : 1122.0f, 545, 20, 20);
    click({ 1115, 540, 60, 30 }, [=] { choose("low", low ? 0.f : 1.f); });

    // ---- left readouts
    text("Input", { 20, 590, 60, 18 }, 11, grey); text("Output", { 80, 590, 60, 18 }, 11, grey);
    g.setColour(cyan); g.fillRect(25.0f, 610.0f, 50.0f * juce::jmin(1.0f, p.inLevel.load()), 3.0f);
    g.setColour(violet); g.fillRect(85.0f, 610.0f, 50.0f * juce::jmin(1.0f, p.outLevel.load()), 3.0f);
    text("Tone Volume", { 20, 620, 120, 18 }, 12, grey);
    g.setColour(Colour(0xff35323f)); g.fillRect(25, 645, 110, 4);
    g.setColour(Colour(0xffff6b5e)); g.fillEllipse(19 + 1.1f * p.get("tone"), 641, 12, 12);
    click({ 20, 636, 125, 22 }, [this] { dragId = "tone"; dragStart = p.get("tone"); });
    const int root = (int)p.get("root"), scale = (int)p.get("scale");
    const char* scales[] { "chromatic", "major", "minor", "custom" };
    text(names[root], { 20, 660, 120, 60 }, 56, juce::Colours::white, juce::Justification::centred, true);
    text(juce::String(scales[scale]) + "  " + juce::String::charToString(0x25BC), { 20, 718, 120, 18 }, 13, grey);
    click({ 20, 660, 120, 78 }, [this] { keyMenu(); });
    pill(juce::String(scales[scale]).replaceSection(0, 1, juce::String(scales[scale]).substring(0, 1).toUpperCase()) + "  <>",
         { 20, 752, 120, 28 }, false, violet, [=] { choose("scale", (float)((scale + 1) % 4)); });

    // ---- heatmap strip and keyboard
    g.setColour(Colour(0xff08070b)); g.fillRect(165, 590, 850, 46);
    for (int i = 0; i < 120; ++i) {
        const float x = 165.0f + 850.0f * (float)i / 120.0f;
        auto dot = [&](float note, Colour c, float y) {
            if (note < 0) return;
            g.setColour(c); g.fillRect(x, y + 18.0f - 1.5f * std::fmod(note, 12.0f), 6.0f, 3.0f); };
        dot(history[(size_t)i].in, violet.withAlpha(0.55f), 592); dot(history[(size_t)i].out, pink, 614);
    }
    unsigned mask = 0;
    if (scale == 3) { for (int i = 0; i < 12; ++i) if (p.get(noteIds[i]) > 0.5f) mask |= 1u << i; }
    else mask = ScaleEngine::mask(scale, root);
    const float out = p.outNote.load(); const int lit = out < 0 ? -1 : ((int)std::lround(out) % 12 + 12) % 12;
    for (int i = 0; i < 12; ++i) {
        const bool black = juce::String(names[i]).containsChar('#'), on = (mask >> i) & 1u;
        const R k(165.0f + 71.0f * (float)i, 644, 68, black ? 100.0f : 140.0f);
        g.setColour(juce::Colours::black.withAlpha(0.6f)); g.fillRoundedRectangle(k.translated(0, 6), 7);
        Colour c = black ? Colour(on ? 0xff3b2b63 : 0xff17151d) : Colour(on ? 0xffb6a0f5 : 0xff4a4757);
        if (i == lit) c = pink;
        g.setGradientFill({ c.brighter(0.25f), k.getX(), k.getY(), c.darker(0.3f), k.getX(), k.getBottom(), false });
        g.fillRoundedRectangle(k, 7);
        g.setColour(juce::Colours::white.withAlpha(0.2f)); g.fillRoundedRectangle(k.reduced(5, 4).withHeight(k.getHeight() * 0.3f), 5);
        g.setColour(c.darker(0.7f)); g.fillRoundedRectangle(k.withTop(k.getBottom() - 6), 3);
        if (on && (i == 4 || i == 6 || i == 8)) { g.setColour(violet.withAlpha(0.35f)); g.drawRoundedRectangle(k.expanded(1), 6, 3); }
        text(names[i], k.withTrimmedTop(k.getHeight() - 28), 14, black ? lav : Colour(0xff1b1724), juce::Justification::centred, true);
        click(k, [=] {
            const int select = (int)p.get("select");
            p.undo.beginNewTransaction();
            if (select == 0) {
                for (int n = 0; n < 12; ++n) p.set(noteIds[n], (float)((mask >> n) & 1u));
                p.set(noteIds[i], on ? 0.f : 1.f); p.set("scale", 3);
            } else { p.set("root", (float)i); p.set("scale", (float)select); }
        });
    }

    // ---- right readouts
    text("In/Out HeatMaps", { 1030, 592, 150, 20 }, 13, grey);
    const float in = p.inNote.load();
    auto name = [](float n) { return n < 0 ? juce::String("-") : juce::String(names[((int)std::lround(n) % 12 + 12) % 12]) + juce::String((int)std::lround(n) / 12 - 1); };
    text("Detected Notes", { 1030, 622, 150, 20 }, 13, grey);
    text(name(in) + "  >  " + name(out), { 1030, 642, 150, 26 }, 18, lav, juce::Justification::centred, true);
    pill("Global Bypass", { 1040, 685, 130, 28 }, p.get("bypass") > 0.5f, pink, [=] { choose("bypass", p.get("bypass") > 0.5f ? 0.f : 1.f); });
    text("Pitch Reference", { 1030, 728, 150, 18 }, 12, grey);
    text(juce::String((int)p.get("detune")) + "cts  " + juce::String(p.get("ref"), 1) + "Hz", { 1030, 748, 150, 24 }, 16, juce::Colours::white);
    click({ 1030, 728, 150, 46 }, [this] { dragId = "ref"; dragStart = p.get("ref"); });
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

void Canvas::menu() {
    juce::PopupMenu m;
    auto toggle = [&](const juce::String& label, const char* id) {
        m.addItem(label, true, p.get(id) > 0.5f, [this, id] { p.set(id, p.get(id) > 0.5f ? 0.f : 1.f); }); };
    toggle("Modern / HQ (off = Classic)", "modern"); toggle("Formant preserve", "preserve"); toggle("MIDI note override", "midi");
    auto sub = [&](const juce::String& label, const char* id, std::initializer_list<std::pair<float, const char*>> items) {
        juce::PopupMenu s;
        for (auto& it : items) { const float v = it.first; s.addItem(it.second, true, std::abs(p.get(id) - v) < 0.01f, [this, id, v] { p.set(id, v); }); }
        m.addSubMenu(label, s); };
    sub("Voice range", "range", { { 0, "All" }, { 1, "Low" }, { 2, "Mid" }, { 3, "High" } });
    sub("Tracking", "tracking", { { 20, "Strict" }, { 50, "Normal" }, { 80, "Relaxed" } });
    sub("Formant shift", "formant", { { -4, "-4" }, { -2, "-2" }, { 0, "0" }, { 2, "+2" }, { 4, "+4" } });
    sub("Octave", "octave", { { -1, "-1" }, { 0, "0" }, { 1, "+1" } });
    sub("Detune", "detune", { { -50, "-50 cts" }, { -25, "-25 cts" }, { 0, "0" }, { 25, "+25 cts" }, { 50, "+50 cts" } });
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMousePosition());
}
void Canvas::keyMenu() {
    juce::PopupMenu m;
    const int root = (int)p.get("root"), scale = (int)p.get("scale");
    auto choose = [this](int r, int s) { p.undo.beginNewTransaction(); if (r >= 0) p.set("root", (float)r); p.set("scale", (float)s); };
    m.addItem("Chromatic", true, scale == 0, [choose] { choose(-1, 0); });
    m.addSeparator();
    for (int s = 1; s <= 2; ++s) {
        juce::PopupMenu keys;
        for (int i = 0; i < 12; ++i)
            keys.addItem(juce::String(names[i]) + (s == 1 ? " Major" : " Minor"), true, scale == s && root == i, [choose, i, s] { choose(i, s); });
        m.addSubMenu(s == 1 ? "Major" : "Minor", keys);
    }
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMousePosition());
}
void Canvas::presetMenu() {
    juce::PopupMenu m;
    const char* f[] { "Natural", "Hard Tune", "Gentle" };
    for (int i = 0; i < 3; ++i) m.addItem(f[i], [this, i] { p.factory(i); });
    m.addSeparator(); m.addItem("Load...", [this] { file(false); }); m.addItem("Save...", [this] { file(true); });
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMousePosition());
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
