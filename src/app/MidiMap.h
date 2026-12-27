#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_gui_basics/juce_gui_basics.h>

/** One knob, fader, button or pedal on a MIDI controller. */
struct MidiSource
{
    enum class Type { controller, note, program, bend };

    juce::String device;
    Type type = Type::controller;
    int channel = 1, number = 0;

    bool operator== (const MidiSource&) const = default;
    juce::String describe() const;
    juce::String shortName() const;
};

/** One movement of it. */
struct MidiEvent
{
    MidiSource source;
    float value = 0.0f; // from 0 to 1
    int raw = 0;        // the same in 7 bits
    bool press = false; // or let go

    /** Nothing for clock, notes about the controller itself, and whatever else isn't a movement. */
    static std::optional<MidiEvent> read (const juce::String& device, const juce::MidiMessage&);
};

/** How a controller sends its movements. Endless knobs send steps, in one of three ways. A latching button sends one message for
    each press, on and off in turn, where a momentary one sends on when it's pressed and off when it's let go. */
enum class MidiStyle { position, endless1, endless2, endless3, momentary, latching };

/** Something on the screen that MIDI can move: either a knob or a switch. */
struct MidiTarget
{
    juce::String id, name;               // the id is used in saved settings, so it mustn't change
    juce::Component* control = nullptr;
    std::function<bool()> isInUse;       // a pedal on the shelf can't be stepped on, and its knobs can't be turned
    juce::Slider* knob = nullptr;
    std::function<void()> press;         // for a switch
    std::function<bool()> isOn;          // for a switch that stays on
    bool canJumpToFull = true;           // while a pad is held
};

/** Which part of a controller moves what, and what happens when it does. Lives on the message thread. */
class MidiMap
{
public:
    struct Mapping
    {
        MidiSource source;
        juce::String target;
        MidiStyle style = MidiStyle::position;

    private:
        friend class MidiMap;
        std::optional<float> last;        // where the knob on the controller was
        std::optional<bool> wasDown;
        float sent = 0.0f, wanted = 0.0f; // where it put the one on the screen, and where that would be without its steps
        double before = 0.0, movedAt = -1.0e9;
        bool caught = false, isHolding = false;
        int light = -1;
    };

    std::vector<MidiTarget> targets;
    /** Wait until a knob passes the position of the one on the screen, instead of making it jump. */
    bool pickUp = true;
    /** Tell the controller where everything is, for its lights, rings and motors. */
    bool sendLights = false;

    const std::vector<Mapping>& all() const { return mappings; }
    const Mapping* forTarget (const juce::String& id) const;
    const MidiTarget* findTarget (const juce::String& id) const;

    /** A new pairing replaces whatever either side had before. */
    void assign (const MidiSource&, const juce::String& target, MidiStyle);
    void setStyle (const juce::String& target, MidiStyle);
    void remove (const juce::String& target);
    void clear() { mappings.clear(); }

    /** Moves what belongs to it. Returns a knob that is still waiting to be picked up, if that's why nothing moved. Times are in milliseconds. */
    const MidiTarget* handle (const MidiEvent&, double now);

    /** From here on, the next thing that moves is for this target. Empty to stop. */
    void learn (const juce::String& target);
    const juce::String& learning() const { return learned; }
    struct Learned
    {
        bool changed = false;
        juce::String problem, takenFrom; // the target that it moved until now
    };
    Learned hear (const MidiEvent&, double now);
    /** Call this now and then while learning. Returns true if it has found out more about the button. */
    bool stillLearning (double now);

    /** What has changed since the last call. */
    void updateLights (double now, const std::function<void (const juce::String& device, const juce::MidiMessage&)>& send);
    /** After a controller was plugged in, it has everything to learn. */
    void resendLights();

    std::unique_ptr<juce::XmlElement> toXml() const;
    void load (const juce::XmlElement*);

    static int steps (MidiStyle, int raw);
    /** An endless knob repeats the same few small numbers, which a position never does. */
    static MidiStyle guessStyle (const std::vector<int>& raws);
    /** A knob with only a few positions, such as the type of modulation. */
    static bool isSelector (const juce::Slider&);

private:
    void press (Mapping&, const MidiTarget&, const MidiEvent&, bool pressed, bool released);

    std::vector<Mapping> mappings;
    juce::String learned;
    std::optional<MidiSource> heard;
    std::vector<int> raws;
    double heardAt = 0.0;
};
