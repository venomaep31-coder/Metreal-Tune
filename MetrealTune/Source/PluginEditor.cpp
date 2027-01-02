#include "PluginEditor.h"
using juce::Colour; using R = juce::Rectangle<float>;
static const Colour cyan { 0xff4fe3ff }, violet { 0xffa77bff }, pink { 0xffff6fd8 }, ice { 0xffeef2f8 }, mute { 0xff9aa2b1 }, dark { 0xff0e1116 }, body { 0xff2b2f37 };
static const char* names[] { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" };
static const char* presets[] { "Natural", "Hard Tune", "Gentle", "Trap Vocal", "Pop Polish", "Robot" };
// slow drift between cyan, violet and pink only
static Colour neon(float t) { const float v = 1.0f + std::sin(t); return v < 1.0f ? cyan.interpolatedWith(violet, v) : violet.interpolatedWith(pink, v - 1.0f); }
static void text(juce::Graphics& g, const juce::String& s, R r, float size, Colour c, bool bold = true) {
    g.setColour(c); g.setFont(juce::Font(juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain)));
    g.drawText(s, r, juce::Justification::centred);
}
static void card(juce::Graphics& g, R r, float rad, Colour base) {
    juce::Path p; p.addRoundedRectangle(r, rad);
    juce::DropShadow(juce::Colours::black.withAlpha(0.65f), 12, { 0, 5 }).drawForPath(g, p);
    g.setGradientFill({ base.brighter(0.22f), 0, r.getY(), base.darker(0.35f), 0, r.getBottom(), false }); g.fillPath(p);
    g.setColour(juce::Colours::white.withAlpha(0.11f)); g.drawRoundedRectangle(r.reduced(0.8f), rad, 1.1f);
}
static void bloom(juce::Graphics& g, const juce::Path& p, Colour c, float w) {
    const float widths[] { w * 5.0f, w * 2.6f, w }, alpha[] { 0.08f, 0.2f, 1.0f };
    for (int i = 0; i < 3; ++i) { g.setColour(c.withAlpha(alpha[i])); g.strokePath(p, juce::PathStrokeType(widths[i])); }
}
static juce::Image makePlate() {   // graphite faceplate, rendered at 3x for 4K
    juce::Image im(juce::Image::ARGB, 3600, 2400, true); juce::Graphics g(im); g.addTransform(juce::AffineTransform::scale(3.0f));
    g.setGradientFill({ Colour(0xff2a2e36), 600, 100, Colour(0xff121419), 600, 800, false }); g.fillAll();
    juce::Random rnd(5);
    for (int i = 0; i < 14000; ++i) { g.setColour((rnd.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha(0.05f));
        g.fillRect(rnd.nextFloat() * 1200, rnd.nextFloat() * 800, 1.0f, 1.0f); }
    return im;
}
TuneEditor::TuneEditor(TuneProcessor& p) : AudioProcessorEditor(p), canvas(p) {
    addAndMakeVisible(canvas); canvas.setBounds(0, 0, 1200, 800);
    setResizable(true, true); setResizeLimits(720, 480, 2400, 1600);
    getConstrainer()->setFixedAspectRatio(1.5); setSize(1200, 800);
}
Canvas::Canvas(TuneProcessor& pr) : p(pr) { setOpaque(true); startTimerHz(45); }
void Canvas::timerCallback() {
    Frame f;
    while (p.telemetry.pop(f)) { std::move(history.begin() + 1, history.end(), history.begin()); history.back() = f; }
    energy += 0.2f * (juce::jmin(1.0f, p.inLevel.load() * 2.5f) - energy);
    phase += 0.01f; slide += 0.22f * (1.0f - slide);
    const float out = p.outNote.load();
    for (auto& v : glow) v *= 0.86f;
    if (out >= 0) glow[(size_t)(((int)std::lround(out) % 12 + 12) % 12)] = 1.0f;
    repaint();
}
void Canvas::paint(juce::Graphics& g) {
    hits.clear(); knobs.clear();
    auto choose = [this](const char* id, float v) { p.undo.beginNewTransaction(); p.set(id, v); };
    auto button = [&](const juce::String& s, R r, bool on, Colour c, std::function<void()> f) {
        const bool over = overlay == 0 && r.contains(mouse);
        card(g, r, 7, on ? dark : over ? body.brighter(0.25f) : body);
        if (on) { g.setColour(c.withAlpha(0.25f)); g.fillEllipse(r.getX() + 5, r.getCentreY() - 8, 16, 16);
                  g.setColour(c); g.fillEllipse(r.getX() + 9, r.getCentreY() - 4, 8, 8); }
        text(g, s, on ? r.withTrimmedLeft(16) : r, 14, ice); click(r, std::move(f)); };
    if (! plate.isValid()) plate = makePlate();
    g.drawImage(plate, R(0, 0, 1200, 800));
    const Colour fx = neon(phase * 0.7f), fx2 = neon(phase * 0.7f + 2.0f);

    // ---- header
    card(g, { 8, 12, 1184, 52 }, 9, body);
    button("Menu", { 21, 21, 74, 34 }, false, cyan, [this] { open(1); });
    button(p.presetName, { 106, 21, 231, 34 }, false, cyan, [this] { open(3); });
    text(g, "METREAL", { 458, 12, 170, 52 }, 28, ice); text(g, "TUNE", { 628, 12, 100, 52 }, 28, fx);
    button("Undo", { 810, 21, 66, 34 }, false, cyan, [this] { p.undo.undo(); });
    button("Redo", { 884, 21, 66, 34 }, false, cyan, [this] { p.undo.redo(); });
    button("A", { 973, 21, 37, 34 }, p.ab == 0, violet, [this] { p.selectAB(0); });
    button(">", { 1015, 21, 30, 34 }, false, cyan, [this] { p.copyAB(); });
    button("B", { 1050, 21, 38, 34 }, p.ab == 1, violet, [this] { p.selectAB(1); });
    const bool byp = p.get("bypass") > 0.5f;
    button("Bypass", { 1101, 21, 78, 34 }, byp, pink, [=] { choose("bypass", byp ? 0.f : 1.f); });

    // ---- preset bar and display
    int current = -1; for (int i = 0; i < 6; ++i) if (p.presetName == presets[i]) current = i;
    button(p.presetName + "  /  Factory", { 244, 82, 296, 34 }, false, cyan, [this] { open(3); });
    button("<", { 545, 82, 24, 34 }, false, cyan, [=] { p.factory(current <= 0 ? 5 : current - 1); });
    button(">", { 572, 82, 24, 34 }, false, cyan, [=] { p.factory((current + 1) % 6); });
    card(g, { 150, 132, 446, 336 }, 14, dark);
    card(g, { 20, 121, 336, 336 }, 168, Colour(0xff23272f));
    const float cx = 188, cy = 289;
    g.setColour(dark); g.fillEllipse(cx - 146, cy - 146, 292, 292);
    g.setGradientFill({ fx.withAlpha(0.25f + 0.3f * energy), cx, cy, fx.withAlpha(0.0f), cx + 140, cy, true }); g.fillEllipse(cx - 140, cy - 140, 280, 280);
    for (int ring = 0; ring < 3; ++ring) {
        juce::Path path; const float base = 78.0f + 24.0f * (float)ring;
        for (int i = 0; i <= 120; ++i) {
            const float a = (float)i * 6.2832f / 120.0f, rr = base + std::sin(a * (float)(5 + ring) + phase * (3.0f + (float)ring)) * (1.0f + 11.0f * energy);
            const float x = cx + rr * std::sin(a), y = cy - rr * std::cos(a);
            if (i == 0) path.startNewSubPath(x, y); else path.lineTo(x, y);
        }
        bloom(g, path, neon(phase * 0.7f + 1.3f * (float)ring), ring == 1 ? 3.0f : 1.4f);
    }
    juce::Random rnd(9);
    for (int i = 0; i < 260; ++i) { const float a = rnd.nextFloat() * 6.2832f + phase * 0.25f, d = 100 + rnd.nextFloat() * (34 + 14 * energy);
        g.setColour(fx2.withAlpha(0.15f + 0.6f * rnd.nextFloat())); g.fillEllipse(cx + d * std::cos(a), cy + d * std::sin(a), 1.8f, 1.8f); }
    juce::Path bolt;
    bolt.startNewSubPath(cx + 8, cy - 30); bolt.lineTo(cx - 16, cy + 5); bolt.lineTo(cx - 1, cy + 5); bolt.lineTo(cx - 8, cy + 30); bolt.lineTo(cx + 17, cy - 6); bolt.lineTo(cx + 2, cy - 6); bolt.closeSubPath();
    g.setGradientFill({ cyan, cx - 16, cy + 30, pink, cx + 16, cy - 30, false }); g.fillPath(bolt);
    juce::Path wave;
    for (int i = 0; i <= 110; ++i) { const float x = 358.0f + 2.1f * (float)i, y = 188.0f + std::sin((float)i * 0.42f + phase * 14.0f) * std::sin((float)i * 0.09f + phase * 3.0f) * (4.0f + 24.0f * energy);
        if (i == 0) wave.startNewSubPath(x, y); else wave.lineTo(x, y); }
    bloom(g, wave, cyan, 1.4f);
    const float in = p.inNote.load(), out = p.outNote.load();
    auto name = [](float n) { return n < 0 ? juce::String("--") : juce::String(names[((int)std::lround(n) % 12 + 12) % 12]); };
    text(g, name(out), { 372, 232, 200, 110 }, 96, fx.withAlpha(0.25f)); text(g, name(out), { 370, 230, 200, 110 }, 94, ice);
    const float cents = in < 0 ? 0.0f : (in - std::round(in)) * 100.0f;
    needle += 0.2f * (cents - needle);
    for (int i = -12; i <= 12; ++i) { const bool near = std::abs((float)i * 4.17f - needle) < 3.0f;
        g.setColour(near ? cyan : violet.withAlpha(std::abs(i) < 6 ? 0.8f : 0.3f));
        g.fillRoundedRectangle(469.0f + 8.0f * (float)i, near ? 366.0f : 376.0f, near ? 4.0f : 2.0f, near ? 50.0f : 32.0f, 1.0f); }
    text(g, "-50", { 355, 420, 40, 18 }, 13, mute); text(g, "CENTS", { 435, 420, 70, 18 }, 13, mute); text(g, "+50", { 545, 420, 40, 18 }, 13, mute);
    for (int i = 0; i < 4; ++i) button(juce::String(i + 1), { 14, 392.0f + 23.0f * (float)i, 38, 20 }, p.slot == i, fx, [this, i] { p.selectSlot(i); });

    // ---- knobs
    auto knob = [&](float x, float y, float r, const juce::String& id, const juce::String& label, Colour c) {
        const auto range = p.apvts.getParameterRange(id);
        const float v = p.apvts.getRawParameterValue(id)->load();
        auto& s = shown.try_emplace(id, range.start).first->second; s += 0.25f * (v - s);
        const float a = -2.4f + 4.8f * (s - range.start) / (range.end - range.start);
        for (int i = 0; i <= 28; ++i) { const float q = -2.4f + 4.8f * (float)i / 28.0f;
            g.setColour(mute.withAlpha(0.45f)); g.drawLine(x + (r + 9) * std::sin(q), y - (r + 9) * std::cos(q), x + (r + 15) * std::sin(q), y - (r + 15) * std::cos(q), 1.4f); }
        juce::Path arc; arc.addCentredArc(x, y, r + 4, r + 4, 0, -2.4f, juce::jmax(a, -2.39f), true);
        card(g, { x - r, y - r, 2 * r, 2 * r }, r, Colour(0xff30343d));
        bloom(g, arc, c, 2.6f);
        const float cap = r * 0.72f;
        for (int i = 0; i < 90; ++i) { const float q = (float)i * 6.2832f / 90.0f;
            juce::Path w; w.addPieSegment(x - cap, y - cap, 2 * cap, 2 * cap, q, q + 0.08f, 0);
            g.setColour(Colour(0xff3a3e47).interpolatedWith(Colour(0xffaeb3be), std::pow(std::abs(std::cos(q + 0.6f)), 4.0f))); g.fillPath(w); }
        g.setColour(juce::Colours::black.withAlpha(0.5f)); g.drawEllipse(x - cap, y - cap, 2 * cap, 2 * cap, 2);
        juce::Path pointer; pointer.startNewSubPath(x + cap * 0.4f * std::sin(a), y - cap * 0.4f * std::cos(a)); pointer.lineTo(x + cap * 0.92f * std::sin(a), y - cap * 0.92f * std::cos(a));
        bloom(g, pointer, c, 3.5f);
        const R lcd(x - 36, y + r + 22, 72, 22);
        card(g, lcd, 4, dark); text(g, juce::String(v, id == "speed" ? 1 : 0), lcd, 15, c);
        text(g, label, { x - 80, y - r - 38, 160, 18 }, 13, ice);
        knobs.push_back({ { x - r, y - r, 2 * r, 2 * r }, id });
        click({ x - r, y - r, 2 * r, 2 * r }, [this, id] { dragId = id; dragStart = p.apvts.getRawParameterValue(id)->load(); });
    };
    knob(700, 188, 66, "speed", "RETUNE SPEED", cyan);
    knob(875, 180, 44, "sustain", "SUSTAIN", violet);
    knob(1056, 188, 66, "amount", "AMOUNT", pink);
    knob(649, 394, 44, "flex", "FLEX", cyan);
    knob(801, 394, 44, "vibrato", "VIBRATO", neon(phase * 0.7f + 1.0f));
    knob(950, 394, 44, "formant", "FORMANT", cyan);
    knob(1101, 394, 44, "tone", "TONE VOLUME", violet);
    const float peaks[] { p.inLevel.load(), p.outLevel.load() };
    for (int m = 0; m < 2; ++m) for (int i = 0; i < 28; ++i) {
        const bool lit = (float)i / 28.0f < std::sqrt(peaks[m]);
        g.setColour(lit ? (i > 22 ? pink : i > 15 ? violet : cyan) : Colour(0xff1b1f27));
        g.fillRect(1163.0f + 14.0f * (float)m, 270.0f - 5.4f * (float)i, 9.0f, 3.6f); }

    // ---- strip
    card(g, { 8, 488, 1184, 52 }, 9, body);
    const char* sel[] { "Note", "Major Hold", "Minor Hold" };
    for (int i = 0; i < 3; ++i) button(sel[i], { 22.0f + 112.0f * (float)i, 497, 106, 34 }, (int)p.get("select") == i, cyan, [=] { choose("select", (float)i); });
    const char* st[] { "None", "Short", "Mid", "Long" };
    for (int i = 0; i < 4; ++i) button(st[i], { 398.0f + 77.0f * (float)i, 497, 72, 34 }, (int)p.get("stab") == i, violet, [=] { choose("stab", (float)i); });
    const bool son = p.get("stabon") > 0.5f, low = p.get("low") > 0.5f;
    button("Note Stabilizer", { 720, 497, 152, 34 }, son, violet, [=] { choose("stabon", son ? 0.f : 1.f); });
    button("Low Latency", { 1042, 497, 136, 34 }, low, pink, [=] { choose("low", low ? 0.f : 1.f); });

    // ---- key box
    const int root = (int)p.get("root"), scale = (int)p.get("scale"), range = (int)p.get("range");
    const char* scales[] { "Chromatic", "Major", "Minor", "Custom" };
    const char* ranges[] { "All voices", "Low voice", "Mid voice", "High voice" };
    button("", { 15, 553, 136, 226 }, false, cyan, [this] { open(2); });
    text(g, names[root], { 15, 576, 136, 82 }, 66, fx.interpolatedWith(ice, 0.5f)); text(g, scales[scale], { 15, 668, 136, 26 }, 17, ice);
    button(ranges[range], { 27, 730, 112, 32 }, false, cyan, [=] { choose("range", (float)((range + 1) % 4)); });

    // ---- note pills and piano
    unsigned mask = 0;
    if (scale == 3) { for (int i = 0; i < 12; ++i) if (p.get(noteIds[i]) > 0.5f) mask |= 1u << i; }
    else mask = ScaleEngine::mask(scale, root);
    card(g, { 164, 553, 852, 54 }, 8, dark);
    card(g, { 164, 615, 852, 168 }, 8, dark);
    const int sounding = out < 0 ? -1 : (int)std::lround(out);
    for (int pass = 0; pass < 2; ++pass) {
        int white = 0;
        for (int note = 36; note < 72; ++note) {
            const int i = note % 12;
            const bool black = juce::String(names[i]).containsChar('#'), on = (mask >> i) & 1u;
            const float x = 165.0f + 40.4f * (float)white;
            if (! black) ++white;
            if (black != (pass == 1)) continue;
            const R k = black ? R(x - 12.5f, 620, 25, 98) : R(x, 620, 39.2f, 158);
            const bool down = note == sounding;
            const Colour led = neon(phase * 0.7f + (float)white * 0.22f);
            const Colour top = down ? led : Colour(black ? 0xff3b3f48 : 0xfff4f5f8), foot = down ? led.darker(0.4f) : Colour(black ? 0xff0b0c0f : 0xffc9ccd4);
            g.setGradientFill({ top, 0, k.getY(), foot, 0, k.getBottom(), false }); g.fillRoundedRectangle(k, 3.5f);
            if (on) { g.setColour(led); g.fillRect(k.getX() + 2, k.getY(), k.getWidth() - 4, 4.0f); g.fillEllipse(k.getCentreX() - 4, k.getBottom() - (black ? 14.0f : 34.0f), 8, 8); }
            if (! black) text(g, juce::String(names[i]) + (i == 0 ? juce::String(note / 12 - 1) : juce::String()), k.withTrimmedTop(k.getHeight() - 22), 12, dark);
            auto toggle = [=] {
                const int select = (int)p.get("select");
                p.undo.beginNewTransaction();
                if (select == 0) {
                    for (int n = 0; n < 12; ++n) p.set(noteIds[n], (float)((mask >> n) & 1u));
                    p.set(noteIds[i], on ? 0.f : 1.f); p.set("scale", 3);
                } else { p.set("root", (float)i); p.set("scale", (float)select); }
            };
            click(k, toggle);
            if (black) { const R pill(x - 17, 564, 34, 32);
                card(g, pill, 16, body); if (on) { g.setColour(led); g.drawRoundedRectangle(pill.reduced(1), 15, 2); }
                text(g, names[i], pill, 13, ice); click(pill, toggle); }
        }
    }
    // ---- detected panel
    card(g, { 1032, 553, 156, 226 }, 10, Colour(0xff16272e));
    text(g, "Detected", { 1032, 564, 156, 20 }, 13, mute); text(g, name(in) + "  >  " + name(out), { 1032, 590, 156, 34 }, 24, ice);
    text(g, "Pitch Reference (drag)", { 1032, 690, 156, 18 }, 12, mute);
    text(g, juce::String(p.get("ref"), 1) + " Hz", { 1032, 716, 156, 30 }, 21, fx);
    click({ 1032, 690, 156, 60 }, [this] { dragId = "ref"; dragStart = p.get("ref"); });
    if (overlay != 0) overlayPanel(g);
}
// 1 = settings, 2 = key picker, 3 = presets
void Canvas::overlayPanel(juce::Graphics& g) {
    hits.clear(); knobs.clear();
    g.setColour(juce::Colours::black.withAlpha(0.72f * slide)); g.fillAll();
    click({ 0, 0, 1200, 800 }, [this] { overlay = 0; });
    const R box = overlay == 1 ? R(-420 + 430 * slide, 72, 410, 660) : R(290, 130 + 40 * (1 - slide), 620, 500);
    card(g, box, 18, Colour(0xff1c2028)); click(box, [] {});
    juce::Path rim; rim.addRoundedRectangle(box, 18); bloom(g, rim, neon(phase * 0.7f), 1.6f);
    auto item = [&](const juce::String& s, R r, bool on, std::function<void()> f) {
        const bool over = r.contains(mouse);
        card(g, r, 9, on ? dark : over ? body.brighter(0.3f) : body);
        if (on || over) { juce::Path o; o.addRoundedRectangle(r, 9); bloom(g, o, neon(phase * 0.7f + r.getX() * 0.004f), on ? 2.0f : 1.0f); }
        text(g, s, r, 15, ice); click(r, std::move(f)); };
    text(g, overlay == 1 ? "SETTINGS" : overlay == 2 ? "SELECT KEY" : "PRESETS", box.withHeight(54), 21, ice);
    const float x = box.getX() + 22, y = box.getY() + 66;
    if (overlay == 2) {
        const int root = (int)p.get("root"), scale = (int)p.get("scale");
        auto pick = [this](int r, int s) { p.undo.beginNewTransaction(); p.set("root", (float)r); p.set("scale", (float)s); overlay = 0; };
        for (int s = 1; s <= 2; ++s) for (int i = 0; i < 12; ++i)
            item(juce::String(names[i]) + (s == 1 ? " Major" : " Minor"), { x + 146.0f * (float)(i % 4), y + 56.0f * (float)(i / 4) + 180.0f * (float)(s - 1), 136, 46 },
                 scale == s && root == i, [=] { pick(i, s); });
        item("Chromatic", { x, y + 368, 576, 46 }, scale == 0, [=] { pick(root, 0); });
    } else if (overlay == 3) {
        for (int i = 0; i < 6; ++i) item(presets[i], { x + 294.0f * (float)(i % 2), y + 76.0f * (float)(i / 2), 282, 62 }, p.presetName == presets[i], [this, i] { p.factory(i); overlay = 0; });
        item("Load preset...", { x, y + 316, 282, 50 }, false, [this] { overlay = 0; file(false); });
        item("Save preset...", { x + 294, y + 316, 282, 50 }, false, [this] { overlay = 0; file(true); });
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
