#pragma once

#include "Look.h"

/** The master tempo: a number to drag or tap, the beat and bar it's on, and what the freeze pedals are holding. */
class TempoStrip final : public juce::Component
{
public:
    explicit TempoStrip (rack::Engine&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;

    /** Call this for every frame. */
    void show();
    void sync();
    /** Two taps or more set the tempo, and the first one starts a new bar. The time is in milliseconds. */
    void tapAt (double time);
    void changeTempo (float byBpm);
    juce::Component& tapButton() { return tap; }

    /** Drag it up or down, use the mouse wheel, or double-click to type. */
    class Number final : public juce::Label
    {
    public:
        std::function<void (float)> onChange;
        std::function<float()> current;

    private:
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        juce::TextEditor* createEditorComponent() override;
        float grabbed = 0.0f;
        double wheel = 0.0;
    };

    Number number;
    juce::ComboBox meter;
    juce::TextButton syncAll { "Sync all" };
    std::function<void()> onSyncChanged;

private:
    class TapButton final : public juce::Button
    {
    public:
        TapButton();
        void paintButton (juce::Graphics&, bool highlighted, bool down) override;
    };

    void setTempo (float bpm);
    void paintCount (juce::Graphics&) const;
    void paintLayers (juce::Graphics&) const;
    bool allSynced() const;
    bool hasLayers() const;

    rack::Engine& engine;
    TapButton tap;
    look::Picture face;
    int shownBeat = -1;
    bool hadLayers = false;
    double firstTap = 0.0, lastTap = -1.0e9;
    int taps = 0;
    juce::Rectangle<int> screen, count, layers;
};
