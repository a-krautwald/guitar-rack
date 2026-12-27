#include "MidiMap.h"

namespace
{
constexpr std::array<const char*, 4> typeNames { "controller", "note", "program", "bend" };
constexpr std::array<const char*, 6> styleNames { "position", "endless1", "endless2", "endless3", "momentary", "latching" };

template <size_t size>
std::optional<int> indexIn (const std::array<const char*, size>& names, const juce::String& name)
{
    for (size_t i = 0; i < size; ++i)
        if (name == names[i])
            return static_cast<int> (i);
    return {};
}

bool isForSwitch (MidiStyle s) { return s == MidiStyle::momentary || s == MidiStyle::latching; }
} // namespace

juce::String MidiSource::describe() const
{
    const auto what = type == Type::controller ? "CC " + juce::String (number)
                    : type == Type::note       ? "Note " + juce::String (number)
                    : type == Type::program    ? "Program " + juce::String (number + 1)
                                               : juce::String ("Pitch bend");
    return what + ", channel " + juce::String (channel);
}

juce::String MidiSource::shortName() const
{
    switch (type)
    {
        case Type::controller: return "CC " + juce::String (number);
        case Type::note:       return "N " + juce::String (number);
        case Type::program:    return "PC " + juce::String (number + 1);
        case Type::bend:       break;
    }
    return "Bend";
}

std::optional<MidiEvent> MidiEvent::read (const juce::String& device, const juce::MidiMessage& m)
{
    using Type = MidiSource::Type;
    const auto channel = m.getChannel(); // 0 for clock and the like
    if (channel == 0)
        return {};
    if (m.isController())
    {
        if (m.getControllerNumber() >= 120) // all notes off and so on
            return {};
        const auto v = m.getControllerValue();
        return MidiEvent { { device, Type::controller, channel, m.getControllerNumber() }, static_cast<float> (v) / 127.0f, v, v >= 64 };
    }
    if (m.isNoteOnOrOff())
    {
        const auto on = m.isNoteOn();
        return MidiEvent { { device, Type::note, channel, m.getNoteNumber() }, on ? m.getFloatVelocity() : 0.0f, on ? static_cast<int> (m.getVelocity()) : 0, on };
    }
    if (m.isProgramChange())
        return MidiEvent { { device, Type::program, channel, m.getProgramChangeNumber() }, 1.0f, 127, true };
    if (m.isPitchWheel())
    {
        const auto v = m.getPitchWheelValue();
        return MidiEvent { { device, Type::bend, channel, 0 }, static_cast<float> (v) / 16383.0f, v >> 7, v > 8192 };
    }
    return {};
}

//==============================================================================
int MidiMap::steps (MidiStyle style, int raw)
{
    switch (style)
    {
        case MidiStyle::endless1: return raw < 64 ? raw : raw - 128;
        case MidiStyle::endless2: return raw - 64;
        case MidiStyle::endless3: return raw < 64 ? raw : 64 - raw;
        case MidiStyle::position:
        case MidiStyle::momentary:
        case MidiStyle::latching: break;
    }
    return 0;
}

MidiStyle MidiMap::guessStyle (const std::vector<int>& r)
{
    const auto all = [&r] (auto test) { return std::all_of (r.begin(), r.end(), test); };
    if (r.size() < 3 || std::adjacent_find (r.begin(), r.end()) == r.end())
        return MidiStyle::position;
    if (all ([] (int v) { return v >= 48 && v <= 80 && v != 64; }))
        return all ([] (int v) { return v > 64; }) && std::any_of (r.begin(), r.end(), [] (int v) { return v > 72; }) ? MidiStyle::endless3 : MidiStyle::endless2;
    if (all ([] (int v) { return (v >= 1 && v <= 16) || v >= 112; }))
        return MidiStyle::endless1;
    if (all ([] (int v) { return (v >= 1 && v <= 16) || (v >= 65 && v <= 80); }))
        return MidiStyle::endless3;
    return MidiStyle::position;
}

bool MidiMap::isSelector (const juce::Slider& s) { return s.getInterval() >= 1.0 && s.getRange().getLength() / s.getInterval() <= 16.0; }

const MidiMap::Mapping* MidiMap::forTarget (const juce::String& id) const
{
    const auto found = std::find_if (mappings.begin(), mappings.end(), [&id] (auto& m) { return m.target == id; });
    return found != mappings.end() ? &*found : nullptr;
}

const MidiTarget* MidiMap::findTarget (const juce::String& id) const
{
    const auto found = std::find_if (targets.begin(), targets.end(), [&id] (auto& t) { return t.id == id; });
    return found != targets.end() ? &*found : nullptr;
}

void MidiMap::assign (const MidiSource& source, const juce::String& target, MidiStyle style)
{
    std::erase_if (mappings, [&] (auto& m) { return m.target == target || m.source == source; });
    Mapping m;
    m.source = source;
    m.target = target;
    m.style = style;
    mappings.push_back (m);
}

void MidiMap::setStyle (const juce::String& target, MidiStyle style)
{
    if (const auto* m = forTarget (target); m != nullptr && m->style != style)
        assign (MidiSource (m->source), target, style);
}

void MidiMap::remove (const juce::String& target)
{
    std::erase_if (mappings, [&] (auto& m) { return m.target == target; });
}

//==============================================================================
const MidiTarget* MidiMap::handle (const MidiEvent& e, double now)
{
    const auto found = std::find_if (mappings.begin(), mappings.end(), [&e] (auto& m) { return m.source == e.source; });
    const auto* target = found != mappings.end() ? findTarget (found->target) : nullptr;
    if (target == nullptr)
        return nullptr;

    auto& m = *found;
    const auto isProgram = e.source.type == MidiSource::Type::program; // which is never let go
    const auto isNote = e.source.type == MidiSource::Type::note; // some pads never say that they're let go
    const auto pressed = e.press && (isProgram || isNote || ! m.wasDown.value_or (false));
    const auto released = ! e.press && m.wasDown.value_or (false);
    const auto toggled = isProgram || m.wasDown != e.press;
    m.wasDown = e.press;
    m.movedAt = now;

    if (! target->isInUse())
    {
        m.isHolding = false;
        return nullptr;
    }
    if (target->knob == nullptr)
    {
        if (m.style == MidiStyle::latching ? toggled : pressed)
            target->press();
        return nullptr;
    }
    if (isProgram || isNote)
    {
        press (m, *target, e, pressed, released);
        return nullptr;
    }

    auto& knob = *target->knob;
    const auto place = [&knob] { return static_cast<float> (knob.valueToProportionOfLength (knob.getValue())); };
    const auto step = static_cast<float> (knob.getInterval() / knob.getRange().getLength());
    const auto moveTo = [&] (float to)
    {
        knob.setValue (knob.proportionOfLengthToValue (juce::jlimit (0.0f, 1.0f, to)), juce::sendNotificationSync);
        m.sent = place();
    };

    if (m.style != MidiStyle::position)
    {
        const auto count = steps (m.style, e.raw);
        if (isSelector (knob))
        {
            moveTo (place() + step * static_cast<float> (juce::jlimit (-1, 1, count)));
            return nullptr;
        }
        // Small steps add up, even when the knob on the screen has larger ones.
        if (! m.caught || std::abs (place() - m.sent) > 1.0e-4f)
            m.wanted = place();
        m.caught = true;
        m.wanted = juce::jlimit (0.0f, 1.0f, m.wanted + 0.01f * static_cast<float> (count));
        moveTo (m.wanted);
        return nullptr;
    }

    if (pickUp)
    {
        const auto tolerance = juce::jmax (0.02f, 0.6f * step), at = place();
        if (std::abs (at - m.sent) > tolerance) // moved by hand, or by a preset
            m.caught = false;
        if (! m.caught)
            m.caught = std::abs (e.value - at) <= tolerance + 0.012f || (m.last && (*m.last - at) * (e.value - at) <= 0.0f);
        if (! m.caught)
        {
            m.last = e.value;
            return target;
        }
    }
    m.last = e.value;
    moveTo (e.value);
    return nullptr;
}

/** A pad on a knob steps through its positions if there are only a few, or else turns it up full for as long as it's held. */
void MidiMap::press (Mapping& m, const MidiTarget& target, const MidiEvent& e, bool pressed, bool released)
{
    auto& knob = *target.knob;
    if (isSelector (knob))
    {
        if (pressed)
            knob.setValue (knob.getValue() >= knob.getMaximum() ? knob.getMinimum() : knob.getValue() + knob.getInterval(), juce::sendNotificationSync);
        return;
    }
    if (e.source.type == MidiSource::Type::program || ! target.canJumpToFull)
        return;
    if (pressed)
    {
        if (! std::exchange (m.isHolding, true))
            m.before = knob.getValue();
        knob.setValue (knob.getMaximum(), juce::sendNotificationSync);
    }
    else if (released && std::exchange (m.isHolding, false))
        knob.setValue (m.before, juce::sendNotificationSync);
}

//==============================================================================
void MidiMap::learn (const juce::String& target)
{
    learned = target;
    heard.reset();
    raws.clear();
}

MidiMap::Learned MidiMap::hear (const MidiEvent& e, double now)
{
    using Type = MidiSource::Type;
    const auto* target = findTarget (learned);
    if (target == nullptr)
        return {};
    for (auto& m : mappings) // or a button that's let go now would seem to be held later on
        if (m.source == e.source)
            m.wasDown = e.press;

    const auto isSame = heard && *heard == e.source;
    if (! isSame)
    {
        // A jittery neighbour, or a pad being let go
        if ((heard && now - heardAt < 700.0) || (e.source.type == Type::note && ! e.press))
            return {};
        if (target->knob != nullptr && ! isSelector (*target->knob))
        {
            if (e.source.type == Type::program)
                return { false, "That button sends program changes, which can work a switch but not a knob", {} };
            if (e.source.type == Type::note && ! target->canJumpToFull)
                return { false, "Use a knob or a fader for this one, since a pad would turn it up full", {} };
        }
        heard = e.source;
        raws.clear();
    }
    heardAt = now;
    if (raws.size() < 24)
        raws.push_back (e.raw);

    const auto* old = forTarget (learned);
    const auto isPaired = old != nullptr && old->source == e.source;
    auto style = MidiStyle::position;
    if (target->knob == nullptr)
    {
        // A button that starts by switching off must have been left on.
        style = isSame && isPaired ? old->style
              : e.source.type == Type::controller && ! e.press ? MidiStyle::latching : MidiStyle::momentary;
    }
    else if (e.source.type == Type::controller)
        style = guessStyle (raws);

    if (isPaired && old->style == style)
        return {};

    Learned result { true, {}, {} };
    for (const auto& m : mappings)
        if (m.source == e.source && m.target != learned)
            result.takenFrom = m.target;
    assign (e.source, learned, style);
    mappings.back().wasDown = e.press;
    return result;
}

bool MidiMap::stillLearning (double now)
{
    // Pressed once and never let go: it's a latching one.
    if (heard && heard->type == MidiSource::Type::controller && raws.size() == 1 && raws[0] >= 64 && now - heardAt > 1500.0)
        if (auto* m = const_cast<Mapping*> (forTarget (learned)); m != nullptr && m->style == MidiStyle::momentary)
        {
            m->style = MidiStyle::latching;
            raws.push_back (raws[0]); // so that this is decided once
            return true;
        }
    return false;
}

//==============================================================================
void MidiMap::updateLights (double now, const std::function<void (const juce::String&, const juce::MidiMessage&)>& send)
{
    if (! sendLights)
        return;
    for (auto& m : mappings)
    {
        const auto* target = findTarget (m.target);
        if (target == nullptr || (target->knob == nullptr && ! target->isOn) || (target->knob != nullptr && now - m.movedAt < 400.0)) // a motor mustn't fight the hand
            continue;

        const auto inUse = target->isInUse();
        const auto v = ! inUse ? 0 : target->knob != nullptr ? juce::roundToInt (127.0 * target->knob->valueToProportionOfLength (target->knob->getValue()))
                                                             : target->isOn() ? 127 : 0;
        if (std::exchange (m.light, v) == v)
            continue;
        switch (m.source.type)
        {
            case MidiSource::Type::controller: send (m.source.device, juce::MidiMessage::controllerEvent (m.source.channel, m.source.number, v)); break;
            case MidiSource::Type::note:       send (m.source.device, juce::MidiMessage::noteOn (m.source.channel, m.source.number, static_cast<juce::uint8> (v))); break;
            case MidiSource::Type::bend:       send (m.source.device, juce::MidiMessage::pitchWheel (m.source.channel, v == 127 ? 16383 : v << 7)); break;
            case MidiSource::Type::program:    break;
        }
    }
}

void MidiMap::resendLights()
{
    for (auto& m : mappings)
        m.light = -1;
}

//==============================================================================
std::unique_ptr<juce::XmlElement> MidiMap::toXml() const
{
    auto xml = std::make_unique<juce::XmlElement> ("MIDI");
    xml->setAttribute ("pickUp", pickUp);
    xml->setAttribute ("lights", sendLights);
    for (const auto& m : mappings)
    {
        auto* e = xml->createNewChildElement ("MAP");
        e->setAttribute ("target", m.target);
        e->setAttribute ("style", styleNames[static_cast<size_t> (m.style)]);
        e->setAttribute ("device", m.source.device);
        e->setAttribute ("type", typeNames[static_cast<size_t> (m.source.type)]);
        e->setAttribute ("channel", m.source.channel);
        e->setAttribute ("number", m.source.number);
    }
    return xml;
}

void MidiMap::load (const juce::XmlElement* xml)
{
    clear();
    if (xml == nullptr)
        return;
    pickUp = xml->getBoolAttribute ("pickUp", true);
    sendLights = xml->getBoolAttribute ("lights", false);
    for (const auto* e : xml->getChildIterator())
    {
        const auto type = indexIn (typeNames, e->getStringAttribute ("type")), style = indexIn (styleNames, e->getStringAttribute ("style"));
        const auto* target = findTarget (e->getStringAttribute ("target"));
        const auto channel = e->getIntAttribute ("channel"), number = e->getIntAttribute ("number", -1);
        if (! type || ! style || target == nullptr || ! juce::isPositiveAndBelow (channel - 1, 16) || ! juce::isPositiveAndBelow (number, 128)
            || isForSwitch (static_cast<MidiStyle> (*style)) != (target->knob == nullptr))
            continue;
        assign ({ e->getStringAttribute ("device"), static_cast<MidiSource::Type> (*type), channel, number }, target->id, static_cast<MidiStyle> (*style));
    }
}
