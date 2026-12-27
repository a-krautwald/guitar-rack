#include "TempoStrip.h"

using namespace look;

void TempoStrip::Number::mouseDown (const juce::MouseEvent& e)
{
    grabbed = current();
    juce::Label::mouseDown (e);
}

void TempoStrip::Number::mouseDrag (const juce::MouseEvent& e)
{
    if (! isBeingEdited())
        onChange (std::round (grabbed - 0.35f * static_cast<float> (e.getDistanceFromDragStartY())));
}

void TempoStrip::Number::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    wheel += 6.0 * static_cast<double> (w.deltaY);
    if (const auto whole = std::trunc (wheel); std::abs (whole) >= 1.0)
    {
        wheel -= whole;
        onChange (std::round (current()) + static_cast<float> (whole));
    }
}

juce::TextEditor* TempoStrip::Number::createEditorComponent()
{
    auto* box = juce::Label::createEditorComponent();
    box->setInputRestrictions (5, "0123456789.");
    box->setJustification (juce::Justification::centred);
    return box;
}

TempoStrip::TapButton::TapButton() : Button ("Tap")
{
    setTooltip ("Tap the tempo, starting on the first beat of a bar (B)");
    setTriggeredOnMouseDown (true);
}

void TempoStrip::TapButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (ink);
    g.setFont (label (17.0f));
    g.drawText ("Tap", r.removeFromTop (18.0f), juce::Justification::centred);
    drawStomp (g, r, hasKeyboardFocus (true), highlighted, down);
}

//==============================================================================
TempoStrip::TempoStrip (rack::Engine& e) : engine (e)
{
    setTitle ("Tempo");
    number.setFont (label (50.0f));
    number.setColour (juce::Label::textColourId, amber);
    number.setColour (juce::Label::textWhenEditingColourId, amber);
    number.setJustificationType (juce::Justification::centred);
    number.setBorderSize ({});
    number.setMinimumHorizontalScale (0.6f);
    number.setEditable (false, true);
    number.setTitle ("Tempo in beats a minute");
    number.setTooltip ("Drag up or down to change the tempo, or double-click to type it (+ and -)");
    number.setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    number.current = [this] { return engine.tempoBpm.load(); };
    number.onChange = [this] (float bpm) { setTempo (bpm); };
    number.onTextChange = [this]
    {
        const auto typed = number.getText().getFloatValue();
        setTempo (typed > 0.0f ? typed : engine.tempoBpm.load());
    };

    for (int beats = juce::roundToInt (engine.beatsPerBar.min); beats <= juce::roundToInt (engine.beatsPerBar.max); ++beats)
        meter.addItem (juce::String (beats) + "/4", beats);
    meter.setTitle ("Beats in a bar");
    meter.setTooltip ("Beats in a bar");
    meter.onChange = [this] { engine.beatsPerBar = static_cast<float> (meter.getSelectedId()); };

    syncAll.setTooltip ("Make every time and speed on the pedals follow the tempo, or let go of them all. For a single one, click its name on the pedal");
    syncAll.onClick = [this]
    {
        const auto follow = ! allSynced();
        for (auto* t : engine.timings)
            t->follow (follow, engine.tempo());
        if (onSyncChanged)
            onSyncChanged();
        show();
    };
    tap.onClick = [this] { tapAt (juce::Time::getMillisecondCounterHiRes()); };
    for (auto* c : std::initializer_list<juce::Component*> { &number, &meter, &syncAll, &tap })
        addAndMakeVisible (c);
    sync();
}

bool TempoStrip::allSynced() const
{
    return std::all_of (engine.timings.begin(), engine.timings.end(), [] (const auto* t) { return t->synced.load(); });
}

void TempoStrip::sync()
{
    setTempo (engine.tempoBpm.load());
    meter.setSelectedId (juce::roundToInt (engine.beatsPerBar.load()), juce::dontSendNotification);
}

void TempoStrip::setTempo (float bpm)
{
    const auto rounded = 0.1f * std::round (10.0f * juce::jlimit (engine.tempoBpm.min, engine.tempoBpm.max, bpm));
    engine.tempoBpm = rounded;
    const auto isWhole = std::abs (rounded - std::round (rounded)) < 0.05f;
    number.setText (isWhole ? juce::String (juce::roundToInt (rounded)) : juce::String (rounded, 1), juce::dontSendNotification);
}

void TempoStrip::changeTempo (float byBpm) { setTempo (std::round (engine.tempoBpm.load()) + byBpm); }

void TempoStrip::tapAt (double time)
{
    const auto longestGap = 1.25 * 60000.0 / static_cast<double> (engine.tempoBpm.min);
    if (time - lastTap > longestGap)
    {
        taps = 0;
        firstTap = time;
    }
    else if (taps > 0)
        setTempo (std::round (static_cast<float> (60000.0 * taps / (time - firstTap))));
    lastTap = time;
    engine.setBeat (taps++);
}

bool TempoStrip::hasLayers() const
{
    return engine.superLayers.load() + engine.second.superLayers.load() + engine.freezeLayers.load() + engine.second.freezeLayers.load() > 0;
}

void TempoStrip::show()
{
    syncAll.setToggleState (allSynced(), juce::dontSendNotification);
    const auto beat = static_cast<int> (engine.tempo().beat);
    const auto isHolding = hasLayers();
    if (std::exchange (shownBeat, beat) != beat)
        repaint (count);
    if (std::exchange (hadLayers, isHolding) || isHolding)
        repaint (layers);
}

/** A click on the beats starts a new bar. */
void TempoStrip::mouseUp (const juce::MouseEvent& e)
{
    if (count.contains (e.getPosition()) && ! e.mouseWasDraggedSinceMouseDown())
        engine.setBeat (0.0);
}

void TempoStrip::paint (juce::Graphics& g)
{
    face.draw (g, getLocalBounds(), [] (int width, int height, float scale) { return paintTuner (width, height, scale); });
    const auto s = screen.toFloat();
    g.setColour (juce::Colour (0xff2a2622));
    g.fillRoundedRectangle (s.expanded (3.0f), 6.0f);
    g.setGradientFill ({ juce::Colour (0xff120d0b), s.getTopLeft(), juce::Colour (0xff050404), s.getBottomLeft(), false });
    g.fillRoundedRectangle (s, 4.0f);

    g.setColour (dim);
    g.setFont (label (14.0f));
    g.drawText ("beats a minute", number.getBounds().withTop (screen.getBottom() - 17).withBottom (screen.getBottom() - 2), juce::Justification::centred);
    paintCount (g);
    paintLayers (g);
}

void TempoStrip::paintCount (juce::Graphics& g) const
{
    const auto tempo = engine.tempo();
    const auto beat = static_cast<int> (tempo.beat);
    auto lamps = count.withTrimmedTop (9).withHeight (26).toFloat();
    const auto pitch = lamps.getWidth() / static_cast<float> (tempo.beatsPerBar);
    for (int i = 0; i < tempo.beatsPerBar; ++i)
    {
        const auto lit = beat % tempo.beatsPerBar == i;
        const auto lamp = lamps.removeFromLeft (pitch).reduced (2.0f, i == 0 ? 0.0f : 4.0f);
        g.setColour (lit ? (i == 0 ? red : amber) : juce::Colour (0xff2c211b));
        g.fillRoundedRectangle (lamp, 2.5f);
    }
    g.setColour (dim);
    g.setFont (label (16.0f));
    g.drawText ("Bar " + juce::String (beat / tempo.beatsPerBar + 1) + "   Beat " + juce::String (beat % tempo.beatsPerBar + 1),
                count.withTop (screen.getBottom() - 21).withBottom (screen.getBottom() - 3), juce::Justification::centred);
}

void TempoStrip::paintLayers (juce::Graphics& g) const
{
    const juce::Colour ice (0xff8fd0ee);
    const auto tempo = engine.tempo();
    const auto length = [&] (float seconds, bool inBars)
    {
        const auto bars = seconds / (tempo.beatSeconds * static_cast<float> (tempo.beatsPerBar));
        return inBars ? juce::String (bars, 1) + " bars" : juce::String (seconds, 1) + " s";
    };

    auto area = layers;
    // With two freeze pedals on, all their layers and the one that has been on for longest
    const auto frozen = engine.freezeLayers.load() + engine.second.freezeLayers.load();
    const auto secondIsOlder = engine.second.freezeLayers.load() > 0 && (engine.freezeLayers.load() == 0 || engine.second.freezeSeconds.load() > engine.freezeSeconds.load());
    const auto& oldest = engine.controls (secondIsOlder ? 1 : 0);
    const auto left = area.removeFromLeft (80);
    g.setFont (label (14.5f));
    g.setColour (frozen > 0 ? ice : dim.withAlpha (0.7f));
    g.drawText ("Freeze", left.withHeight (17), juce::Justification::left);
    if (frozen > 0)
    {
        g.drawText (juce::String (frozen) + (frozen == 1 ? " layer" : " layers"), left.withTrimmedTop (18).withHeight (17), juce::Justification::left);
        g.setColour (text);
        g.drawText (length (oldest.freezeSeconds.load(), oldest.freezeTiming.synced.load()), left.withTrimmedTop (36).withHeight (17), juce::Justification::left);
    }
    else
        g.drawText ("holds nothing", left.withTrimmedTop (18).withHeight (17), juce::Justification::left);

    if (engine.superLayers.load() + engine.second.superLayers.load() == 0)
    {
        g.setColour (dim);
        g.setFont (label (14.5f));
        g.drawText ("Super freeze layers show here", area, juce::Justification::centred);
        return;
    }

    // The super freeze: full strength in light blue, then the fade, with the time that's left
    struct Layer
    {
        float hold = 0.0f, fade = 0.0f, wholeFade = 0.0f;
        bool inBars = false;
    };
    std::array<Layer, rack::SuperFreeze::mostLayers> shown;
    auto longest = 0.0f;
    for (int copy = 0; copy < rack::Engine::numCopies; ++copy)
    {
        const auto& c = engine.controls (copy);
        if (c.superLayers.load() == 0)
            continue;
        const auto wholeFade = c.superFadeTiming.seconds (tempo);
        longest = juce::jmax (longest, c.superHoldTiming.seconds (tempo) + wholeFade);
        for (size_t i = 0; i < shown.size(); ++i)
        {
            const Layer layer { c.superLayersLeft[i].hold.load(), c.superLayersLeft[i].fade.load(), wholeFade, c.superHoldTiming.synced.load() };
            if (layer.hold + layer.fade <= 0.0f)
                continue;
            // Those of a second pedal start halfway, and take what's free. Beyond eight there's no room.
            const auto start = i + (copy == 0 ? 0 : shown.size() / 2);
            for (size_t j = 0; j < shown.size(); ++j)
                if (auto& place = shown[(start + j) % shown.size()]; place.hold + place.fade <= 0.0f)
                {
                    place = layer;
                    break;
                }
        }
    }
    const auto rowHeight = area.getHeight() / 4;
    for (int i = 0; i < static_cast<int> (shown.size()); ++i)
    {
        const auto [hold, fade, wholeFade, inBars] = shown[static_cast<size_t> (i)];
        const auto column = area.getWidth() / 2;
        const auto cell = juce::Rectangle<int> (area.getX() + (i / 4) * column, area.getY() + (i % 4) * rowHeight, column, rowHeight).reduced (3, 1).toFloat();
        const auto track = cell.withTrimmedRight (46.0f);
        g.setColour (juce::Colour (0xff1a1f24));
        g.fillRoundedRectangle (track, 2.0f);
        if (hold + fade <= 0.0f)
            continue;

        const auto perSecond = track.getWidth() / juce::jmax (longest, hold + fade);
        juce::Path bar;
        bar.startNewSubPath (track.getBottomLeft());
        bar.lineTo (track.getTopLeft());
        const auto end = track.getX() + hold * perSecond;
        const auto start = juce::jlimit (0.15f, 1.0f, fade / juce::jmax (0.1f, wholeFade)); // a fade that's under way has lost height
        bar.lineTo (end, track.getBottom() - track.getHeight() * (hold > 0.0f ? 1.0f : start));
        bar.lineTo (end + fade * perSecond, track.getBottom());
        bar.closeSubPath();
        g.setColour (hold > 0.0f ? ice : ice.withMultipliedBrightness (0.7f));
        g.fillPath (bar);
        g.setColour (text);
        g.setFont (label (13.0f));
        g.drawText (length (hold + fade, inBars), cell.withLeft (track.getRight() + 5.0f), juce::Justification::centredLeft);
    }
}

void TempoStrip::resized()
{
    screen = getLocalBounds().withTrimmedBottom (5).reduced (10).withTrimmedLeft (10).withTrimmedRight (74);
    auto r = screen;
    number.setBounds (r.removeFromLeft (100).withTrimmedBottom (14));
    r.removeFromLeft (6);
    const auto choices = r.removeFromLeft (76).reduced (0, 4);
    meter.setBounds (choices.withHeight (24));
    syncAll.setBounds (choices.withTop (choices.getBottom() - 24));
    r.removeFromLeft (14);
    count = r.removeFromLeft (136);
    r.removeFromLeft (16);
    layers = r.reduced (0, 3);
    tap.setBounds (getWidth() - 74, 3, 58, 72);
}
