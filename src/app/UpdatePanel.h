#pragma once

#include "Look.h"
#include "Updater.h"

/** Says whether there's a newer version, and puts it in place. Covers the window, so that a click outside it closes it. */
class UpdatePanel final : public juce::Component
{
public:
    UpdatePanel();
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

    /** A recording would be cut off by the restart, so there's no updating during one. */
    void show (const Updater::Status&, bool checksAtStart, bool isRecording);

    std::function<void()> onCheck, onInstall, onRestart, onToggleChecks, onClose;
    juce::Label message;
    juce::TextButton action, link, checks, close { "Close" };

private:
    static juce::Rectangle<int> box();

    float progress = -1.0f; // below 0 there's nothing going on
    juce::String address;
};
