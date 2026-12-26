#pragma once

#include "dsp/Engine.h"
#include "dsp/Tuner.h"

#include <juce_audio_utils/juce_audio_utils.h>

/** Shared drawing for knobs, footswitches and buttons. */
class RackLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    RackLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float position,
                           float startAngle, float endAngle, juce::Slider&) override;
};

class Knob final : public juce::Component
{
public:
    Knob (const juce::String& name, const juce::String& suffix, double min, double max, double defaultValue,
          juce::Colour ink);
    void resized() override;

    juce::Slider slider;

private:
    juce::Label label;
};

/** A stomp switch with its status light above it. */
class Footswitch final : public juce::Button
{
public:
    explicit Footswitch (const juce::String& name);
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
};

class LevelMeter final : public juce::Component
{
public:
    void update (float peak);
    void paint (juce::Graphics&) override;

private:
    float shownDb = -80.0f;
    int clipFrames = 0;
};

class TunerPedal final : public juce::Component
{
public:
    TunerPedal();
    void show (std::optional<rack::TunerReading>);
    void paint (juce::Graphics&) override;
    void resized() override;

    Footswitch footswitch { "Tuner" };

private:
    std::optional<rack::TunerReading> reading;
    std::array<float, 5> recent {};
    int recentCount = 0, silentFrames = 0;
};

class GatePedal final : public juce::Component
{
public:
    GatePedal();
    void paint (juce::Graphics&) override;
    void resized() override;
    void setOpen (bool);

    Knob threshold, release;
    Footswitch footswitch { "Noise gate" };

private:
    bool open = false;
};

class MainComponent final : public juce::Component,
                            private juce::AudioIODeviceCallback,
                            private juce::ChangeListener,
                            private juce::Timer
{
public:
    /** Pass openAudio = false to drive the engine by hand, without a soundcard. */
    explicit MainComponent (juce::PropertiesFile&, bool openAudio = true);
    ~MainComponent() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    rack::Engine engine;
    void prepare (double sampleRate);
    void refresh();

private:
    void audioDeviceIOCallbackWithContext (const float* const*, int, float* const*, int, int,
                                           const juce::AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart (juce::AudioIODevice*) override;
    void audioDeviceStopped() override {}
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override { refresh(); }

    void openSoundcard();
    bool chooseBestSoundcard();
    void showAudioSettings();
    void updateDeviceInfo();
    void loadSettings();
    void saveSettings();

    juce::PropertiesFile& settings;
    RackLookAndFeel lookAndFeel;
    juce::TooltipWindow tooltips { this };
    juce::AudioDeviceManager devices;
    juce::Component::SafePointer<juce::DialogWindow> settingsWindow;

    rack::Tuner tuner;
    std::atomic<double> deviceSampleRate { 0.0 };
    double tunerSampleRate = 0.0;
    std::atomic<int> inputIndex { 0 };

    juce::Label title, status;
    juce::TextButton audioSettings { "Audio settings" }, reconnect { "Reconnect" };
    juce::ComboBox inputChoice;
    LevelMeter inputMeter, outputMeter;
    Knob inputTrim, outputLevel;
    juce::TextButton mute { "Mute" };
    TunerPedal tunerPedal;
    GatePedal gatePedal;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
