#pragma once

#include "Look.h"
#include "MidiMapper.h"
#include "MidiPorts.h"
#include "Presets.h"
#include "Recorder.h"
#include "Steam.h"
#include "TempoStrip.h"
#include "UpdatePanel.h"
#include "Updater.h"
#include "dsp/Engine.h"
#include "dsp/InputWatchdog.h"
#include "dsp/Tuner.h"

#include <juce_audio_utils/juce_audio_utils.h>

/** Draws the standard controls to match the pedals. */
class RackLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    RackLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float position,
                           float startAngle, float endAngle, juce::Slider&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int height) override;
    void drawComboBox (juce::Graphics&, int width, int height, bool down, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;

private:
    look::KeepAssets keepAssets;
};

/** The name of a knob that sets a time or speed. Click it to have the knob follow the tempo. */
class SyncButton final : public juce::Button
{
public:
    SyncButton (const juce::String& name, juce::Colour ink);
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    juce::Colour ink;
};

class Knob final : public juce::Component
{
public:
    Knob (rack::Parameter&, juce::Colour ink, look::Finish::Knob);
    void resized() override;
    void sync();

    const char* id() const { return parameter.id; }

    juce::Slider slider;
    std::unique_ptr<SyncButton> syncButton; // instead of a plain name
    /** The tempo that a knob with a sync button follows. */
    std::function<rack::Tempo()> tempo;

private:
    /** Has the slider turn the parameter itself, or the number of beats while it follows the tempo. */
    void turn (rack::Parameter&);

    rack::Parameter& parameter;
    rack::Parameter* turned = nullptr;
    juce::Label label;
};

/** A stomp switch with its status light above it, or a rocker switch that lights up. */
class Footswitch final : public juce::Button
{
public:
    Footswitch (rack::Switch&, const juce::String& name, const juce::String& key);
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
    void sync() { setToggleState (parameter.load(), juce::dontSendNotification); }

    const char* id() const { return parameter.id; }

    bool isRocker = false; // as on an amp
    /** Drawn by the panel it's on, since the glow reaches past the switch. */
    void paintGlow (juce::Graphics&) const;

private:
    rack::Switch& parameter;
};

/** A footswitch that does something each time it's pressed, with its name where the light would be. The name lights up. */
class StompButton final : public juce::Button
{
public:
    StompButton (const juce::String& name, const juce::String& tooltip, juce::Colour ink);
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
    void setLit (bool);

private:
    juce::Colour ink;
    bool lit = false;
};

class LevelMeter final : public juce::Component
{
public:
    void update (float peak);
    void paint (juce::Graphics&) override;

private:
    static constexpr int segments = 24; // the top one shows clipping

    int litSegments = 0, clipFrames = 0;
    float shownDb = -80.0f;
};

class TunerPedal final : public juce::Component
{
public:
    explicit TunerPedal (rack::Switch&);
    void show (std::optional<rack::TunerReading>);
    void paint (juce::Graphics&) override;
    void resized() override;

    Footswitch footswitch;

private:
    std::optional<rack::TunerReading> reading;
    std::array<float, 5> recent {};
    int recentCount = 0, silentFrames = 0;
    look::Picture face;
};

/** A small round button that takes a pedal off the board. */
class RemoveButton final : public juce::Button
{
public:
    explicit RemoveButton (const juce::String& pedalName);
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
};

/** Something that has a place in the chain: a pedal, or the amp. Drag it by its body to move it. */
class BoardUnit : public juce::Component
{
public:
    BoardUnit (rack::Engine::Item, const juce::String& name);
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void resized() override;
    /** In widths of a roomy knob. */
    virtual float widthNeeded() const = 0;
    virtual void sync();
    virtual void switchOn() {}

    const rack::Engine::Item item;
    std::vector<std::unique_ptr<Knob>> knobs;
    RemoveButton remove;

    std::function<void (juce::Point<int> topLeft)> onDrag; // where it would like to be, in the parent
    std::function<void()> onDrop;
    std::function<bool()> isMoving;

protected:
    /** Call this once it has all its parts, so that only the body can be grabbed. */
    void letBodyBeDragged();

private:
    juce::Point<int> grabbedAt;
    bool dragging = false;
};

/** Any pedal with a row of knobs and a footswitch. */
class Pedal final : public BoardUnit
{
public:
    /** The key, if there is one, is only for the tooltip. */
    Pedal (rack::Engine::Item, const juce::String& name, const juce::String& key,
           rack::Switch* onOff, std::initializer_list<rack::Parameter*>);
    void paint (juce::Graphics&) override;
    void resized() override;
    void setCaption (const juce::String&);
    /** Gives the pedal another footswitch, to the right of those it has. */
    StompButton& addStomp (const juce::String& name, const juce::String& tooltip);
    StompButton& stomp (size_t index) { return *stomps[index]; }
    float widthNeeded() const override;
    void sync() override;
    void switchOn() override;

    std::unique_ptr<Footswitch> footswitch; // not every pedal has an on and off

private:
    std::vector<std::unique_ptr<StompButton>> stomps;
    juce::Colour ink;
    juce::String caption;
    std::array<look::Picture, 2> faces; // bypassed, and on
};

/** A kind of pedal that there's still one of, small. Click it to put it on the board, or drag it to where it should go. */
class ShelfItem final : public juce::Button
{
public:
    explicit ShelfItem (rack::Engine::Unit);
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    const rack::Engine::Unit unit;
    /** Goes by the name of what it would put on the board, so that a second one says so. */
    void offer (const BoardUnit&);
    std::function<void (juce::Point<int> mouse)> onDrag; // in the parent
    std::function<void()> onDrop;

private:
    bool dragging = false;
    look::Picture picture;
};

/** The amp and its cabinet: valves above, and below them two rows of knobs with the switches beside them. */
class AmpPanel final : public BoardUnit
{
public:
    explicit AmpPanel (rack::Engine&);
    void paint (juce::Graphics&) override;
    void resized() override;
    float widthNeeded() const override { return 5.5f; }
    void sync() override;
    void switchOn() override;

    Footswitch ampSwitch, cabinetSwitch;
    juce::Rectangle<int> grille() const { return look::ampGrille (getLocalBounds()); }

private:
    std::array<look::Picture, 2> faces; // off, and on
};

/** Scales the fixed layout to whatever size the window is, keeping its shape. */
class ScaledView final : public juce::Component
{
public:
    explicit ScaledView (std::unique_ptr<juce::Component>);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    std::unique_ptr<juce::Component> content;
    juce::Point<int> designSize;
};

class MainComponent final : public juce::Component,
                            private juce::AudioIODeviceCallback,
                            private juce::ChangeListener,
                            private juce::Timer
{
public:
    /** Pass no device manager to drive the engine by hand, without a soundcard. */
    MainComponent (juce::PropertiesFile&, std::unique_ptr<juce::AudioDeviceManager>,
                   juce::File recordingsFolder = defaultRecordingsFolder());
    ~MainComponent() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    static juce::File defaultRecordingsFolder();

    /** Everything is laid out at this size, and scaled to fit the window. */
    static constexpr int designWidth = 1600, designHeight = 900;

    std::function<void (bool)> onFullScreen;
    std::function<void()> onQuit;
    std::function<void (const juce::File& newVersion)> onRestart;
    void setFullScreen (bool);

    rack::Engine engine;
    Presets presets;
    Recorder recorder;
    void prepare (double sampleRate);
    void refresh();
    juce::AudioDeviceManager* soundcards() { return devices.get(); }

    TempoStrip tempoStrip { engine };
    Steam steam; // rises from the amp when it's driven hard
    juce::ComboBox inputChoice, outputChoice, presetChoice;
    juce::TextButton mute { "Mute" };
    juce::Label notice, status;
    juce::TextButton noticeAction, record { "Record" }, mapMidi { "Map MIDI" };

    MidiMap midi;
    MidiMapper midiMapper { midi };
    void setMapping (bool);
    /** What a controller sent, on the message thread. The time is in milliseconds. */
    void midiArrived (const juce::String& device, const juce::MidiMessage&, double now);
    /** Sends lights to a controller. Replace it to see what would be sent. */
    std::function<void (const juce::String& device, const juce::MidiMessage&)> sendMidi;

    Updater updater;
    UpdatePanel updatePanel;
    juce::TextButton updates { "Updates" };
    void setShowingUpdates (bool);
    bool checksForUpdates() const { return settings.getBoolValue ("checkForUpdates", true); }

    /** Saves the sound under this name. Returns what's wrong with the name, or nothing. */
    juce::String savePreset (const juce::String& name);
    BoardUnit& boardUnit (rack::Engine::Item);
    Pedal& pedal (rack::Engine::Item); // not for the amp
    ShelfItem& shelfItem (rack::Engine::Unit);

    /** Puts a pedal or the amp from the shelf in its usual place on the board, switched on. A second one goes next to the first. */
    void addToBoard (BoardUnit&);
    void takeOffBoard (BoardUnit&);

private:
    void audioDeviceIOCallbackWithContext (const float* const*, int, float* const*, int, int,
                                           const juce::AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart (juce::AudioIODevice*) override;
    void audioDeviceStopped() override {}
    void audioDeviceError (const juce::String&) override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override { refresh(); }

    void openSoundcard();
    void openWindowsAudio();
    juce::String findSoundcardDriver();
    bool openSoundcardDriver (const juce::String& name);
    void switchToSoundcardDriver();
    void restartSoundcard();
    void showDriverSettings();
    void reopenAfterPause();
    std::unique_ptr<juce::XmlElement> savedSoundcard() const;
    void chooseOutput();
    void updateNotice();
    void toggleRecording();
    void stopRecording();
    void updateRecording();
    void showAudioSettings();
    void updateDeviceInfo();
    void showSound();
    void updatePresets();
    void presetChosen();
    void askForPresetName();
    void fillRows();
    void layOutPedals (bool animate);
    void drag (BoardUnit&, juce::Point<int> topLeft);
    void drop();
    bool nudge (juce::KeyPress);
    bool isOnBoard (const BoardUnit&) const;
    void useRows();
    void makePedals (int copy);
    /** What a click on the shelf puts on the board: the first of its kind that isn't there. Nothing if they all are. */
    BoardUnit* nextOnShelf (rack::Engine::Unit) const;
    /** The one that the keyboard works: the first of its kind, unless only the second is on the board. Nothing if neither is. */
    Pedal* inReach (rack::Engine::Unit);
    /** This row, or the other one if this is too full to turn the knobs. */
    size_t rowWithRoom (const BoardUnit&, size_t wanted) const;
    bool hasRoom (const BoardUnit&, size_t row) const;
    void switchOnIfNew (BoardUnit&);
    void placeSteam();
    juce::Path signalPath() const;
    void drawSignalPath (juce::Graphics&) const;
    /** Where something is, or is on its way to, or will land when it's dropped. */
    juce::Rectangle<float> placeOf (const BoardUnit&) const;
    void addToFreeze (Pedal&);
    void addMidiTargets();
    void midiChanged();
    void openControllers();
    void refreshUpdates();
    void loadSettings();
    void saveSettings();

    juce::PropertiesFile& settings;
    RackLookAndFeel lookAndFeel;
    juce::TooltipWindow tooltips { this };
    std::unique_ptr<juce::AudioDeviceManager> devices;
    juce::Component::SafePointer<juce::DialogWindow> settingsWindow;

    rack::Tuner tuner;
    std::atomic<double> deviceSampleRate { 0.0 };
    double tunerSampleRate = 0.0;
    std::atomic<int> inputIndex { 0 };

    rack::InputWatchdog watchdog;
    juce::String driverAvailable, driverError; // an ASIO driver that could be used instead of Windows audio
    enum class Notice { none, noSoundcard, reopening, slowDriver, bigBuffer, unstable, muted, quietInput } shownNotice = Notice::none;

    // The same configuration starting again and again means that the driver keeps rejecting it.
    juce::String lastStart;
    double firstStartTime = 0.0;
    int identicalStarts = 0, reopenAttempts = 0;
    bool gaveUp = false, driverSettingsChanged = false;

    // Set while the soundcard is closed for a moment, to give its driver time to take on new settings.
    std::unique_ptr<juce::XmlElement> reopenState;
    double reopenIn = 0.0;

    // Listens for a guitar that comes in too quietly for the pedals to work as intended.
    float loudestInput = 0.0f;
    int inputTicks = 0;
    bool inputIsQuiet = false;

    juce::Label title;
    juce::TextButton audioSettings { "Audio settings" }, fullScreen { "Full screen" }, quit { "Quit" }, openRecordings { "Open folder" };
    bool isFullScreen = false;
    look::Picture floor;
    std::vector<float> recordingLeft, recordingRight;
    LevelMeter inputMeter, outputMeter;
    Knob inputTrim, outputLevel;
    TunerPedal tunerPedal;
    AmpPanel ampPanel;
    ValveHeat valveHeat;
    std::vector<std::unique_ptr<Pedal>> pedals; // two of each
    std::vector<BoardUnit*> units;              // the same and the amp
    std::array<std::vector<BoardUnit*>, 2> rows; // the signal goes through the upper one first
    std::array<std::unique_ptr<ShelfItem>, rack::Engine::numUnits> shelfItems; // in the usual order
    BoardUnit* dragged = nullptr;
    bool draggedToShelf = false;
    juce::Rectangle<int> slot; // where the dragged pedal will land
    juce::ComponentAnimator animator;
    juce::TextButton savePresetButton { "Save" };
    int presetTicks = 0;
    juce::String midiHint;
    int midiHintTicks = 0;
    bool restartWhenInstalled = false;
    Updater::State loggedUpdate = Updater::State::idle;
    MidiPorts midiPorts; // the first to go, so that nothing arrives for a window that's closing

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
