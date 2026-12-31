#pragma once
#include "PluginProcessor.h"

// Fixed 1200x800 drawing surface; the editor scales it.
class Canvas : public juce::Component, private juce::Timer {
public:
    explicit Canvas(TuneProcessor&);
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
private:
    void timerCallback() override;
    void menu();
    void presetMenu();
    void keyMenu();
    void file(bool save);
    void click(juce::Rectangle<float> r, std::function<void()> f) { hits.push_back({ r, std::move(f) }); }
    TuneProcessor& p;
    std::vector<std::pair<juce::Rectangle<float>, std::function<void()>>> hits;
    std::array<Frame, 120> history{};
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
