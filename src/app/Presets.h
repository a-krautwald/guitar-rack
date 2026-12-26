#pragma once

#include "dsp/Engine.h"

#include <juce_data_structures/juce_data_structures.h>

/** Named sounds: every pedal's knobs and footswitch, the amp, and the order of the board.

    Levels that belong to the guitar and the room stay as they are: input trim, gate threshold, output level and mute.
*/
class Presets
{
public:
    using Sound = juce::NamedValueSet;

    Presets (rack::Engine&, juce::PropertiesFile&);

    juce::StringArray builtIn() const;
    juce::StringArray own() const;
    bool isBuiltIn (const juce::String& name) const { return builtIn().contains (name, true); }
    bool has (const juce::String& name) const       { return isBuiltIn (name) || own().contains (name, true); }

    /** Returns false if there's no such preset. */
    bool load (const juce::String& name);
    /** Keeps the sound as it is now under this name, replacing an older one of your own. */
    void save (const juce::String& name);
    void remove (const juce::String& name);

    /** The last one loaded or saved, or empty. */
    juce::String current() const { return currentName; }
    /** Whether a knob, footswitch or the order has changed since. */
    bool isEdited() const;

    /** A changed sound isn't lost when another preset is loaded. It's kept here, until the next time. */
    static constexpr auto unsavedName = "Last unsaved sound";

    static juce::String describe (const rack::Engine::Order&);
    static std::optional<rack::Engine::Order> readOrder (const juce::String&);

private:
    Sound capture() const;
    void apply (const Sound&);
    std::optional<Sound> find (const juce::String& name) const;
    static bool same (const Sound&, const Sound&);
    void store();
    bool belongs (const char* id) const;
    void complete (Sound&) const;

    rack::Engine& engine;
    juce::PropertiesFile& settings;
    std::vector<std::pair<juce::String, Sound>> factory, saved;
    juce::String currentName;
    Sound loaded;
};
