#pragma once

#include "Look.h"
#include "MidiMap.h"

/** Covers the window while controls are being mapped: click one, then move something on the controller. */
class MidiMapper final : public juce::Component
{
public:
    explicit MidiMapper (MidiMap&);
    void paint (juce::Graphics&) override;
    void resized() override;

    /** Starts afresh, with nothing chosen. */
    void begin();
    void choose (const juce::String& target);
    void removeChosen();
    void showControllers (const juce::StringArray& connected, const juce::StringArray& unavailable);
    /** While something is chosen this is for that. Otherwise it only shows what arrived. */
    void hear (const MidiEvent&, double now);
    void refresh (double now);

    std::function<void()> onChange, onDone;
    juce::Label message, controllers;
    juce::ComboBox style;
    juce::TextButton remove { "Clear" }, pickUp, lights, clearAll { "Clear all" }, done { "Done" };

    juce::Button* tileFor (const juce::String& target) const;

private:
    class Tile final : public juce::Button
    {
    public:
        Tile (MidiMap&, const MidiTarget&);
        void paintButton (juce::Graphics&, bool highlighted, bool down) override;

        MidiMap& map;
        const juce::String target;
        double flashUntil = 0.0;
        bool isFlashing = false;
    };

    void layOutTiles();
    void update();
    juce::String nameOf (const juce::String& target) const;

    MidiMap& map;
    std::vector<std::unique_ptr<Tile>> tiles;
};
