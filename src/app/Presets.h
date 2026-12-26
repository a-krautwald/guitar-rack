#pragma once

#include "dsp/Engine.h"

#include <juce_data_structures/juce_data_structures.h>

/** Named sounds: every pedal's knobs and footswitch, the amp, and which pedals are on the board in which order.

    Levels that belong to the guitar and the room stay as they are: input trim, gate threshold, output level and mute.
    So does the master tempo, which belongs to the song.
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
    /** Whether a knob, footswitch or the board has changed since. */
    bool isEdited() const;

    /** A changed sound isn't lost when another preset is loaded. It's kept here, until the next time. */
    static constexpr auto unsavedName = "Last unsaved sound";
    /** A built-in one with nothing but the amp. */
    static constexpr auto emptyBoardName = "Empty board";

    /** What's on the board in the order of the signal, and how many of those are in the upper row. */
    struct Board
    {
        std::vector<rack::Engine::Unit> units;
        size_t inUpperRow = 0;
    };
    Board board() const { return { engine.board(), inUpperRow }; }
    void setBoard (const Board&);

    static juce::String describe (const Board&);
    static std::optional<Board> readBoard (const juce::String&);
    /** Before 0.10.0 every pedal was always on the board, and only their order was saved. */
    static std::optional<Board> readOldOrder (const juce::String&);
    /** The built-in presets have a smaller board since 0.10.0. If one was in use as it was, take over its new board. */
    void upgradeBoard();

private:
    Sound capture() const;
    void apply (const Sound&);
    std::optional<Sound> find (const juce::String& name) const;
    static bool same (const Sound&, const Sound&);
    void store();
    bool belongs (const char* id) const;
    void complete (Sound&) const;

    size_t inUpperRow = 0; // the engine has no use for it
    rack::Engine& engine;
    juce::PropertiesFile& settings;
    std::vector<std::pair<juce::String, Sound>> factory, saved;
    juce::String currentName;
    Sound loaded;
};
