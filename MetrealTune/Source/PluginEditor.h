#pragma once
#include "PluginProcessor.h"
#include <map>

// Fixed 1200x800 drawing surface; the editor scales it.
class Canvas : public juce::Component, private juce::Timer {
public:
    explicit Canvas(TuneProcessor&);
    void paint(juce::Graphics&) override;
    void mouseMove(const juce::MouseEvent& e) override { mouse = e.position; }
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
private:
    void timerCallback() override;
    void overlayPanel(juce::Graphics&);
    void open(int which) { overlay = which; slide = 0; }
    void file(bool save);
    void click(juce::Rectangle<float> r, std::function<void()> f) { hits.push_back({ r, std::move(f) }); }
    TuneProcessor& p;
    std::vector<std::pair<juce::Rectangle<float>, std::function<void()>>> hits;
    std::array<Frame, 120> history{};
    std::map<juce::String, float> shown;
    std::vector<std::pair<juce::Rectangle<float>, juce::String>> knobs;
    std::array<float, 12> glow{};
    juce::Point<float> mouse;
    int overlay = 0;
    juce::Image plate;
    float needle = 0, slide = 0, phase = 0, energy = 0;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String dragId; float dragStart = 0;
};

class TuneEditor : public juce::AudioProcessorEditor {
public:
    explicit TuneEditor(TuneProcessor&);
    void resized() override { canvas.setTransform(juce::AffineTransform::scale((float)getWidth() / 1200.0f)); }
private:
    Canvas canvas;
};
