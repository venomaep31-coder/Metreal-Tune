#include "PluginEditor.h"
using juce::Colour; using R = juce::Rectangle<float>;
static const Colour ink { 0xff17181b }, panel { 0xffd3d4d7 }, mint { 0xff35c3d6 }, gold { 0xff7fd0dc }, coral { 0xffe07a66 }, ice { 0xff272a30 }, mute { 0xff62666e };
static const char* names[] { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" };
static void text(juce::Graphics& g, const juce::String& s, R r, float size, Colour c, bool bold = false) {
    g.setColour(c); g.setFont(juce::Font(juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain)));
    g.drawText(s, r, juce::Justification::centred);
}
static void card(juce::Graphics& g, R r, float rad, Colour base) {
    rad = rad > 40 ? rad : juce::jmin(rad, 8.0f);
    juce::Path p; p.addRoundedRectangle(r, rad);
    juce::DropShadow(juce::Colours::black.withAlpha(0.3f), 10, { 0, 4 }).drawForPath(g, p);
    g.setGradientFill({ base.brighter(0.5f), 0, r.getY(), base.darker(0.25f), 0, r.getBottom(), false }); g.fillPath(p);
    g.setGradientFill({ base.brighter(0.06f), 0, r.getY(), base.darker(0.08f), 0, r.getBottom(), false }); g.fillRoundedRectangle(r.reduced(1.5f), rad);
}
static void screw(juce::Graphics& g, float x, float y) {
    g.setGradientFill({ Colour(0xffd8d5cc), x - 7, y - 7, Colour(0xff33312d), x + 7, y + 7, false }); g.fillEllipse(x - 8, y - 8, 16, 16);
    g.setColour(ink.withAlpha(0.8f)); g.drawLine(x - 5, y - 3, x + 5, y + 3, 2.2f);
}
// brushed anodised faceplate with walnut cheeks, rendered once at 3x for 4K screens
static juce::Image makePlate() {
    juce::Image im(juce::Image::ARGB, 3600, 2400, true); juce::Graphics g(im); g.addTransform(juce::AffineTransform::scale(3.0f));
    juce::ColourGradient metal(Colour(0xffe4e5e8), 0, 0, Colour(0xffa9abb1), 0, 800, false); metal.addColour(0.5, Colour(0xffc6c8cc));
    g.setGradientFill(metal); g.fillAll();
    juce::Random rnd(11);
    for (int i = 0; i < 6000; ++i) {
        g.setColour((rnd.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha(0.02f + 0.03f * rnd.nextFloat()));
        g.fillRect(rnd.nextFloat() * 1300 - 100, rnd.nextFloat() * 800, 30 + rnd.nextFloat() * 200, 0.5f);
    }
    for (float x : { 24.0f, 1176.0f }) for (float y : { 78.0f, 778.0f }) screw(g, x, y);
    return im;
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
        const R q = on ? r.translated(0, 1.5f) : r;
        card(g, q, 5, on ? Colour(0xff211f1c) : over ? panel.brighter(0.15f) : panel);
        if (on) { g.setColour(c.withAlpha(0.3f)); g.fillEllipse(q.getX() + 3, q.getCentreY() - 7, 14, 14);
                  g.setColour(c.brighter(0.4f)); g.fillEllipse(q.getX() + 7, q.getCentreY() - 3, 6, 6); }
        text(g, s, q, 14, on ? c.brighter(0.5f) : ice, true); click(r, std::move(f)); };

    if (! plate.isValid()) plate = makePlate();
    g.drawImage(plate, R(0, 0, 1200, 800));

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

    // ---- analogue tuning meter and readout
    const float cx = 360, cy = 300, in = p.inNote.load(), out = p.outNote.load();
    auto name = [](float n) { return n < 0 ? juce::String("--") : juce::String(names[((int)std::lround(n) % 12 + 12) % 12]); };
    const float cents = in < 0 ? 0.0f : (in - std::round(in)) * 100.0f;
    needle += 0.18f * (cents - needle);
    card(g, { 150, 80, 420, 390 }, 5, Colour(0xff2a2c31));
    const R dial(170, 100, 380, 230);
    g.setGradientFill({ Colour(0xff252a32), cx, 150, Colour(0xff0d0f12), cx, 360, true }); g.fillRoundedRectangle(dial, 8);
    for (int c = -50; c <= 50; c += 5) {
        const float a = (float)c / 50.0f * 0.85f, r0 = c % 25 == 0 ? 152.0f : 162.0f;
        g.setColour(std::abs(c) > 30 ? coral : Colour(0xffd5dae0));
        g.drawLine(cx + r0 * std::sin(a), cy - r0 * std::cos(a), cx + 172 * std::sin(a), cy - 172 * std::cos(a), c % 25 == 0 ? 2.5f : 1.0f);
        if (c % 25 == 0) text(g, juce::String(c), { cx + 136 * std::sin(a) - 20, cy - 136 * std::cos(a) - 8, 40, 16 }, 13, Colour(0xffd5dae0), true);
    }
    text(g, "CENTS", { 300, 235, 120, 20 }, 15, Colour(0xff8e96a0), true);
    const float na = needle / 50.0f * 0.85f;
    g.setColour(ink.withAlpha(0.2f)); g.drawLine(cx + 5, cy + 5, cx + 166 * std::sin(na) + 5, cy - 166 * std::cos(na) + 5, 3);
    g.setColour(mint); g.drawLine(cx, cy, cx + 168 * std::sin(na), cy - 168 * std::cos(na), 2.2f);
    card(g, { cx - 24, cy - 24, 48, 48 }, 48, panel);
    g.setGradientFill({ juce::Colours::white.withAlpha(0.08f), 170, 100, juce::Colours::white.withAlpha(0.0f), 330, 260, false }); g.fillRoundedRectangle(dial, 8);
    g.setColour(ink); g.fillRoundedRectangle(170, 344, 380, 108, 6);
    g.setColour(mint.withAlpha(0.12f + 0.15f * energy)); g.fillRoundedRectangle(176, 350, 368, 96, 5);
    text(g, name(out), { 170, 344, 380, 108 }, 76, mint.brighter(0.25f), true);
    screw(g, 160, 460); screw(g, 560, 460);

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
        card(g, { x - r, y - r, 2 * r, 2 * r }, r, Colour(0xff4a4d54));
        // knurled skirt and spun-aluminium cap
        for (int i = 0; i < 72; ++i) { const float q = (float)i * 6.2832f / 72.0f + a;
            g.setColour(Colour(i % 2 ? 0xff3a3d43 : 0xff5d6168));
            g.drawLine(x + r * 0.82f * std::sin(q), y - r * 0.82f * std::cos(q), x + r * 0.97f * std::sin(q), y - r * 0.97f * std::cos(q), 2.0f); }
        const float cap = r * 0.76f;
        juce::DropShadow(juce::Colours::black.withAlpha(0.6f), 8, { 2, 4 }).drawForRectangle(g, R(x - cap * 0.7f, y - cap * 0.7f, cap * 1.4f, cap * 1.4f).toNearestInt());
        for (int i = 0; i < 120; ++i) { const float q = (float)i * 6.2832f / 120.0f;
            const float shine = std::pow(std::abs(std::cos(q + 0.7f)), 3.0f);
            juce::Path w; w.addPieSegment(x - cap, y - cap, 2 * cap, 2 * cap, q, q + 0.06f, 0);
            g.setColour(Colour(0xffb4b7bd).interpolatedWith(Colour(0xfff8f9fa), shine)); g.fillPath(w); }
        for (float k = cap; k > 4; k -= 3) { g.setColour(ink.withAlpha(0.07f)); g.drawEllipse(x - k, y - k, 2 * k, 2 * k, 0.7f); }
        g.setColour(ink); g.drawLine(x + cap * 0.35f * std::sin(a), y - cap * 0.35f * std::cos(a), x + cap * 0.95f * std::sin(a), y - cap * 0.95f * std::cos(a), 4.5f);
        const R lcd(x - 34, y + r + 20, 68, 20);
        g.setColour(ink); g.fillRoundedRectangle(lcd, 3);
        text(g, juce::String(v, id == "speed" ? 1 : 0), lcd, 15, mint, true);
        text(g, label.toUpperCase(), { x - r - 30, y - r - 38, 2 * r + 60, 18 }, 13, ice, true);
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
    text(g, names[root], { 16, 580, 138, 80 }, 66, ice, true); text(g, scales[scale], { 16, 662, 138, 24 }, 17, ice, true);
    text(g, "change key", { 16, 700, 138, 20 }, 12, mute);
    unsigned mask = 0;
    if (scale == 3) { for (int i = 0; i < 12; ++i) if (p.get(noteIds[i]) > 0.5f) mask |= 1u << i; }
    else mask = ScaleEngine::mask(scale, root);
    card(g, { 159, 610, 861, 172 }, 8, Colour(0xff232529));
    const int sounding = out < 0 ? -1 : (int)std::lround(out);
    for (int pass = 0; pass < 2; ++pass) {          // white keys first, black keys on top
        int white = 0;
        for (int note = 36; note < 72; ++note) {
            const int i = note % 12;
            const bool black = juce::String(names[i]).containsChar('#'), on = (mask >> i) & 1u;
            const float x = 165.0f + 40.4f * (float)white;
            if (! black) ++white;
            if (black != (pass == 1)) continue;
            const R k = black ? R(x - 12.5f, 616, 25, 98) : R(x, 616, 39.2f, 160);
            const bool down = note == sounding;
            const Colour top = down ? mint : Colour(black ? 0xff3a3c42 : 0xffffffff), foot = down ? mint.darker(0.3f) : Colour(black ? 0xff0e0f11 : 0xffdddee2);
            g.setGradientFill({ top, 0, k.getY(), foot, 0, k.getBottom(), false }); g.fillRoundedRectangle(k, 3.5f);
            g.setColour(juce::Colours::black.withAlpha(0.35f)); g.drawRoundedRectangle(k, 3.5f, 0.8f);
            if (on) { g.setColour(mint.withAlpha(down ? 1.0f : 0.85f)); g.fillEllipse(k.getCentreX() - 4, k.getBottom() - (black ? 14.0f : 36.0f), 8, 8); }
            if (! black) text(g, juce::String(names[i]) + (i == 0 ? juce::String(note / 12 - 1) : juce::String()), k.withTrimmedTop(k.getHeight() - 24), 12, ink, true);
            click(k, [=] {
                const int select = (int)p.get("select");
                p.undo.beginNewTransaction();
                if (select == 0) {
                    for (int n = 0; n < 12; ++n) p.set(noteIds[n], (float)((mask >> n) & 1u));
                    p.set(noteIds[i], on ? 0.f : 1.f); p.set("scale", 3);
                } else { p.set("root", (float)i); p.set("scale", (float)select); }
            });
        }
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
    text(g, juce::String(p.get("ref"), 1) + " Hz", { 1030, 708, 160, 26 }, 19, ink, true);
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
