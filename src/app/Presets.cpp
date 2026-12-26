#include "Presets.h"

#include <set>

namespace
{
constexpr std::array<const char*, rack::Engine::numUnits> unitNames { "gate", "sustain", "octave", "overdrive", "fuzz", "amp",
                                                                       "modulation", "freeze", "delay", "reverb", "superFreeze" };
constexpr auto boardId = "board", oldOrderId = "order";
using Units = std::vector<rack::Engine::Unit>;
} // namespace

juce::String Presets::describe (const Units& board)
{
    juce::StringArray names;
    for (auto unit : board)
        names.add (unitNames[static_cast<size_t> (unit)]);
    return names.joinIntoString (" ");
}

std::optional<Units> Presets::readBoard (const juce::String& text)
{
    Units units;
    for (const auto& name : juce::StringArray::fromTokens (text, " ", {}))
    {
        const auto found = std::find_if (unitNames.begin(), unitNames.end(), [&] (const char* n) { return name == n; });
        if (found == unitNames.end())
            return {};
        units.push_back (static_cast<rack::Engine::Unit> (found - unitNames.begin()));
    }
    if (std::find (units.begin(), units.end(), rack::Engine::Unit::amp) == units.end())
        return {};
    return units;
}

std::optional<Units> Presets::readOldOrder (const juce::String& text)
{
    const auto units = readBoard (text);
    if (! units || std::set<rack::Engine::Unit> (units->begin(), units->end()).size() != units->size())
        return {};
    const auto all = rack::Engine::withTheRest (*units);
    return Units (all.begin(), all.end());
}

Presets::Presets (rack::Engine& e, juce::PropertiesFile& s) : engine (e), settings (s)
{
    const auto add = [this] (const juce::String& presetName, std::initializer_list<juce::NamedValueSet::NamedValue> changes)
    {
        // Starts from the defaults, so a preset only says what's special about it.
        Sound sound;
        for (auto* p : engine.parameters)
            if (belongs (p->id))
                sound.set (p->id, p->defaultValue);
        for (auto* p : engine.switches)
            if (belongs (p->id))
                sound.set (p->id, p->defaultValue);
        sound.set (boardId, describe ({ rack::Engine::usualOrder.begin(), rack::Engine::usualOrder.end() }));
        for (const auto& c : changes)
        {
            jassert (sound.contains (c.name));
            sound.set (c.name, c.value);
        }
        factory.emplace_back (presetName, std::move (sound));
    };

    // Thick fuzz into a pushed amp, with a little octave for weight.
    add ("Doom", { { boardId, "gate octave fuzz amp reverb" }, { "octaveOn", true }, { "octaveDown", 4.0 }, { "fuzzAmount", 7.0 }, { "fuzzTone", 4.0 },
                   { "ampGain", 4.5 }, { "ampBass", 6.5 }, { "ampMid", 5.5 }, { "ampPresence", 6.5 },
                   { "reverbOn", true }, { "reverbDecay", 2.5 }, { "reverbMix", 1.5 }, { "ampLevel", -2.0 } });

    // Thin and icy instead of thick: the overdrive cuts the lows before the amp, then everything drowns in space.
    add ("Atmospheric black metal", { { boardId, "gate overdrive amp modulation delay reverb" }, { "fuzzOn", false }, { "overdriveOn", true }, { "overdriveDrive", 6.0 }, { "overdriveTone", 7.5 },
                                      { "overdriveLevel", 6.0 }, { "ampGain", 8.0 }, { "ampBass", 3.5 }, { "ampMid", 5.0 },
                                      { "ampTreble", 6.5 }, { "ampPresence", 7.5 },
                                      { "modulationOn", true }, { "modulationSpeed", 2.0 }, { "modulationDepth", 3.5 },
                                      { "delayOn", true }, { "delayTime", 420.0 }, { "delayRepeats", 4.0 }, { "delayMix", 2.0 },
                                      { "reverbOn", true }, { "reverbDecay", 12.0 }, { "reverbTone", 6.0 }, { "reverbMix", 4.0 }, { "ampLevel", -6.0 } });

    // Endless and low. Freeze a chord with Space and play over it.
    add ("Drone", { { boardId, "gate sustain octave fuzz amp superFreeze freeze delay reverb" }, { "sustainOn", true }, { "sustainAmount", 7.0 }, { "octaveOn", true }, { "octaveDown", 8.0 },
                    { "fuzzAmount", 6.0 }, { "fuzzTone", 3.0 }, { "ampGain", 5.0 }, { "ampBass", 7.0 }, { "ampPresence", 6.0 },
                    { "gateRelease", 800.0 }, { "delayOn", true }, { "delayTime", 900.0 }, { "delayRepeats", 6.0 }, { "delayMix", 1.5 },
                    { "reverbOn", true }, { "reverbDecay", 20.0 }, { "reverbTone", 3.5 }, { "reverbMix", 3.5 }, { "ampLevel", -4.0 }, { "freezeFade", 3.0 } });

    // Just the amp, to build a board of your own from.
    add (emptyBoardName, { { boardId, "amp" } });

    if (const auto xml = settings.getXmlValue ("presets"))
        for (const auto* child : xml->getChildIterator())
        {
            Sound sound;
            for (const auto* value : child->getChildIterator())
                sound.set (value->getStringAttribute ("id"), value->getStringAttribute ("value"));
            complete (sound);
            saved.emplace_back (child->getStringAttribute ("name"), std::move (sound));
        }

    // The sound itself was restored with the other settings, along with any edits to the preset.
    if (const auto last = settings.getValue ("preset"); find (last))
    {
        currentName = last;
        loaded = *find (last);
    }
}

/** Fills in what didn't exist yet when the sound was saved. */
void Presets::complete (Sound& sound) const
{
    for (const auto* p : engine.parameters)
        if (belongs (p->id) && ! sound.contains (p->id))
            sound.set (p->id, p->defaultValue);
    for (const auto* p : engine.switches)
        if (belongs (p->id) && ! sound.contains (p->id))
            sound.set (p->id, p->defaultValue);
    if (! readBoard (sound[boardId].toString()))
        sound.set (boardId, describe (readOldOrder (sound[oldOrderId].toString()).value_or (*readOldOrder ("amp"))));
    sound.remove (oldOrderId);
}

bool Presets::belongs (const char* id) const
{
    return id != engine.inputTrimDb.id && id != engine.gateThresholdDb.id && id != engine.outputDb.id && id != engine.muted.id
        && id != engine.tempoBpm.id && id != engine.beatsPerBar.id;
}

juce::StringArray Presets::builtIn() const
{
    juce::StringArray names;
    for (const auto& [presetName, sound] : factory)
        names.add (presetName);
    return names;
}

juce::StringArray Presets::own() const
{
    juce::StringArray names;
    for (const auto& [presetName, sound] : saved)
        names.add (presetName);
    names.sortNatural();
    return names;
}

std::optional<Presets::Sound> Presets::find (const juce::String& wanted) const
{
    for (const auto* list : { &factory, &saved })
        for (const auto& [presetName, sound] : *list)
            if (presetName.equalsIgnoreCase (wanted))
                return sound;
    return {};
}

Presets::Sound Presets::capture() const
{
    Sound sound;
    for (const auto* p : engine.parameters)
        if (belongs (p->id))
            sound.set (p->id, p->load());
    for (const auto* p : engine.switches)
        if (belongs (p->id))
            sound.set (p->id, p->load());
    sound.set (boardId, describe (engine.board()));
    return sound;
}

void Presets::apply (const Sound& sound)
{
    for (auto* p : engine.parameters)
        if (belongs (p->id))
            *p = juce::jlimit (p->min, p->max, static_cast<float> (static_cast<double> (sound.getWithDefault (p->id, p->defaultValue))));
    for (auto* p : engine.switches)
        if (belongs (p->id))
            *p = static_cast<bool> (sound.getWithDefault (p->id, p->defaultValue));
    if (const auto board = readBoard (sound[boardId].toString()))
        engine.setBoard (*board);
    if (! engine.isOnBoard (rack::Engine::Unit::freeze))
        engine.freezeOn = false;
}

bool Presets::same (const Sound& a, const Sound& b)
{
    for (const auto& v : a)
    {
        const auto& other = b[v.name];
        if (v.name.toString() == boardId ? v.value.toString() != other.toString()
                                         : std::abs (static_cast<double> (v.value) - static_cast<double> (other)) > 0.01)
            return false;
    }
    return true;
}

bool Presets::isEdited() const { return currentName.isEmpty() || ! same (capture(), loaded); }

void Presets::upgradeBoard()
{
    const auto before = engine.board();
    if (! isBuiltIn (currentName))
        return;
    if (const auto board = readBoard (loaded[boardId].toString()))
        engine.setBoard (*board);
    if (isEdited())
        engine.setBoard (before);
}

bool Presets::load (const juce::String& wanted)
{
    const auto sound = find (wanted);
    if (! sound)
        return false;

    if (isEdited())
        save (unsavedName);
    apply (*sound);
    currentName = wanted.equalsIgnoreCase (unsavedName) ? juce::String() : wanted; // still unsaved, so it's kept again next time
    loaded = capture();
    store();
    return true;
}

void Presets::save (const juce::String& newName)
{
    jassert (newName.isNotEmpty() && ! isBuiltIn (newName));
    std::erase_if (saved, [&] (const auto& p) { return p.first.equalsIgnoreCase (newName); });
    loaded = capture();
    saved.emplace_back (newName, loaded);
    currentName = newName;
    store();
}

void Presets::remove (const juce::String& unwanted)
{
    std::erase_if (saved, [&] (const auto& p) { return p.first.equalsIgnoreCase (unwanted); });
    if (currentName.equalsIgnoreCase (unwanted))
        currentName.clear();
    store();
}

void Presets::store()
{
    juce::XmlElement xml ("PRESETS");
    for (const auto& [presetName, sound] : saved)
    {
        auto* child = xml.createNewChildElement ("PRESET");
        child->setAttribute ("name", presetName);
        for (const auto& v : sound)
        {
            auto* value = child->createNewChildElement ("VALUE");
            value->setAttribute ("id", v.name.toString());
            value->setAttribute ("value", v.value.isBool() ? juce::String (static_cast<int> (v.value)) : v.value.toString());
        }
    }
    settings.setValue ("presets", &xml);
    settings.setValue ("preset", currentName);
    settings.saveIfNeeded();
}
