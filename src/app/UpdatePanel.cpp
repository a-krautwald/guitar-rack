#include "UpdatePanel.h"

using namespace look;

UpdatePanel::UpdatePanel()
{
    setTitle ("Updates");
    setFocusContainerType (FocusContainerType::keyboardFocusContainer);
    message.setFont (label (18.0f));
    message.setBorderSize ({});
    message.setJustificationType (juce::Justification::topLeft);
    message.setMinimumHorizontalScale (0.8f);
    message.setInterceptsMouseClicks (false, false);
    link.onClick = [this] { juce::URL (address).launchInDefaultBrowser(); };
    checks.setTooltip ("Ask GitHub for the latest version each time the app starts. Nothing about you or your sound is sent");
    checks.onClick = [this] { onToggleChecks(); };
    close.onClick = [this] { onClose(); };
    for (auto* c : std::initializer_list<juce::Component*> { &message, &action, &link, &checks, &close })
        addAndMakeVisible (c);
}

juce::Rectangle<int> UpdatePanel::box() { return { 1064, 52, 520, 190 }; }

void UpdatePanel::show (const Updater::Status& s, bool checksAtStart, bool isRecording)
{
    using State = Updater::State;
    const auto& version = s.release.version;
    juce::String says, does ("Check now");
    std::function<void()> act = onCheck;
    auto canAct = true;
    switch (s.state)
    {
        case State::idle:       says = "It hasn't looked for a newer version yet."; break;
        case State::checking:   says = "Looking for a newer version..."; canAct = false; break;
        case State::upToDate:   says = "This is the latest version."; break;
        case State::available:
            says = "Version " + version + " is available. The app downloads it and restarts, so the sound stops for a moment. Your settings and presets stay.";
            does = "Update and restart";
            act = onInstall;
            break;
        case State::downloading:
            says = "Downloading version " + version + ". You can go on playing.";
            does = "Update and restart";
            canAct = false;
            break;
        case State::installed:
            says = "Version " + version + " is in place. It opens the next time the app starts.";
            does = "Restart now";
            act = onRestart;
            break;
        case State::failed:
            says = s.error;
            if (version.isNotEmpty())
            {
                says << " You still have the version you had.";
                does = "Try again";
                act = onInstall;
            }
            break;
    }
    if (isRecording && version.isNotEmpty())
    {
        canAct = false;
        if (s.state != State::downloading)
            says << " Stop the recording first.";
    }

    message.setText (says, juce::dontSendNotification);
    action.setButtonText (does);
    action.setEnabled (canAct);
    action.onClick = act;
    const auto failed = s.state == State::failed;
    link.setButtonText (failed ? "Download page" : "What's new");
    link.setVisible (failed || version.isNotEmpty());
    address = failed ? Updater::downloadPage() : s.release.page();
    checks.setButtonText (checksAtStart ? "Check at start: on" : "Check at start: off");
    if (const auto now = s.state == State::downloading ? s.progress : -1.0f; ! juce::exactlyEqual (std::exchange (progress, now), now))
        repaint (box());
}

void UpdatePanel::paint (juce::Graphics& g)
{
    g.fillAll (stage.withAlpha (0.35f));
    const auto r = box().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (amber.withAlpha (0.7f));
    g.drawRoundedRectangle (r, 6.0f, 1.5f);

    const auto inside = box().reduced (18, 14);
    g.setColour (bone);
    g.setFont (title (27.0f));
    g.drawText (juce::String ("Guitar Rack ") + JUCE_APPLICATION_VERSION_STRING, inside.withHeight (32), juce::Justification::centredLeft);
    if (progress >= 0.0f)
    {
        const auto bar = inside.withTop (inside.getBottom() - 44).withHeight (6).toFloat();
        g.setColour (stage);
        g.fillRoundedRectangle (bar, 3.0f);
        g.setColour (amber);
        g.fillRoundedRectangle (bar.withWidth (juce::jmax (6.0f, bar.getWidth() * juce::jlimit (0.0f, 1.0f, progress))), 3.0f);
    }
}

void UpdatePanel::resized()
{
    auto r = box().reduced (18, 14);
    message.setBounds (r.withTrimmedTop (40).withHeight (72));
    auto buttons = r.removeFromBottom (28);
    action.setBounds (buttons.removeFromLeft (140));
    buttons.removeFromLeft (8);
    link.setBounds (buttons.removeFromLeft (112));
    close.setBounds (buttons.removeFromRight (64));
    buttons.removeFromRight (8);
    checks.setBounds (buttons.removeFromRight (144));
}

void UpdatePanel::mouseDown (const juce::MouseEvent& e)
{
    if (! box().contains (e.getPosition()))
        onClose();
}
