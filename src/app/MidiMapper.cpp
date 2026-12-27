#include "MidiMapper.h"

using namespace look;

namespace
{
const juce::Rectangle<int> bar { 12, 5, 1576, 48 };
constexpr std::array<const char*, 6> styleLabels { "Knob or fader", "Endless knob, type 1", "Endless knob, type 2", "Endless knob, type 3",
                                                   "Momentary switch", "Latching switch" };
} // namespace

MidiMapper::Tile::Tile (MidiMap& m, const MidiTarget& t) : Button (t.name), map (m), target (t.id) {}

void MidiMapper::Tile::paintButton (juce::Graphics& g, bool highlighted, bool)
{
    const auto isChosen = map.learning() == target;
    const auto* mapping = map.forTarget (target);
    const auto r = getLocalBounds().toFloat().reduced (1.5f);
    g.setColour (isFlashing ? amber.withAlpha (0.55f) : isChosen ? amber.withAlpha (0.3f) : stage.withAlpha (highlighted ? 0.15f : 0.4f));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (isChosen || highlighted || hasKeyboardFocus (true) ? amber : mapping != nullptr ? bone : bone.withAlpha (0.35f));
    g.drawRoundedRectangle (r, 6.0f, isChosen ? 3.0f : 1.5f);
    if (mapping == nullptr && ! isChosen)
        return;

    const auto tag = r.withSizeKeepingCentre (juce::jmin (r.getWidth() - 4.0f, 58.0f), 22.0f);
    g.setColour (isChosen ? amber : bone);
    g.fillRoundedRectangle (tag, 4.0f);
    g.setColour (ink);
    g.setFont (label (17.0f));
    g.drawFittedText (mapping != nullptr ? mapping->source.shortName() : juce::String ("?"), tag.toNearestInt(), juce::Justification::centred, 1, 0.6f);
}

//==============================================================================
MidiMapper::MidiMapper (MidiMap& m) : map (m)
{
    setTitle ("MIDI mapping");
    setFocusContainerType (FocusContainerType::keyboardFocusContainer);
    message.setFont (label (19.0f));
    message.setColour (juce::Label::textColourId, amber);
    message.setMinimumHorizontalScale (0.7f);
    controllers.setFont (label (15.5f));
    controllers.setColour (juce::Label::textColourId, look::text);
    for (auto* l : { &message, &controllers })
        l->setBorderSize ({});

    style.setTitle ("Kind of knob or switch");
    style.setTooltip ("How the controller sends its movements. It's worked out by itself, so change it only if it doesn't respond as it should");
    style.onChange = [this]
    {
        if (style.getSelectedId() == 0)
            return;
        map.setStyle (map.learning(), static_cast<MidiStyle> (style.getSelectedId() - 1));
        onChange();
    };
    remove.setTooltip ("Take the controller off this one (Delete)");
    remove.onClick = [this] { removeChosen(); };
    pickUp.setTooltip ("On: a knob does nothing until it reaches the position on the screen. Off: the one on the screen jumps to it");
    pickUp.onClick = [this]
    {
        map.pickUp = ! map.pickUp;
        update();
        onChange();
    };
    lights.setTooltip ("Send positions back to the controller, for lights, rings and motor faders");
    lights.onClick = [this]
    {
        map.sendLights = ! map.sendLights;
        map.resendLights();
        update();
        onChange();
    };
    clearAll.onClick = [this]
    {
        map.clear();
        choose ({});
        message.setText ("All mappings cleared. Click a knob or a switch to start again", juce::dontSendNotification);
        onChange();
    };
    done.setTooltip ("Back to playing (Esc)");
    done.onClick = [this] { onDone(); };
    for (auto* c : std::initializer_list<juce::Component*> { &message, &controllers, &style, &remove, &pickUp, &lights, &clearAll, &done })
        addAndMakeVisible (c);
}

void MidiMapper::paint (juce::Graphics& g)
{
    g.fillAll (stage.withAlpha (0.35f));
    g.setColour (panel);
    g.fillRoundedRectangle (bar.toFloat(), 6.0f);
    g.setColour (amber.withAlpha (0.7f));
    g.drawRoundedRectangle (bar.toFloat(), 6.0f, 1.5f);
}

void MidiMapper::resized()
{
    auto r = bar.reduced (12, 9);
    const auto place = [&r] (juce::Component& c, int width)
    {
        c.setBounds (r.removeFromRight (width));
        r.removeFromRight (8);
    };
    place (done, 70);
    place (clearAll, 84);
    place (lights, 92);
    place (pickUp, 100);
    r.removeFromRight (16);
    place (remove, 66);
    place (style, 180);
    r = r.withY (bar.getY() + 3).withHeight (bar.getHeight() - 6);
    message.setBounds (r.removeFromTop (23));
    controllers.setBounds (r);
}

juce::String MidiMapper::nameOf (const juce::String& target) const
{
    const auto* t = map.findTarget (target);
    return t != nullptr ? t->name : target;
}

juce::Button* MidiMapper::tileFor (const juce::String& target) const
{
    for (auto& t : tiles)
        if (t->target == target)
            return t.get();
    return nullptr;
}

void MidiMapper::layOutTiles()
{
    tiles.clear();
    for (const auto& t : map.targets)
    {
        if (! t.isInUse())
            continue;
        auto& tile = *tiles.emplace_back (std::make_unique<Tile> (map, t));
        addAndMakeVisible (tile);
        tile.setBounds (getLocalArea (t.control, t.control->getLocalBounds()));
        tile.onClick = [this, id = t.id] { choose (id); };
    }
}

void MidiMapper::begin()
{
    layOutTiles();
    choose ({});
}

void MidiMapper::choose (const juce::String& target)
{
    map.learn (target);
    const auto* mapping = map.forTarget (target);
    message.setText (target.isEmpty() ? juce::String ("Click a knob or a switch, then move something on your controller")
                                      : nameOf (target) + (mapping != nullptr ? " is on " + mapping->source.describe() + ". Move something else to change it"
                                                                              : juce::String (": now turn a knob or press a button on your controller")),
                     juce::dontSendNotification);
    update();
}

void MidiMapper::removeChosen()
{
    const auto target = map.learning();
    if (map.forTarget (target) == nullptr)
        return;
    map.remove (target);
    choose (target);
    onChange();
}

void MidiMapper::showControllers (const juce::StringArray& connected, const juce::StringArray& unavailable)
{
    juce::StringArray parts;
    if (! connected.isEmpty())
        parts.add ("Connected: " + connected.joinIntoString (", "));
    if (! unavailable.isEmpty())
        parts.add ("In use by another program: " + unavailable.joinIntoString (", "));
    controllers.setText (parts.isEmpty() ? juce::String ("No controller found. Plug one in and it appears here by itself") : parts.joinIntoString (".  "),
                         juce::dontSendNotification);
}

void MidiMapper::hear (const MidiEvent& e, double now)
{
    const auto target = map.learning();
    if (target.isNotEmpty())
    {
        const auto [changed, problem, takenFrom] = map.hear (e, now);
        if (problem.isNotEmpty())
            message.setText (problem, juce::dontSendNotification);
        if (! changed)
            return;
        message.setText (nameOf (target) + " is now on " + e.source.describe() + (takenFrom.isNotEmpty() ? " instead of " + nameOf (takenFrom) : juce::String())
                             + ". Click the next one, or Done",
                         juce::dontSendNotification);
        update();
        onChange();
        return;
    }

    for (const auto& m : map.all())
        if (m.source == e.source)
        {
            if (auto* tile = dynamic_cast<Tile*> (tileFor (m.target)))
                tile->flashUntil = now + 150.0;
            message.setText (e.source.describe() + " moves " + nameOf (m.target), juce::dontSendNotification);
            return;
        }
    message.setText (e.source.describe() + " isn't used yet. Click a knob or a switch to give it", juce::dontSendNotification);
}

void MidiMapper::refresh (double now)
{
    if (map.stillLearning (now))
    {
        update();
        onChange();
    }
    for (auto& t : tiles)
        if (const auto flashing = now < t->flashUntil; std::exchange (t->isFlashing, flashing) != flashing)
            t->repaint();
}

/** Brings the buttons and tiles in line with the map. */
void MidiMapper::update()
{
    const auto* target = map.findTarget (map.learning());
    const auto* mapping = map.forTarget (map.learning());
    style.clear (juce::dontSendNotification);
    if (mapping != nullptr && mapping->source.type == MidiSource::Type::controller)
    {
        const auto first = target->knob != nullptr ? MidiStyle::position : MidiStyle::momentary;
        const auto last = target->knob != nullptr ? MidiStyle::endless3 : MidiStyle::latching;
        for (auto i = static_cast<int> (first); i <= static_cast<int> (last); ++i)
            style.addItem (styleLabels[static_cast<size_t> (i)], i + 1);
        style.setSelectedId (static_cast<int> (mapping->style) + 1, juce::dontSendNotification);
    }
    style.setVisible (style.getNumItems() > 0);
    remove.setVisible (mapping != nullptr);
    pickUp.setButtonText (map.pickUp ? "Pick up: on" : "Pick up: off");
    lights.setButtonText (map.sendLights ? "Lights: on" : "Lights: off");
    clearAll.setEnabled (! map.all().empty());
    for (auto& t : tiles)
    {
        const auto* m = map.forTarget (t->target);
        t->setTooltip (nameOf (t->target) + (m != nullptr ? ": " + m->source.describe() + " on " + m->source.device : juce::String (": not mapped")));
        t->repaint();
    }
}
