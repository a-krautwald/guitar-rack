#include "MainComponent.h"

namespace
{
using namespace look;
using Unit = rack::Engine::Unit;
const juce::Rectangle<int> inputStrip { 16, 64, 150, 772 }, outputStrip { 1434, 64, 150, 772 };
const juce::Rectangle<int> tunerArea { 182, 56, 400, 84 }, tempoArea { 594, 56, 824, 84 }, shelf { 182, 850, 1236, 46 };
const juce::Rectangle<int> board { 173, 150, 1254, 694 };
constexpr int rowLeft = 214, rowWidth = 1172, pedalGap = 26; // the gaps show the cable between the pedals
constexpr std::array<int, 2> rowTops { 160, 520 };
constexpr int cableMargin = 16, betweenRows = 497; // where the cable goes back from the end of the upper row to the start of the lower one
constexpr int shelfPitch = 105;
constexpr float widestUnit = 90.0f;    // of a pedal with plenty of room, for each knob
constexpr float narrowestUnit = 18.5f; // one of everything fits in a row
const juce::Identifier knobKind { "knobKind" };

void log (const juce::String& message)
{
    juce::Logger::writeToLog (juce::Time::getCurrentTime().toString (false, true, true, true) + "  " + message);
}

} // namespace

//==============================================================================
RackLookAndFeel::RackLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, stage);
    setColour (juce::TextButton::buttonColourId, panel);
    setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff9c1f12));
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    setColour (juce::ComboBox::backgroundColourId, panel);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff641410));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::TooltipWindow::backgroundColourId, stage);
    setColour (juce::TooltipWindow::textColourId, text);
    setColour (juce::Label::textColourId, text);
}

void RackLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float position,
                                        float startAngle, float endAngle, juce::Slider& slider)
{
    const auto area = juce::Rectangle<int> (x, y, width, height).toFloat();
    const auto size = juce::jmin (area.getWidth(), area.getHeight());
    const auto centre = area.getCentre();

    g.setColour (slider.findColour (juce::Slider::textBoxTextColourId).withAlpha (0.8f));
    for (int i = 0; i <= 10; ++i)
    {
        const auto angle = startAngle + (endAngle - startAngle) * static_cast<float> (i) / 10.0f;
        const auto isEnd = i % 5 == 0;
        g.drawLine ({ centre.getPointOnCircumference (size * (isEnd ? 0.425f : 0.445f), angle), centre.getPointOnCircumference (size * 0.49f, angle) }, isEnd ? 1.8f : 1.2f);
    }

    const auto kind = static_cast<Finish::Knob> (static_cast<int> (slider.getProperties()[knobKind]));
    drawKnob (g, area.withSizeKeepingCentre (size * 0.80f, size * 0.80f), startAngle + (endAngle - startAngle) * position, kind, slider.hasKeyboardFocus (true));
}

void RackLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour& colour, bool highlighted, bool down)
{
    const auto r = button.getLocalBounds().toFloat().reduced (0.75f);
    g.setColour (down ? colour.darker (0.4f) : highlighted ? colour.brighter (0.15f) : colour);
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (button.hasKeyboardFocus (true) ? amber : bone.withAlpha (highlighted ? 0.8f : 0.4f));
    g.drawRoundedRectangle (r, 3.0f, 1.2f);
}

juce::Font RackLookAndFeel::getTextButtonFont (juce::TextButton&, int) { return look::label (16.5f); }

void RackLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto r = juce::Rectangle<int> (width, height).toFloat().reduced (0.75f);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (box.hasKeyboardFocus (true) ? amber : bone.withAlpha (0.4f));
    g.drawRoundedRectangle (r, 3.0f, 1.2f);

    const auto x = r.getRight() - 15.0f, y = r.getCentreY();
    juce::Path arrow;
    arrow.addTriangle (x - 5.0f, y - 3.0f, x + 5.0f, y - 3.0f, x, y + 4.0f);
    g.setColour (bone);
    g.fillPath (arrow);
}

juce::Font RackLookAndFeel::getComboBoxFont (juce::ComboBox&) { return look::label (16.5f); }
juce::Font RackLookAndFeel::getPopupMenuFont() { return look::label (18.0f); }

juce::Label* RackLookAndFeel::createSliderTextBox (juce::Slider& slider)
{
    // Room for the value on a crowded board.
    auto* box = LookAndFeel_V4::createSliderTextBox (slider);
    box->setFont (look::label (15.5f));
    box->setMinimumHorizontalScale (0.65f);
    box->setBorderSize ({});
    return box;
}

//==============================================================================
SyncButton::SyncButton (const juce::String& knobName, juce::Colour inkColour) : Button (knobName), ink (inkColour)
{
    setClickingTogglesState (true);
    setTooltip ("Click to follow the tempo, and again to let go");
}

void SyncButton::paintButton (juce::Graphics& g, bool highlighted, bool)
{
    const auto on = getToggleState();
    const auto font = look::label (15.5f);
    const auto r = getLocalBounds().toFloat();
    const auto noteWidth = r.getWidth() < 46.0f ? 0.0f : 9.0f; // on a crowded board the name needs the room
    const auto textWidth = juce::jmin (juce::GlyphArrangement::getStringWidth (font, getName()) + 1.0f, r.getWidth() - noteWidth - 4.0f);
    const auto pill = r.withSizeKeepingCentre (juce::jmin (r.getWidth(), textWidth + noteWidth + 8.0f), 17.0f);
    if (on || highlighted || hasKeyboardFocus (true))
    {
        g.setColour (on ? amber : ink.withAlpha (0.22f));
        g.fillRoundedRectangle (pill, 4.0f);
    }
    if (hasKeyboardFocus (true))
    {
        g.setColour (ink);
        g.drawRoundedRectangle (pill.reduced (0.5f), 4.0f, 1.2f);
    }

    const auto content = pill.withSizeKeepingCentre (textWidth + noteWidth, 17.0f);
    g.setColour (on ? look::ink : ink);
    g.setFont (font);
    g.drawFittedText (getName(), content.withWidth (textWidth).toNearestInt(), juce::Justification::centred, 1, 0.65f);

    if (noteWidth <= 0.0f)
        return;

    // A crotchet
    g.setColour ((on ? look::ink : ink).withMultipliedAlpha (on || highlighted ? 1.0f : 0.6f));
    const auto x = content.getRight() - 1.5f, y = content.getCentreY();
    g.fillEllipse (x - 5.5f, y + 1.8f, 5.5f, 4.2f);
    g.fillRect (x - 1.2f, y - 6.0f, 1.2f, 9.6f);
}

Knob::Knob (rack::Parameter& p, juce::Colour inkColour, Finish::Knob kind) : parameter (p)
{
    slider.getProperties().set (knobKind, static_cast<int> (kind));
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxTextColourId, inkColour);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
    slider.setTitle (p.name);
    addAndMakeVisible (slider);

    if (p.timing != nullptr)
    {
        syncButton = std::make_unique<SyncButton> (p.name, inkColour);
        syncButton->onClick = [this]
        {
            parameter.timing->follow (syncButton->getToggleState(), tempo ? tempo() : rack::Tempo());
            sync();
        };
        addAndMakeVisible (*syncButton);
        sync();
        return;
    }
    sync();

    label.setText (p.name, juce::dontSendNotification);
    label.setFont (look::label (15.5f));
    label.setColour (juce::Label::textColourId, inkColour);
    label.setJustificationType (juce::Justification::centred);
    label.setMinimumHorizontalScale (0.65f);
    label.setBorderSize ({});
    addAndMakeVisible (label);
}

void Knob::turn (rack::Parameter& p)
{
    if (std::exchange (turned, &p) == &p)
        return;

    slider.onValueChange = nullptr; // the old one stays as it is
    const juce::String unit (p.unit);
    const auto whole = unit == " dB" || unit == " ms" || ! p.choices.empty();
    slider.textFromValueFunction = nullptr;
    slider.valueFromTextFunction = nullptr;
    slider.setRange (p.min, p.max, whole ? 1.0 : 0.1);
    slider.setNumDecimalPlacesToDisplay (whole ? 0 : 1);
    slider.setTextValueSuffix (p.unit);
    if (! p.choices.empty())
    {
        slider.textFromValueFunction = [&p] (double v) { return juce::String (p.choices[static_cast<size_t> (juce::roundToInt (v))]); };
        slider.valueFromTextFunction = [&p] (const juce::String& typed)
        {
            for (const auto exact : { true, false })
                for (size_t i = 0; i < p.choices.size(); ++i)
                    if (const juce::String choice (p.choices[i]); exact ? choice.equalsIgnoreCase (typed.trim()) : choice.startsWithIgnoreCase (typed.trim()))
                        return static_cast<double> (i);
            return static_cast<double> (p.load());
        };
    }
    slider.setDoubleClickReturnValue (true, p.defaultValue);
    slider.onValueChange = [this] { *turned = static_cast<float> (slider.getValue()); };
}

void Knob::sync()
{
    const auto synced = parameter.timing != nullptr && parameter.timing->synced.load();
    turn (synced ? parameter.timing->division : parameter);
    slider.setValue (turned->load(), juce::dontSendNotification);
    slider.updateText();
    if (syncButton != nullptr)
        syncButton->setToggleState (synced, juce::dontSendNotification);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    const auto name = r.removeFromTop (18);
    label.setBounds (name);
    if (syncButton != nullptr)
        syncButton->setBounds (name);
    slider.setBounds (r);
}

//==============================================================================
Footswitch::Footswitch (rack::Switch& p, const juce::String& name, const juce::String& key) : Button (name), parameter (p)
{
    setClickingTogglesState (true);
    setTooltip (name + " on or off" + (key.isEmpty() ? juce::String() : " (" + key + ")"));
    onStateChange = [this]
    {
        parameter = getToggleState();
        if (auto* parent = getParentComponent())
            parent->repaint();
    };
    sync();
}

void Footswitch::paintGlow (juce::Graphics& g) const
{
    if (getToggleState())
        drawGlow (g, getBounds().toFloat().removeFromTop (18.0f).getCentre());
}

void Footswitch::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    auto r = getLocalBounds().toFloat();
    if (isRocker)
    {
        // An amp's mains switch, which lights up
        const auto frame = r.withTrimmedTop (4.0f).withSizeKeepingCentre (40.0f, 60.0f), rocker = frame.reduced (5.0f);
        const auto on = getToggleState();
        g.setColour (juce::Colour (0xff0b0a0a));
        g.fillRoundedRectangle (frame, 4.0f);
        const auto dark = on ? juce::Colour (0xff8f1408) : juce::Colour (0xff2b0a07), bright = on ? juce::Colour (0xffff5a38) : juce::Colour (0xff43120c);
        g.setGradientFill ({ on ? dark : bright, rocker.getTopLeft(), on ? bright : dark, rocker.getBottomLeft(), false });
        g.fillRoundedRectangle (rocker, 2.0f);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRect (rocker.withSizeKeepingCentre (rocker.getWidth(), 1.5f));
        g.setColour (juce::Colours::white.withAlpha (on ? 0.9f : 0.45f));
        g.fillRect (juce::Rectangle<float> (2.0f, 9.0f).withCentre ({ rocker.getCentreX(), rocker.getY() + 12.0f }));
        g.drawEllipse (juce::Rectangle<float> (8.0f, 8.0f).withCentre ({ rocker.getCentreX(), rocker.getBottom() - 12.0f }), 1.6f);
        g.setColour (hasKeyboardFocus (true) ? amber : juce::Colours::white.withAlpha (highlighted ? 0.5f : 0.2f));
        g.drawRoundedRectangle (frame, 4.0f, hasKeyboardFocus (true) ? 2.0f : 1.0f);
        return;
    }

    const auto light = r.removeFromTop (18.0f).getCentre();
    drawStomp (g, r, hasKeyboardFocus (true), highlighted, down);
    drawLight (g, light, getToggleState());
}

StompButton::StompButton (const juce::String& name, const juce::String& tooltip, juce::Colour inkColour) : Button (name), ink (inkColour)
{
    setTooltip (tooltip);
    setTriggeredOnMouseDown (true); // a foot expects it to happen at once
}

void StompButton::setLit (bool shouldBeLit)
{
    if (std::exchange (lit, shouldBeLit) != shouldBeLit)
        repaint();
}

void StompButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (lit ? amber : ink);
    g.setFont (look::label (16.0f));
    g.drawText (getName(), r.removeFromTop (18.0f), juce::Justification::centred);
    drawStomp (g, r, hasKeyboardFocus (true), highlighted, down);
}

//==============================================================================
void LevelMeter::update (float peak)
{
    const auto db = juce::Decibels::gainToDecibels (peak, -80.0f);
    shownDb = juce::jmax (db, shownDb - 1.2f);
    const auto wasClipping = clipFrames > 0;
    clipFrames = peak >= 0.99f ? 45 : juce::jmax (0, clipFrames - 1);

    // From -60 dB at the bottom to 0 dB at the top
    const auto lit = juce::jlimit (0, segments - 1, 1 + static_cast<int> (std::floor (juce::jmap (shownDb, -60.0f, 0.0f, 0.0f, segments - 1.0f))));
    if (std::exchange (litSegments, lit) != lit || wasClipping != (clipFrames > 0))
        repaint();
}

void LevelMeter::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const auto step = r.getHeight() / segments;
    g.setColour (juce::Colour (0xff060506));
    g.fillRoundedRectangle (r, 4.0f);

    for (int i = 0; i < segments; ++i)
    {
        const auto db = juce::jmap (static_cast<float> (i), 0.0f, segments - 1.0f, -60.0f, 0.0f);
        const auto isTop = i == segments - 1;
        const auto lit = isTop ? clipFrames > 0 : i < litSegments;
        const auto colour = isTop ? red : db > -12.0f ? amber : bone;
        const auto segment = juce::Rectangle<float> (r.getX(), r.getBottom() - step * static_cast<float> (i + 1), r.getWidth(), step).reduced (4.0f, 2.0f);
        g.setColour (lit ? colour : colour.withAlpha (0.10f));
        g.fillRoundedRectangle (segment, 1.5f);
    }
}

//==============================================================================
TunerPedal::TunerPedal (rack::Switch& p) : footswitch (p, "Tuner", "T")
{
    footswitch.setTooltip ("Silences the output while you tune (T)");
    addAndMakeVisible (footswitch);
}

void TunerPedal::show (std::optional<rack::TunerReading> latest)
{
    if (! latest)
    {
        // Keep the last note up briefly, so it doesn't flicker as a string fades.
        if (++silentFrames > 15 && reading)
        {
            reading.reset();
            recentCount = 0;
            repaint();
        }
        return;
    }

    silentFrames = 0;
    if (reading && std::abs (1200.0f * std::log2 (latest->hz / reading->hz)) > 60.0f)
        recentCount = 0;

    recent[static_cast<size_t> (recentCount++ % static_cast<int> (recent.size()))] = latest->hz;
    const auto count = juce::jmin (recentCount, static_cast<int> (recent.size()));
    auto sorted = recent;
    std::sort (sorted.begin(), sorted.begin() + count);
    reading = rack::Tuner::describe (sorted[static_cast<size_t> (count / 2)], 440.0f);
    repaint();
}

void TunerPedal::paint (juce::Graphics& g)
{
    face.draw (g, getLocalBounds(), [] (int width, int height, float scale) { return paintTuner (width, height, scale); });
    footswitch.paintGlow (g);

    const auto screen = getLocalBounds().withTrimmedBottom (5).reduced (10).withTrimmedLeft (10).withTrimmedRight (158).toFloat();
    g.setColour (juce::Colour (0xff2a2622));
    g.fillRoundedRectangle (screen.expanded (3.0f), 6.0f);
    g.setGradientFill ({ juce::Colour (0xff120d0b), screen.getTopLeft(), juce::Colour (0xff050404), screen.getBottomLeft(), false });
    g.fillRoundedRectangle (screen, 4.0f);

    const auto inTune = reading && std::abs (reading->cents) < 3.0f;
    const auto colour = inTune ? green : amber;

    // One bar for every 5 cents, with the centre bar meaning in tune.
    const auto scale = screen.withTrimmedLeft (84.0f).withTrimmedRight (8.0f).withTrimmedTop (7.0f).withHeight (32.0f);
    const auto step = scale.getWidth() / 21.0f;
    const auto active = reading ? juce::roundToInt (reading->cents / 5.0f) : 99;
    for (int i = -10; i <= 10; ++i)
    {
        const auto isCentre = i == 0;
        const auto lit = isCentre ? inTune : reading && ! inTune && (i == active || (active == 0 && i == (reading->cents > 0 ? 1 : -1)));
        const auto height = isCentre ? 32.0f : i % 5 == 0 ? 24.0f : 17.0f;
        g.setColour (lit ? colour : juce::Colour (0xff2c211b));
        g.fillRoundedRectangle (juce::Rectangle<float> (step - 2.5f, height)
                                    .withCentre ({ scale.getX() + step * (static_cast<float> (i) + 10.5f), scale.getCentreY() }), 1.5f);
    }

    g.setFont (look::label (14.0f));
    g.setColour (dim);
    const auto captions = scale.withY (scale.getBottom() + 5.0f).withHeight (16.0f);
    g.drawText ("flat", captions, juce::Justification::left);
    g.drawText ("sharp", captions, juce::Justification::right);

    const auto noteArea = screen.withWidth (84.0f);
    if (reading)
    {
        const auto cents = juce::roundToInt (reading->cents);
        g.drawText (juce::String (reading->hz, 1) + " Hz  " + (cents > 0 ? "+" : "") + juce::String (cents), captions, juce::Justification::centred);
        g.setColour (colour);
        g.setFont (look::label (62.0f));
        g.drawText (juce::MidiMessage::getMidiNoteName (reading->midiNote, true, true, 4), noteArea, juce::Justification::centred);
    }
    else
    {
        g.setFont (look::label (15.0f));
        g.drawFittedText ("Play a single string", noteArea.reduced (8.0f, 0.0f).toNearestInt(), juce::Justification::centred, 2);
    }

    g.setColour (ink);
    g.setFont (look::title (29.0f));
    const auto side = getLocalBounds().withLeft (getWidth() - 156).withRight (footswitch.getX() - 2);
    g.drawText ("Tuner", side.withTop (8).withHeight (32), juce::Justification::centred);
    if (footswitch.getToggleState())
    {
        drawTape (g, "Silenced", side.withTop (43).withHeight (28).toFloat().getCentre(), 84.0f, -2.0f);
        return;
    }
    g.setFont (look::label (14.0f));
    g.drawFittedText ("Step on it for silence", side.withTop (40).withHeight (34), juce::Justification::centredTop, 2, 1.0f);
}

void TunerPedal::resized()
{
    footswitch.setBounds (getWidth() - 74, 3, 58, 72);
}

//==============================================================================
RemoveButton::RemoveButton (const juce::String& pedalName) : Button ("Take " + pedalName + " off the board")
{
    setTooltip ("Take it off the board. Its knobs stay as they are");
    setWantsKeyboardFocus (false); // the Delete key does the same
}

void RemoveButton::paintButton (juce::Graphics& g, bool highlighted, bool) { drawCross (g, getLocalBounds().toFloat().reduced (2.0f), highlighted); }

BoardUnit::BoardUnit (rack::Engine::Item i, const juce::String& name) : Component (name), item (i), remove (name) { addChildComponent (remove); } // appears with the mouse

void BoardUnit::letBodyBeDragged()
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    for (auto* c : getChildren())
        c->setMouseCursor (juce::MouseCursor::NormalCursor);
    remove.toFront (false);
}

void BoardUnit::mouseDown (const juce::MouseEvent& e) { grabbedAt = e.getPosition(); }

void BoardUnit::mouseDrag (const juce::MouseEvent& e)
{
    dragging = dragging || e.getDistanceFromDragStart() > 5;
    if (dragging && onDrag)
        onDrag (e.getEventRelativeTo (getParentComponent()).getPosition() - grabbedAt);
}

void BoardUnit::mouseUp (const juce::MouseEvent&)
{
    if (std::exchange (dragging, false) && onDrop)
        onDrop();
}

void BoardUnit::resized() { remove.setBounds (getWidth() - 25, 1, 24, 24); }

void BoardUnit::sync()
{
    for (auto& k : knobs)
        k->sync();
}

//==============================================================================
Pedal::Pedal (rack::Engine::Item i, const juce::String& name, const juce::String& key, rack::Switch* onOff,
              std::initializer_list<rack::Parameter*> parameters)
    : BoardUnit (i, name), ink (finishFor (i.unit).print.interpolatedWith (finishFor (i.unit).body.getPerceivedBrightness() > 0.5f ? juce::Colours::black : juce::Colours::white, 0.3f))
{
    for (auto* p : parameters)
        addAndMakeVisible (*knobs.emplace_back (std::make_unique<Knob> (*p, ink, finishFor (item.unit).knob)));
    if (onOff != nullptr)
    {
        footswitch = std::make_unique<Footswitch> (*onOff, name, key);
        addAndMakeVisible (*footswitch);
    }
    letBodyBeDragged();
}

void Pedal::setCaption (const juce::String& newCaption)
{
    if (std::exchange (caption, newCaption) != newCaption)
        repaint();
}

StompButton& Pedal::addStomp (const juce::String& name, const juce::String& tooltip)
{
    auto& stomp = *stomps.emplace_back (std::make_unique<StompButton> (name, tooltip, ink));
    stomp.setMouseCursor (juce::MouseCursor::NormalCursor);
    addAndMakeVisible (stomp);
    return stomp;
}

float Pedal::widthNeeded() const { return static_cast<float> (knobs.size()) + (stomps.empty() ? 1.5f : 2.0f); }

void Pedal::switchOn()
{
    // A freeze is the exception, since it would grab whatever is playing.
    if (footswitch != nullptr && item.unit != Unit::freeze)
        footswitch->setToggleState (true, juce::sendNotification);
}

void Pedal::sync()
{
    BoardUnit::sync();
    if (footswitch != nullptr)
        footswitch->sync();
}

void Pedal::paint (juce::Graphics& g)
{
    const auto on = footswitch == nullptr || footswitch->getToggleState();
    faces[on ? 1 : 0].draw (g, getLocalBounds(), [this, on] (int width, int height, float scale) { return paintPedal (item.unit, width, height, scale, on); },
                           isMoving && isMoving());
    if (footswitch != nullptr)
        footswitch->paintGlow (g);

    const auto margin = juce::jmin (8, getWidth() / 18);
    const auto name = juce::Rectangle<int> (margin, 233, getWidth() - 2 * margin, 42);
    auto lettering = look::title (38.0f);
    const auto width = juce::GlyphArrangement::getStringWidth (lettering, getName());
    if (width > static_cast<float> (name.getWidth()))
        lettering = lettering.withHeight (38.0f * juce::jmax (0.3f, 0.96f * static_cast<float> (name.getWidth()) / width));
    g.setFont (lettering);
    g.setColour (ink.withMultipliedAlpha (on ? 1.0f : 0.75f));
    g.drawText (getName(), name, juce::Justification::centred, false);

    const auto below = juce::Point<float> (static_cast<float> (getWidth()) * 0.5f, 288.0f);
    if (on && caption.isNotEmpty())
        drawTape (g, caption, below, static_cast<float> (getWidth()) - 34.0f, item.unit == Unit::freeze ? 1.3f : -1.3f);
    else if (! on)
    {
        g.setFont (look::label (14.0f));
        g.drawText ("Bypassed", juce::Rectangle<float> (static_cast<float> (getWidth()), 18.0f).withCentre (below), juce::Justification::centred);
    }
}

void Pedal::resized()
{
    BoardUnit::resized();
    const auto count = static_cast<int> (knobs.size());
    const auto width = juce::jmin (104, (getWidth() - 12) / count);
    for (int i = 0; i < count; ++i)
        knobs[static_cast<size_t> (i)]->setBounds (getWidth() / 2 - count * width / 2 + i * width, 9, width, 116);
    std::vector<juce::Component*> switches;
    if (footswitch != nullptr)
        switches.push_back (footswitch.get());
    for (auto& stomp : stomps)
        switches.push_back (stomp.get());

    const auto total = static_cast<int> (switches.size());
    const auto size = juce::jmin (92, (getWidth() - 12) / total);
    const auto gap = total > 1 ? juce::jmin (24, (getWidth() - 12 - total * size) / (total - 1)) : 0;
    auto x = (getWidth() - total * size - (total - 1) * gap) / 2;
    for (auto* c : switches)
    {
        c->setBounds (x, 124, size, 112);
        x += size + gap;
    }
}

//==============================================================================
ShelfItem::ShelfItem (Unit u) : Button ({}), unit (u) { setMouseCursor (juce::MouseCursor::DraggingHandCursor); }

void ShelfItem::offer (const BoardUnit& next)
{
    setName (next.getName());
    setButtonText (next.getName());
    setTooltip ((next.item.copy == 0 ? "Click to put it on the board" : "Click to put a second one on the board") + juce::String (", or drag it to where you want it"));
}

void ShelfItem::paintButton (juce::Graphics& g, bool highlighted, bool)
{
    const auto area = getLocalBounds();
    const auto box = area.withWidth (38).withSizeKeepingCentre (36, 35);
    picture.draw (g, box, [this] (int width, int height, float scale)
    {
        // The real thing, seen from further away
        const auto large = unit == Unit::amp ? paintAmp (300, pedalHeight, 1.0f, true) : paintPedal (unit, 310, pedalHeight - 24, 1.0f, true);
        juce::Image small (juce::Image::ARGB, juce::roundToInt (static_cast<float> (width) * scale), juce::roundToInt (static_cast<float> (height) * scale), true, juce::SoftwareImageType());
        juce::Graphics s (small);
        s.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        s.drawImage (large, small.getBounds().toFloat());
        return small;
    });
    if (highlighted || hasKeyboardFocus (true))
    {
        g.setColour (amber);
        g.drawRoundedRectangle (box.toFloat().expanded (1.0f), 4.0f, 2.0f);
    }
    g.setColour (highlighted ? juce::Colours::white : look::text);
    g.setFont (look::label (16.0f));
    g.drawFittedText (getName(), area.withTrimmedLeft (42), juce::Justification::centredLeft, 1, 0.7f);
}

void ShelfItem::mouseDrag (const juce::MouseEvent& e)
{
    dragging = dragging || e.getDistanceFromDragStart() > 5;
    if (dragging && onDrag)
        onDrag (e.getEventRelativeTo (getParentComponent()).getPosition());
}

void ShelfItem::mouseUp (const juce::MouseEvent& e)
{
    if (! std::exchange (dragging, false))
    {
        Button::mouseUp (e);
        return;
    }
    setState (buttonNormal); // so that it doesn't count as a click
    if (onDrop)
        onDrop();
}

//==============================================================================
AmpPanel::AmpPanel (rack::Engine& engine)
    : BoardUnit (Unit::amp, "Amp"), ampSwitch (engine.ampOn, "Amp", "6"), cabinetSwitch (engine.cabinetOn, "Speaker cabinet", "7")
{
    for (auto* p : { &engine.ampGain, &engine.ampPresence, &engine.ampLevelDb, &engine.ampBass, &engine.ampMid, &engine.ampTreble })
        addAndMakeVisible (*knobs.emplace_back (std::make_unique<Knob> (*p, ink, Finish::Knob::black)));
    ampSwitch.isRocker = cabinetSwitch.isRocker = true;
    addAndMakeVisible (ampSwitch);
    addAndMakeVisible (cabinetSwitch);
    letBodyBeDragged();
}

void AmpPanel::sync()
{
    BoardUnit::sync();
    ampSwitch.sync();
    cabinetSwitch.sync();
}

void AmpPanel::switchOn() { ampSwitch.setToggleState (true, juce::sendNotification); }

void AmpPanel::paint (juce::Graphics& g)
{
    const auto on = ampSwitch.getToggleState();
    faces[on ? 1 : 0].draw (g, getLocalBounds(), [on] (int width, int height, float scale) { return paintAmp (width, height, scale, on); }, isMoving && isMoving());

    // Name plate
    const auto badge = juce::Rectangle<int> (62, 26).withPosition (grille().getX() + 6, grille().getY() + 6).toFloat();
    g.setGradientFill ({ juce::Colour (0xffd9d5cc), badge.getTopLeft(), juce::Colour (0xff8a867e), badge.getBottomRight(), false });
    g.fillRoundedRectangle (badge, 3.0f);
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.drawRoundedRectangle (badge, 3.0f, 1.0f);
    g.setColour (ink);
    g.setFont (look::title (22.0f));
    g.drawText ("Amp", badge, juce::Justification::centred);

    g.setFont (look::label (15.5f));
    for (const auto* s : { &ampSwitch, &cabinetSwitch })
        g.drawFittedText (s == &ampSwitch ? "Amp" : "Cabinet", s->getX() - 4, s->getY() - 14, s->getWidth() + 8, 18, juce::Justification::centred, 1, 0.65f);
}

void AmpPanel::resized()
{
    BoardUnit::resized();
    const auto plate = look::ampPlate (getLocalBounds()).reduced (4, 6);
    const auto switches = juce::jlimit (44, 80, plate.getWidth() / 4), column = (plate.getWidth() - switches) / 3, row = plate.getHeight() / 2;
    for (size_t i = 0; i < knobs.size(); ++i)
        knobs[i]->setBounds (plate.getX() + static_cast<int> (i % 3) * column, plate.getY() + static_cast<int> (i / 3) * row, column, row - 2);
    ampSwitch.setBounds (plate.getRight() - switches, plate.getY() + 14, switches, row - 16);
    cabinetSwitch.setBounds (plate.getRight() - switches, plate.getY() + row + 14, switches, row - 16);
}

//==============================================================================
ScaledView::ScaledView (std::unique_ptr<juce::Component> c)
    : content (std::move (c)), designSize (content->getWidth(), content->getHeight())
{
    setOpaque (true);
    addAndMakeVisible (*content);
    setSize (designSize.x, designSize.y);
}

void ScaledView::paint (juce::Graphics& g) { g.fillAll (stage); }

void ScaledView::resized()
{
    const auto design = juce::Rectangle<int> (designSize.x, designSize.y).toFloat();
    content->setTransform (juce::RectanglePlacement (juce::RectanglePlacement::centred)
                               .getTransformToFit (design, getLocalBounds().toFloat()));
}

//==============================================================================
juce::File MainComponent::defaultRecordingsFolder()
{
    return juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Guitar Rack");
}

/** One of each pedal. */
void MainComponent::makePedals (int copy)
{
    auto& c = engine.controls (copy);
    const auto make = [this, copy] (Unit unit, const juce::String& name, const juce::String& key, rack::Switch* onOff, std::initializer_list<rack::Parameter*> parameters) -> Pedal&
    {
        const auto isFirst = copy == 0;
        return *pedals.emplace_back (std::make_unique<Pedal> (rack::Engine::Item { unit, copy }, isFirst ? name : name + " " + juce::String (copy + 1),
                                                              isFirst ? key : juce::String(), onOff, parameters));
    };
    const auto withKey = [copy] (const juce::String& tooltip, const char* key) { return copy == 0 ? tooltip + " (" + key + ")" : tooltip; };

    make (Unit::gate, "Noise gate", "1 or G", &c.gateOn, { &c.gateThresholdDb, &c.gateReleaseMs })
        .knobs[0]->slider.setTooltip ("Turn up until the hum stops when you're not playing");
    make (Unit::sustain, "Sustain", "2", &c.sustainOn, { &c.sustainAmount, &c.sustainLevelDb });
    make (Unit::octave, "Octave", "3", &c.octaveOn, { &c.octaveDown, &c.octaveDry });
    make (Unit::overdrive, "Overdrive", "4", &c.overdriveOn, { &c.overdriveDrive, &c.overdriveTone, &c.overdriveLevelDb });
    make (Unit::fuzz, "Fuzz", "5", &c.fuzzOn, { &c.fuzzAmount, &c.fuzzTone, &c.fuzzLevelDb });
    make (Unit::modulation, "Modulation", "8", &c.modulationOn, { &c.modulationType, &c.modulationSpeed, &c.modulationDepth });

    auto& superFreeze = make (Unit::superFreeze, "Super freeze", {}, nullptr, { &c.superHold, &c.superFade, &c.superLevelDb });
    superFreeze.addStomp ("Freeze", withKey ("Hold what you're playing as a new layer, which fades out by itself", "S")).onClick = [&c] { c.triggerSuperFreeze(); };
    superFreeze.addStomp ("Clear", withKey ("Let go of every layer", "C")).onClick = [&c] { c.clearSuperFreeze(); };
    superFreeze.knobs[0]->slider.setTooltip ("How long each layer stays before it starts to fade");
    superFreeze.knobs[1]->slider.setTooltip ("How long the fade takes");

    auto& freeze = make (Unit::freeze, "Freeze", "F or Space", &c.freezeOn, { &c.freezeLevelDb, &c.freezeFade });
    freeze.addStomp ("Add", withKey ("Add what you're playing to the frozen sound", "A")).onClick = [this, &freeze] { addToFreeze (freeze); };

    make (Unit::delay, "Delay", "D", &c.delayOn, { &c.delayMs, &c.delayRepeats, &c.delayTone, &c.delayMix });
    make (Unit::reverb, "Reverb", "V", &c.reverbOn, { &c.reverbSeconds, &c.reverbTone, &c.reverbMix });
}

MainComponent::MainComponent (juce::PropertiesFile& settingsToUse, std::unique_ptr<juce::AudioDeviceManager> manager,
                              juce::File recordingsFolder)
    : presets (engine, settingsToUse),
      recorder (std::move (recordingsFolder)),
      settings (settingsToUse),
      devices (std::move (manager)),
      inputTrim (engine.inputTrimDb, text, Finish::Knob::ivory),
      outputLevel (engine.outputDb, text, Finish::Knob::ivory),
      tunerPedal (engine.tunerOn),
      ampPanel (engine)
{
    setLookAndFeel (&lookAndFeel);
    setWantsKeyboardFocus (true);

    title.setText ("Guitar Rack", juce::dontSendNotification);
    title.setFont (look::title (32.0f));
    title.setColour (juce::Label::textColourId, bone);
    status.setFont (look::label (16.0f));
    status.setColour (juce::Label::textColourId, dim);
    status.setJustificationType (juce::Justification::centredRight);

    for (auto* c : std::initializer_list<juce::Component*> { &title, &status, &notice, &updates, &mapMidi, &audioSettings, &fullScreen, &record, &openRecordings, &inputChoice, &outputChoice, &inputMeter,
                                                             &outputMeter, &inputTrim, &outputLevel, &mute, &tunerPedal, &tempoStrip, &presetChoice, &savePresetButton })
        addAndMakeVisible (c);
    for (int copy = 0; copy < rack::Engine::numCopies; ++copy)
        makePedals (copy);
    for (auto& p : pedals)
        units.push_back (p.get());
    units.push_back (&ampPanel);
    for (auto* p : units)
    {
        addAndMakeVisible (p);
        p->onDrag = [this, p] (juce::Point<int> topLeft) { drag (*p, topLeft); };
        p->onDrop = [this] { drop(); };
        p->isMoving = [this, p] { return animator.isAnimating (p); };
        p->remove.onClick = [this, p] { takeOffBoard (*p); };
    }
    for (size_t i = 0; i < shelfItems.size(); ++i)
    {
        const auto unit = rack::Engine::usualOrder[i];
        auto& item = *(shelfItems[i] = std::make_unique<ShelfItem> (unit));
        addChildComponent (item);
        item.onClick = [this, unit]
        {
            if (auto* p = nextOnShelf (unit))
                addToBoard (*p);
        };
        item.onDrag = [this, unit] (juce::Point<int> mouse)
        {
            if (auto* p = dragged != nullptr ? dragged : nextOnShelf (unit))
                drag (*p, mouse - juce::Point<int> (p->getWidth() / 2, pedalHeight / 2));
        };
        item.onDrop = [this] { drop(); };
    }
    for (auto& p : pedals)
        for (auto& k : p->knobs)
            k->tempo = [this] { return engine.tempo(); };
    tempoStrip.onSyncChanged = [this]
    {
        for (auto& p : pedals)
            p->sync();
    };
    animator.addChangeListener (this);
    presetChoice.setTitle ("Preset");
    presetChoice.onChange = [this] { presetChosen(); };
    savePresetButton.setTooltip ("Keep this sound as a preset of your own");
    savePresetButton.onClick = [this] { askForPresetName(); };
    addAndMakeVisible (steam);
    addChildComponent (noticeAction);
    addChildComponent (quit);
    addChildComponent (midiMapper);
    addChildComponent (updatePanel);

    addMidiTargets();
    mapMidi.setTooltip ("Use a MIDI controller for the knobs and switches");
    mapMidi.onClick = [this] { setMapping (true); };
    midiMapper.onDone = [this] { setMapping (false); };
    midiMapper.onChange = [this] { midiChanged(); };
    midiPorts.onMessage = [this] (const juce::String& device, const juce::MidiMessage& m) { midiArrived (device, m, juce::Time::getMillisecondCounterHiRes()); };
    midiPorts.onChange = [this]
    {
        log ("MIDI controllers: " + (midiPorts.connected().isEmpty() ? juce::String ("none") : midiPorts.connected().joinIntoString (", "))
             + (midiPorts.unavailable().isEmpty() ? juce::String() : ". Didn't open: " + midiPorts.unavailable().joinIntoString (", ")));
        midi.resendLights();
        midiMapper.showControllers (midiPorts.connected(), midiPorts.unavailable());
    };
    sendMidi = [this] (const juce::String& device, const juce::MidiMessage& m) { midiPorts.send (device, m); };

    updates.setTooltip ("See whether there's a newer version");
    updates.onClick = [this] { setShowingUpdates (true); };
    updatePanel.onCheck = [this] { updater.check(); };
    updatePanel.onInstall = [this]
    {
        restartWhenInstalled = true;
        updater.install();
    };
    updatePanel.onRestart = [this] { if (onRestart) onRestart (updater.app); };
    updatePanel.onToggleChecks = [this]
    {
        settings.setValue ("checkForUpdates", ! checksForUpdates());
        settings.saveIfNeeded();
    };
    updatePanel.onClose = [this] { setShowingUpdates (false); };

    notice.setFont (look::label (17.0f));
    notice.setColour (juce::Label::textColourId, amber);
    notice.setJustificationType (juce::Justification::centredRight);

    audioSettings.onClick = [this] { showAudioSettings(); };
    noticeAction.onClick = [this]
    {
        switch (shownNotice)
        {
            case Notice::noSoundcard: openSoundcard(); break;
            case Notice::slowDriver:  switchToSoundcardDriver(); break;
            case Notice::bigBuffer:   showDriverSettings(); break;
            case Notice::unstable:    openSoundcard(); break;
            case Notice::muted:       mute.setToggleState (false, juce::sendNotification); break;
            case Notice::quietInput:  settings.setValue ("quietInputDismissed", true); break;
            case Notice::reopening:
            case Notice::none:        break;
        }
    };
    fullScreen.setTooltip ("Switch between full screen and a window (F11)");
    fullScreen.onClick = [this] { if (onFullScreen) onFullScreen (! isFullScreen); };
    quit.onClick = [this] { if (onQuit) onQuit(); };
    record.setTooltip ("Record a sample (R). Your guitar without the pedals is saved alongside it");
    record.onClick = [this] { toggleRecording(); };
    openRecordings.onClick = [this]
    {
        recorder.directory().createDirectory();
        (recorder.file().existsAsFile() ? recorder.file() : recorder.directory()).revealToUser();
    };
    outputChoice.setTitle ("Output");
    outputChoice.setTextWhenNothingSelected ("No output");
    outputChoice.onChange = [this] { chooseOutput(); };
    inputChoice.setTitle ("Guitar input");
    inputChoice.onChange = [this]
    {
        if (inputChoice.getSelectedId() > 0)
            inputIndex = inputChoice.getSelectedId() - 1;
    };

    mute.setClickingTogglesState (true);
    mute.setTooltip ("Silence the output (M)");
    mute.onStateChange = [this]
    {
        engine.muted = mute.getToggleState();
        mute.setButtonText (mute.getToggleState() ? "Muted" : "Mute");
    };

    sendLookAndFeelChange(); // the value boxes were made before the look was known
    loadSettings();
    setSize (designWidth, designHeight);

    if (devices != nullptr)
    {
        openSoundcard();
        devices->addAudioCallback (this);
        devices->addChangeListener (this);
    }
    startTimerHz (30);
}

MainComponent::~MainComponent()
{
    stopTimer();
    animator.removeChangeListener (this);
    settingsWindow.deleteAndZero(); // it refers to the device manager
    if (devices != nullptr)
    {
        devices->removeChangeListener (this);
        devices->removeAudioCallback (this);
    }
    saveSettings();
    setLookAndFeel (nullptr);
}

void MainComponent::paint (juce::Graphics& g)
{
    floor.draw (g, getLocalBounds(), [] (int width, int height, float) { return paintFloor (width, height, board, shelf, { inputStrip, outputStrip }); });

    g.setColour (bone);
    g.setFont (look::title (25.0f));
    g.drawText ("Input", inputStrip.withHeight (40), juce::Justification::centred);
    g.drawText ("Output", outputStrip.withHeight (40), juce::Justification::centred);

    const auto isAdding = dragged != nullptr && ! draggedToShelf;
    for (size_t row = 0; row < rows.size(); ++row)
    {
        const auto isTarget = isAdding && std::find (rows[row].begin(), rows[row].end(), dragged) != rows[row].end();
        if (! rows[row].empty() && ! isTarget)
            continue;

        const auto space = (isTarget ? slot : juce::Rectangle<int> (rowLeft, rowTops[row], rowWidth, pedalHeight)).toFloat().reduced (2.0f);
        g.setColour (stage.withAlpha (0.8f));
        g.fillRoundedRectangle (space, 10.0f);
        g.setColour (isTarget ? amber : dim.withAlpha (0.5f));
        g.drawRoundedRectangle (space, 10.0f, 2.0f);
        g.setColour (isTarget ? amber : dim);
        g.setFont (look::label (18.0f));
        g.drawFittedText (isTarget ? "Here" : "Drag a pedal here, or click one on the shelf", space.toNearestInt().reduced (8).removeFromTop (90), juce::Justification::centred, 2);
    }
    const auto cables = juce::Rectangle<int>::leftTopRightBottom (inputStrip.getRight(), rowTops[0], outputStrip.getX(), rowTops[1] + pedalHeight).expanded (8);
    if (g.clipRegionIntersects (cables)) // not when only a meter is redrawn
        drawSignalPath (g);

    g.setColour (bone);
    g.setFont (look::title (25.0f));
    g.drawText ("Shelf", shelf.withWidth (76), juce::Justification::centred);
    if (dragged != nullptr)
    {
        g.setColour (draggedToShelf ? amber : dim.withAlpha (0.6f));
        g.drawRoundedRectangle (shelf.toFloat().reduced (1.0f), 6.0f, 2.0f);
    }
    const auto numShelved = std::count_if (shelfItems.begin(), shelfItems.end(), [] (const auto& item) { return item->isVisible(); });
    const auto hint = shelf.withTrimmedLeft (88 + shelfPitch * static_cast<int> (numShelved)).withTrimmedRight (8);
    if (hint.getWidth() > 280)
    {
        g.setColour (dim);
        g.setFont (look::label (16.0f));
        g.drawFittedText (numShelved == 0 ? "Everything is on the board. Drag one here to take it off" : "Click a pedal to add it, or drag it to its place",
                          hint, juce::Justification::centredLeft, 1, 1.0f);
    }
}

/** From the input along the upper row, back between the rows, and along the lower row to the output. */
juce::Path MainComponent::signalPath() const
{
    const auto from = static_cast<float> (inputStrip.getRight()), to = static_cast<float> (outputStrip.getX());
    const auto upper = static_cast<float> (rowTops[0] + pedalHeight / 2), lower = static_cast<float> (rowTops[1] + pedalHeight / 2);
    const auto left = static_cast<float> (rowLeft - cableMargin), right = static_cast<float> (rowLeft + rowWidth + cableMargin);

    juce::Path cable;
    cable.startNewSubPath (from, upper);
    cable.lineTo (right, upper);
    cable.lineTo (right, betweenRows);
    cable.lineTo (left, betweenRows);
    cable.lineTo (left, lower);
    cable.lineTo (to, lower);
    return cable.createPathWithRoundedCorners (16.0f);
}

void MainComponent::drawSignalPath (juce::Graphics& g) const
{
    drawCable (g, signalPath());

    const auto from = static_cast<float> (inputStrip.getRight()), to = static_cast<float> (outputStrip.getX());
    const auto left = static_cast<float> (rowLeft - cableMargin), right = static_cast<float> (rowLeft + rowWidth + cableMargin);
    for (size_t row = 0; row < rows.size(); ++row)
    {
        const auto y = static_cast<float> (rowTops[row] + pedalHeight / 2);
        auto x = row == 0 ? from : left;
        if (row == 0)
            drawPlug (g, { from + 2.5f, y });
        for (const auto* p : rows[row])
        {
            // An arrow in every gap, on its way into what's next
            const auto place = placeOf (*p);
            if (row == 0 || p != rows[row].front() || place.getX() - x > 60.0f) // or it would sit on the bend
                drawArrow (g, { 0.5f * (x + place.getX()), y }, 0.0f);
            drawPlug (g, { place.getX() - 2.0f, y });
            drawPlug (g, { place.getRight() + 2.0f, y });
            x = place.getRight();
        }
        if (row == 0 && rows[row].empty())
            drawArrow (g, { 0.5f * (left + right), y }, 0.0f);
        if (row == 1)
        {
            drawArrow (g, { 0.5f * (x + to), y }, 0.0f);
            drawPlug (g, { to - 2.5f, y });
        }
    }
    constexpr auto pi = juce::MathConstants<float>::pi;
    const auto halfRow = static_cast<float> (pedalHeight / 4);
    drawArrow (g, { right, static_cast<float> (rowTops[0] + pedalHeight) - halfRow }, 0.5f * pi);
    for (auto t : { 0.75f, 0.5f, 0.25f })
        drawArrow (g, { left + t * (right - left), static_cast<float> (betweenRows) }, pi);
    drawArrow (g, { left, static_cast<float> (rowTops[1]) + halfRow }, 0.5f * pi);
}

void MainComponent::resized()
{
    title.setBounds (12, 10, 168, 40);
    quit.setBounds (getWidth() - 76, 16, 60, 28);
    fullScreen.setBounds (getWidth() - (isFullScreen ? 172 : 106), 16, 90, 28);
    audioSettings.setBounds (fullScreen.getX() - 126, 16, 120, 28);
    mapMidi.setBounds (audioSettings.getX() - 96, 16, 90, 28);
    updates.setBounds (mapMidi.getX() - 96, 16, 90, 28);
    noticeAction.setBounds (updates.getX() - 136, 16, 130, 28);
    presetChoice.setBounds (182, 16, 270, 28);
    savePresetButton.setBounds (460, 16, 70, 28);
    notice.setBounds (544, 10, noticeAction.getX() - 550, 40);
    status.setBounds (544, 16, updates.getX() - 556, 28);
    record.setBounds (outputStrip.getX(), 842, outputStrip.getWidth(), 25);
    openRecordings.setBounds (outputStrip.getX(), 871, outputStrip.getWidth(), 25);

    auto in = inputStrip.reduced (14, 0).withTrimmedTop (38).withTrimmedBottom (14);
    inputChoice.setBounds (in.removeFromTop (28));
    inputTrim.setBounds (in.removeFromBottom (134));
    inputMeter.setBounds (in.reduced (46, 12));

    auto out = outputStrip.reduced (14, 0).withTrimmedTop (38).withTrimmedBottom (14);
    outputChoice.setBounds (out.removeFromTop (28));
    out.removeFromTop (8);
    mute.setBounds (out.removeFromTop (28));
    outputLevel.setBounds (out.removeFromBottom (134));
    outputMeter.setBounds (out.reduced (46, 12));

    tunerPedal.setBounds (tunerArea);
    tempoStrip.setBounds (tempoArea);
    layOutPedals (false);
    midiMapper.setBounds (getLocalBounds());
    updatePanel.setBounds (getLocalBounds());
}

//==============================================================================
BoardUnit& MainComponent::boardUnit (rack::Engine::Item item)
{
    return **std::find_if (units.begin(), units.end(), [item] (auto* p) { return p->item == item; });
}

Pedal& MainComponent::pedal (rack::Engine::Item item)
{
    jassert (item != Unit::amp);
    return static_cast<Pedal&> (boardUnit (item));
}

/** Keeps the steam above the amp, wherever that is. */
void MainComponent::placeSteam()
{
    const auto grille = ampPanel.grille() + ampPanel.getPosition();
    steam.setBounds (grille.expanded (50, 0).withTop (juce::jmax (0, grille.getY() - 230)));
}

ShelfItem& MainComponent::shelfItem (rack::Engine::Unit unit)
{
    return **std::find_if (shelfItems.begin(), shelfItems.end(), [unit] (auto& item) { return item->unit == unit; });
}

/** Takes over which unit is where from the engine and the presets. */
void MainComponent::fillRows()
{
    for (auto& r : rows)
        r.clear();
    const auto [onBoard, inUpperRow] = presets.board();
    for (size_t i = 0; i < onBoard.size(); ++i)
        rows[i < inUpperRow ? 0 : 1].push_back (&boardUnit (onBoard[i]));
}

bool MainComponent::isOnBoard (const BoardUnit& p) const
{
    return std::any_of (rows.begin(), rows.end(), [&p] (const auto& r) { return std::find (r.begin(), r.end(), &p) != r.end(); });
}

BoardUnit* MainComponent::nextOnShelf (Unit unit) const
{
    const auto found = std::find_if (units.begin(), units.end(), [&] (auto* p) { return p->item.unit == unit && p != dragged && ! isOnBoard (*p); });
    return found != units.end() ? *found : nullptr;
}

Pedal* MainComponent::inReach (Unit unit)
{
    const auto found = std::find_if (pedals.begin(), pedals.end(), [&] (auto& p) { return p->item.unit == unit && isOnBoard (*p); });
    return found != pedals.end() ? found->get() : nullptr;
}

bool MainComponent::hasRoom (const BoardUnit& p, size_t row) const
{
    auto total = p.widthNeeded();
    auto others = 0;
    for (const auto* other : rows[row])
        if (other != &p)
        {
            total += other->widthNeeded();
            ++others;
        }
    return static_cast<float> (rowWidth - pedalGap * others) >= narrowestUnit * total;
}

size_t MainComponent::rowWithRoom (const BoardUnit& p, size_t wanted) const { return hasRoom (p, wanted) || ! hasRoom (p, 1 - wanted) ? wanted : 1 - wanted; }

juce::Rectangle<float> MainComponent::placeOf (const BoardUnit& p) const
{
    return (&p == dragged ? slot : const_cast<juce::ComponentAnimator&> (animator).getComponentDestination (const_cast<BoardUnit*> (&p))).toFloat();
}

void MainComponent::layOutPedals (bool animate)
{
    for (size_t row = 0; row < rows.size(); ++row)
    {
        // Pedals with more knobs are wider, and a crowded row squeezes them all.
        auto total = 0.0f;
        for (const auto* p : rows[row])
            total += p->widthNeeded();
        const auto space = static_cast<float> (rowWidth - pedalGap * (static_cast<int> (rows[row].size()) - 1));
        const auto unitWidth = juce::jmin (space / total, widestUnit);

        auto x = static_cast<float> (rowLeft) + 0.5f * (space - unitWidth * total);
        for (auto* p : rows[row])
        {
            const auto width = unitWidth * p->widthNeeded();
            const auto bounds = juce::Rectangle<int>::leftTopRightBottom (juce::roundToInt (x), rowTops[row],
                                                                           juce::roundToInt (x + width), rowTops[row] + pedalHeight);
            x += width + static_cast<float> (pedalGap);
            if (p == dragged)
                slot = bounds;
            else if (animate && p->isVisible())
                animator.animateComponent (p, bounds, 1.0f, 140, false, 1.0, 0.0);
            else
            {
                animator.cancelAnimation (p, false);
                p->setBounds (bounds);
            }
        }
    }

    // The shelf has every kind that there's still one of.
    auto x = shelf.getX() + 78;
    for (auto* p : units)
    {
        const auto isHere = isOnBoard (*p);
        if (! isHere && p != dragged)
        {
            animator.cancelAnimation (p, false);
            p->setSize (juce::roundToInt (widestUnit * p->widthNeeded()), pedalHeight); // what it is when it's picked up
        }
        p->setVisible (isHere || p == dragged);
    }
    for (auto& item : shelfItems)
    {
        const auto* next = nextOnShelf (item->unit);
        item->setVisible (next != nullptr);
        if (next == nullptr)
            continue;
        item->setBounds (std::exchange (x, x + shelfPitch), shelf.getY() + 1, shelfPitch - 4, shelf.getHeight() - 8);
        item->offer (*next);
    }
    repaint();
}

void MainComponent::drag (BoardUnit& p, juce::Point<int> topLeft)
{
    const auto isNew = dragged != &p;
    dragged = &p;
    if (isNew)
    {
        animator.cancelAnimation (&p, false);
        p.toFront (false);
        p.setAlpha (0.85f);
    }
    p.setTopLeftPosition (topLeft);

    const auto before = rows;
    const auto wasToShelf = draggedToShelf;
    for (auto& r : rows)
        std::erase (r, &p);

    // Down on the shelf it comes off the board. Otherwise it goes before the first pedal whose middle is further right than its own.
    const auto centre = p.getBounds().getCentre();
    draggedToShelf = centre.y > 790;
    if (! draggedToShelf)
    {
        const auto row = rowWithRoom (p, centre.y > betweenRows ? 1 : 0);
        auto place = rows[row].begin();
        while (place != rows[row].end() && animator.getComponentDestination (*place).getCentreX() < centre.x)
            ++place;
        rows[row].insert (place, &p);
    }

    if (isNew || rows != before || wasToShelf != draggedToShelf)
        layOutPedals (true);
}

void MainComponent::drop()
{
    draggedToShelf = false;
    if (auto* p = std::exchange (dragged, nullptr))
    {
        p->setAlpha (1.0f);
        if (isOnBoard (*p))
            switchOnIfNew (*p);
    }
    useRows();
}

/** Brings the engine in line with the board on the screen. */
void MainComponent::useRows()
{
    rack::Engine::Items onBoard;
    for (const auto& r : rows)
        for (const auto* p : r)
            onBoard.push_back (p->item);
    presets.setBoard ({ onBoard, rows[0].size() });
    for (auto& p : pedals)
        if (p->item.unit == Unit::freeze && ! isOnBoard (*p))
            p->footswitch->setToggleState (false, juce::sendNotification); // it has let go
    layOutPedals (true);
}

/** Someone who gets a pedal out wants to hear it. */
void MainComponent::switchOnIfNew (BoardUnit& p)
{
    if (! engine.isOnBoard (p.item))
        p.switchOn();
}

void MainComponent::addToBoard (BoardUnit& p)
{
    if (isOnBoard (p))
        return;
    switchOnIfNew (p);

    // Right after the nearest one that it usually follows, wherever that is
    const auto rank = [] (rack::Engine::Item item)
    {
        const auto& usual = rack::Engine::usualOrder;
        return rack::Engine::numCopies * (std::find (usual.begin(), usual.end(), item.unit) - usual.begin()) + item.copy;
    };
    size_t row = 0;
    auto place = std::ptrdiff_t { 0 }, nearest = std::ptrdiff_t { -1 };
    for (size_t r = 0; r < rows.size(); ++r)
        for (size_t i = 0; i < rows[r].size(); ++i)
            if (const auto other = rank (rows[r][i]->item); other < rank (p.item) && other > nearest)
            {
                nearest = other;
                row = r;
                place = static_cast<std::ptrdiff_t> (i) + 1;
            }

    // The start of the lower row is the same place in the chain as the end of the upper one, and tidier for what usually comes after the amp.
    if (row == 0 && place == static_cast<std::ptrdiff_t> (rows[0].size()) && rank (p.item) > rank (Unit::amp))
    {
        row = 1;
        place = 0;
    }
    if (const auto roomy = rowWithRoom (p, row); roomy != row)
    {
        row = roomy; // where the two rows meet
        place = row == 1 ? 0 : static_cast<std::ptrdiff_t> (rows[0].size());
    }
    rows[row].insert (rows[row].begin() + place, &p);
    useRows();
    if (isShowing())
        p.getChildComponent (0)->grabKeyboardFocus();
}

void MainComponent::takeOffBoard (BoardUnit& p)
{
    if (p.hasKeyboardFocus (true))
        grabKeyboardFocus();
    for (auto& r : rows)
        std::erase (r, &p);
    useRows();
}

/** Moves the pedal that has the keyboard focus, or takes it off the board, for those who don't use a mouse. */
bool MainComponent::nudge (juce::KeyPress key)
{
    for (auto* p : units)
    {
        if (! p->hasKeyboardFocus (true))
            continue;
        if (key.isKeyCode (juce::KeyPress::deleteKey))
        {
            takeOffBoard (*p);
            return true;
        }

        for (size_t row = 0; row < rows.size(); ++row)
        {
            auto& r = rows[row];
            const auto found = std::find (r.begin(), r.end(), p);
            if (found == r.end())
                continue;

            if (key.isKeyCode (juce::KeyPress::leftKey) && found != r.begin())
                std::iter_swap (found, found - 1);
            else if (key.isKeyCode (juce::KeyPress::rightKey) && found + 1 != r.end())
                std::iter_swap (found, found + 1);
            else if (key.isKeyCode (row == 0 ? juce::KeyPress::downKey : juce::KeyPress::upKey) && hasRoom (*p, 1 - row))
            {
                auto& other = rows[1 - row];
                const auto index = juce::jmin (found - r.begin(), static_cast<std::ptrdiff_t> (other.size()));
                r.erase (found);
                other.insert (other.begin() + index, p);
            }
            useRows();
            return true;
        }
    }
    return false;
}

//==============================================================================
/** Brings everything on the board in line with the engine, after a preset or saved settings were loaded. */
void MainComponent::showSound()
{
    for (auto* p : units)
        p->sync();
    fillRows();
    layOutPedals (isShowing());
}

void MainComponent::updatePresets()
{
    enum { ownFrom = 100 };
    presetChoice.clear (juce::dontSendNotification);
    presetChoice.addItemList (presets.builtIn(), 1);
    const auto own = presets.own();
    if (! own.isEmpty())
    {
        presetChoice.addSeparator();
        presetChoice.addItemList (own, ownFrom);
    }
    if (own.contains (presets.current(), true))
    {
        presetChoice.addSeparator();
        presetChoice.addItem ("Delete " + presets.current(), 1000);
    }
    presetChoice.setTextWhenNothingSelected ("Unsaved sound");
    presetTicks = 0;
    presetChoice.setText (presets.current() + (presets.current().isNotEmpty() && presets.isEdited() ? " (edited)" : ""),
                          juce::dontSendNotification);
}

void MainComponent::presetChosen()
{
    const auto id = presetChoice.getSelectedId();
    if (id == 1000)
    {
        const auto name = presets.current();
        auto* window = new juce::AlertWindow ("Delete " + name + "?", "The sound stays as it is until you change it.",
                                              juce::MessageBoxIconType::NoIcon, this);
        window->addButton ("Delete", 1, juce::KeyPress (juce::KeyPress::returnKey));
        window->addButton ("Keep", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        window->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<MainComponent> (this), name] (int ok)
        {
            if (safe == nullptr)
                return;
            if (ok != 0)
                safe->presets.remove (name);
            safe->updatePresets();
        }), true);
        return;
    }

    if (id > 0 && presets.load (presetChoice.getText()))
        showSound();
    updatePresets();
}

juce::String MainComponent::savePreset (const juce::String& typed)
{
    const auto name = typed.trim();
    if (name.isEmpty())
        return "Give it a name.";
    if (presets.isBuiltIn (name) || name.equalsIgnoreCase (Presets::unsavedName))
        return name + " is a built-in name. Choose another one.";

    presets.save (name);
    updatePresets();
    return {};
}

void MainComponent::askForPresetName()
{
    const auto current = presets.current();
    auto* window = new juce::AlertWindow ("Save this sound", "Saving under the name of one of your own presets replaces it.", juce::MessageBoxIconType::NoIcon, this);
    window->addTextEditor ("name", current.isEmpty() || ! presets.isBuiltIn (current) ? current : "My " + current.toLowerCase());
    window->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    window->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<MainComponent> (this), window] (int ok)
    {
        if (safe == nullptr || ok == 0)
            return;
        const auto problem = safe->savePreset (window->getTextEditorContents ("name"));
        if (problem.isNotEmpty())
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Not saved", problem, {}, safe.getComponent());
    }), true);
}

bool MainComponent::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::F11Key && onFullScreen)
    {
        onFullScreen (! isFullScreen);
        return true;
    }
    if (key == juce::KeyPress::escapeKey && updatePanel.isVisible())
    {
        setShowingUpdates (false);
        return true;
    }
    if (key == juce::KeyPress::escapeKey && isFullScreen && onFullScreen && ! midiMapper.isVisible())
    {
        onFullScreen (false);
        return true;
    }

    if (midiMapper.isVisible())
    {
        if (key == juce::KeyPress::escapeKey)
            setMapping (false);
        else if (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey)
            midiMapper.removeChosen();
        return true;
    }

    if ((key.getModifiers().isCtrlDown() || key.isKeyCode (juce::KeyPress::deleteKey)) && nudge (key))
        return true;

    // A pedal on the shelf can't be stepped on.
    const auto step = [this] (Unit unit)
    {
        if (auto* p = inReach (unit))
            p->footswitch->setToggleState (! p->footswitch->getToggleState(), juce::sendNotification);
        return true;
    };
    const auto toggle = [] (juce::Button& b) { b.setToggleState (! b.getToggleState(), juce::sendNotification); return true; };

    const auto pressed = juce::CharacterFunctions::toLowerCase (key.getTextCharacter());
    switch (pressed)
    {
        case '1': return step (Unit::gate);
        case '2': return step (Unit::sustain);
        case '3': return step (Unit::octave);
        case '4': return step (Unit::overdrive);
        case '5': return step (Unit::fuzz);
        case '6': return isOnBoard (ampPanel) ? toggle (ampPanel.ampSwitch) : true;
        case '7': return isOnBoard (ampPanel) ? toggle (ampPanel.cabinetSwitch) : true;
        case '8': return step (Unit::modulation);
        case ' ':
        case 'f': return step (Unit::freeze);
        case 'a':
            if (auto* p = inReach (Unit::freeze))
                addToFreeze (*p);
            return true;
        case 's':
        case 'c':
            if (auto* p = inReach (Unit::superFreeze))
                p->stomp (pressed == 's' ? 0 : 1).onClick();
            return true;
        case 'd': return step (Unit::delay);
        case 'v': return step (Unit::reverb);
        case 't': return toggle (tunerPedal.footswitch);
        case 'g': return step (Unit::gate);
        case 'b': tempoStrip.tapAt (juce::Time::getMillisecondCounterHiRes()); return true;
        case '+':
        case '=': tempoStrip.changeTempo (1.0f); return true;
        case '-': tempoStrip.changeTempo (-1.0f); return true;
        case 'm': return toggle (mute);
        case 'r': toggleRecording(); return true;
        default:  return false;
    }
}

/** With nothing frozen yet, this freezes the first layer. */
void MainComponent::addToFreeze (Pedal& freeze)
{
    if (! isOnBoard (freeze))
        return;
    if (auto& controls = engine.controls (freeze.item.copy); controls.freezeOn.load())
        controls.addToFreeze();
    else
        freeze.footswitch->setToggleState (true, juce::sendNotification);
}

//==============================================================================
/** Everything a MIDI controller can move. The ids are kept in the settings, so they mustn't change. */
void MainComponent::addMidiTargets()
{
    const auto always = [] { return true; };
    const auto addKnob = [this] (Knob& k, const juce::String& name, std::function<bool()> isInUse, bool canJumpToFull = true)
    {
        midi.targets.push_back ({ k.id(), name + k.slider.getTitle().toLowerCase(), &k, std::move (isInUse), &k.slider, {}, {}, canJumpToFull });
    };
    const auto addSwitch = [this] (const juce::String& id, const juce::String& name, juce::Button& b, std::function<bool()> isInUse)
    {
        midi.targets.push_back ({ id, name, &b, std::move (isInUse), nullptr,
                                  [&b] { b.setToggleState (! b.getToggleState(), juce::sendNotification); }, [&b] { return b.getToggleState(); } });
    };
    const auto addAction = [this] (const juce::String& id, const juce::String& name, juce::Component& c, std::function<bool()> isInUse, std::function<void()> act)
    {
        midi.targets.push_back ({ id, name, &c, std::move (isInUse), nullptr, std::move (act), {} });
    };

    for (auto* p : units)
    {
        const auto isInUse = [this, p] { return isOnBoard (*p); };
        for (auto& k : p->knobs)
            addKnob (*k, p->getName() + " ", isInUse);
        if (p != &ampPanel)
        {
            auto& pedal = static_cast<Pedal&> (*p);
            if (pedal.footswitch != nullptr)
                addSwitch (pedal.footswitch->id(), p->getName(), *pedal.footswitch, isInUse);
            const juce::String suffix (p->item.copy == 0 ? "" : "2");
            if (p->item.unit == Unit::freeze)
                addAction ("freezeAdd" + suffix, p->getName() + " add", pedal.stomp (0), isInUse, [this, &pedal] { addToFreeze (pedal); });
            else if (p->item.unit == Unit::superFreeze)
            {
                addAction ("superFreezeTrigger" + suffix, p->getName(), pedal.stomp (0), isInUse, [&pedal] { pedal.stomp (0).onClick(); });
                addAction ("superFreezeClear" + suffix, p->getName() + " clear", pedal.stomp (1), isInUse, [&pedal] { pedal.stomp (1).onClick(); });
            }
        }
    }
    addSwitch (ampPanel.ampSwitch.id(), "Amp", ampPanel.ampSwitch, [this] { return isOnBoard (ampPanel); });
    addSwitch (ampPanel.cabinetSwitch.id(), "Cabinet", ampPanel.cabinetSwitch, [this] { return isOnBoard (ampPanel); });

    addKnob (inputTrim, "Input ", always);
    addKnob (outputLevel, "Output ", always, false);
    addSwitch ("muted", "Mute", mute, always);
    addSwitch (tunerPedal.footswitch.id(), "Tuner", tunerPedal.footswitch, always);
    addAction ("tapTempo", "Tap tempo", tempoStrip.tapButton(), always, [this] { tempoStrip.tapAt (juce::Time::getMillisecondCounterHiRes()); });
    addAction ("record", "Record", record, always, [this] { toggleRecording(); });
}

void MainComponent::setMapping (bool on)
{
    if (midiMapper.isVisible() == on)
        return;
    midiMapper.setVisible (on);
    if (on)
    {
        midiMapper.toFront (false);
        midiMapper.begin();
    }
    else
        midi.learn ({});
    openControllers();
    midiMapper.showControllers (midiPorts.connected(), midiPorts.unavailable());
    if (isShowing())
        (on ? static_cast<juce::Component&> (midiMapper.done) : *this).grabKeyboardFocus();
}

/** All of them while mapping, and otherwise only those that move something. */
void MainComponent::openControllers()
{
    juce::StringArray names;
    for (const auto& m : midi.all())
        names.addIfNotAlreadyThere (m.source.device);
    midiPorts.use (midiMapper.isVisible(), names, midi.sendLights);
}

void MainComponent::midiChanged()
{
    settings.setValue ("midi", midi.toXml().get());
    openControllers();
}

void MainComponent::midiArrived (const juce::String& device, const juce::MidiMessage& m, double now)
{
    const auto event = MidiEvent::read (device, m);
    if (! event)
        return;
    const auto isLearning = midi.learning().isNotEmpty();
    if (midiMapper.isVisible())
        midiMapper.hear (*event, now);
    if (isLearning)
        return;
    if (const auto* waiting = midi.handle (*event, now))
    {
        midiHint = waiting->name + ": keep turning until the knob reaches the one on the screen";
        midiHintTicks = 45;
    }
    else
        midiHintTicks = 0;
}

void MainComponent::setShowingUpdates (bool on)
{
    if (updatePanel.isVisible() == on)
        return;
    refreshUpdates();
    updatePanel.setVisible (on);
    if (on)
        updatePanel.toFront (false);
    if (isShowing())
        (on ? static_cast<juce::Component&> (updatePanel.close) : *this).grabKeyboardFocus();
}

void MainComponent::refreshUpdates()
{
    const auto s = updater.status();
    const auto isNew = s.release.version.isNotEmpty();
    updates.setButtonText (isNew ? "Get " + s.release.version : juce::String ("Updates"));
    updates.setToggleState (isNew, juce::dontSendNotification);
    updatePanel.show (s, checksForUpdates(), recorder.isRecording());

    if (std::exchange (loggedUpdate, s.state) != s.state)
    {
        if (s.state == Updater::State::failed)
            log ("Update: " + s.error);
        else if (s.state == Updater::State::available || s.state == Updater::State::installed)
            log ("Update: " + s.release.version + (s.state == Updater::State::installed ? " is in place" : " is available"));
    }

    if (s.state == Updater::State::installed && std::exchange (restartWhenInstalled, false) && ! recorder.isRecording())
        updatePanel.onRestart();
}

void MainComponent::setFullScreen (bool nowFullScreen)
{
    isFullScreen = nowFullScreen;
    fullScreen.setButtonText (isFullScreen ? "Window" : "Full screen");
    quit.setVisible (isFullScreen); // there's no title bar to close it with
    resized();
}

void MainComponent::toggleRecording()
{
    if (recorder.isRecording())
        stopRecording();
    else
    {
        const auto hasSoundcard = devices == nullptr || devices->getCurrentAudioDevice() != nullptr;
        const auto error = recorder.start (hasSoundcard ? deviceSampleRate.load() : 0.0);
        if (error.isNotEmpty())
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Recording didn't start", error, {}, this);
    }
    updateRecording();
}

void MainComponent::stopRecording()
{
    recorder.stop();
    if (recorder.diskFailed())
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "The recording stopped early",
                                                "It couldn't be written to the disk, which may be full. What was recorded before that is kept.", {}, this);
    else if (recorder.lostAudio())
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Some of the recording is missing",
                                                "The disk couldn't keep up.", {}, this);
}

void MainComponent::updateRecording()
{
    // A recording can't change sample rate halfway through.
    if (recorder.isRecording() && ! juce::exactlyEqual (recorder.sampleRate(), deviceSampleRate.load()))
        recorder.stop();
    if (recorder.isRecording() && recorder.diskFailed())
        stopRecording();

    const auto seconds = static_cast<int> (recorder.seconds());
    record.setToggleState (recorder.isRecording(), juce::dontSendNotification);
    record.setButtonText (recorder.isRecording() ? "Stop  " + juce::String (seconds / 60) + ":" + juce::String (seconds % 60).paddedLeft ('0', 2)
                                                 : juce::String ("Record"));
}

//==============================================================================
void MainComponent::prepare (double sampleRate)
{
    engine.prepare (sampleRate);
    deviceSampleRate = sampleRate;
}

void MainComponent::refresh()
{
    const auto rate = deviceSampleRate.load();
    if (rate > 0.0 && ! juce::exactlyEqual (rate, tunerSampleRate))
    {
        tunerSampleRate = rate;
        tuner.prepare (rate);
    }

    float x = 0.0f;
    bool received = false;
    while (engine.tunerFeed.pop (x))
    {
        received = true;
        if (tunerSampleRate > 0.0)
            tuner.push (x);
    }

    tunerPedal.show (received && tunerSampleRate > 0.0 ? tuner.analyse() : std::nullopt);
    for (int copy = 0; copy < rack::Engine::numCopies; ++copy)
    {
        const auto& c = engine.controls (copy);
        const auto layers = c.freezeLayers.load(), superLayers = c.superLayers.load();
        pedal ({ Unit::freeze, copy }).setCaption (layers > 1 ? "Holding " + juce::String (layers) + " layers" : "Holding");
        auto& superFreeze = pedal ({ Unit::superFreeze, copy });
        superFreeze.setCaption (superLayers == 0 ? juce::String ("Ready") : "Holding " + juce::String (superLayers) + (superLayers == 1 ? " layer" : " layers"));
        superFreeze.stomp (0).setLit (superLayers > 0);
        pedal ({ Unit::gate, copy }).setCaption (c.gateOpen ? "Open" : "Closed");
    }
    const auto inputPeak = engine.takeInputPeak();
    inputMeter.update (inputPeak);
    loudestInput = juce::jmax (loudestInput, inputPeak);
    if (loudestInput > 0.1f)
        inputIsQuiet = false;
    if (++inputTicks >= 600) // every 20 seconds
    {
        inputIsQuiet = loudestInput > 0.006f && loudestInput < 0.1f; // being played, but never above -20 dB
        loudestInput = 0.0f;
        inputTicks = 0;
    }
    outputMeter.update (engine.takeOutputPeak());
    placeSteam();
    if (const auto size = valveHeat.feed (engine.takeAmpDrive(), 1.0f / 30.0f); size > 0.0f)
    {
        // Out through the grille above one of the big valves in the middle
        const auto grille = ampPanel.grille().translated (ampPanel.getX() - steam.getX(), ampPanel.getY() - steam.getY()).toFloat();
        const auto spacing = grille.getWidth() / static_cast<float> (look::numValves);
        const auto valve = juce::Random::getSystemRandom().nextInt (4) + 1;
        steam.puff (grille.withTrimmedTop (22.0f).withX (grille.getX() + spacing * static_cast<float> (valve)).withWidth (spacing), size);
    }
    tempoStrip.show();
    steam.advance (1.0f / 30.0f);
    for (auto* p : units)
        p->remove.setVisible (dragged == nullptr && p->isMouseOver (true));

    if (devices != nullptr && devices->getCurrentAudioDevice() != nullptr && settingsWindow == nullptr
        && watchdog.shouldRestart (1.0 / 30.0, rate))
    {
        log ("The soundcard stopped sending input, restarting it");
        identicalStarts = 0;
        restartSoundcard();
    }

    if (reopenState != nullptr)
    {
        reopenIn -= 1.0 / 30.0;
        if (reopenIn <= 0.0)
        {
            const auto state = std::move (reopenState);
            devices->initialise (2, 2, state.get(), false);
            updateDeviceInfo();
        }
    }
    else if (identicalStarts >= (driverSettingsChanged ? 2 : 3))
    {
        log ("The driver keeps resetting");
        reopenAfterPause();
    }

    // The preset's name shows when the sound has moved away from it.
    if (++presetTicks >= 10 && ! presetChoice.isPopupActive())
    {
        presetTicks = 0;
        if (presets.current().isNotEmpty())
            presetChoice.setText (presets.current() + (presets.isEdited() ? " (edited)" : ""), juce::dontSendNotification);
    }

    const auto now = juce::Time::getMillisecondCounterHiRes();
    if (midiMapper.isVisible())
        midiMapper.refresh (now);
    midi.updateLights (now, sendMidi);
    midiHintTicks = juce::jmax (0, midiHintTicks - 1);

    updateRecording();
    updateNotice();
    refreshUpdates();
}

void MainComponent::audioDeviceAboutToStart (juce::AudioIODevice* device)
{
    recordingLeft.assign (static_cast<size_t> (juce::jmax (8192, device->getCurrentBufferSizeSamples())), 0.0f);
    recordingRight = recordingLeft;
    prepare (device->getCurrentSampleRate());
    watchdog.opened();

    const auto description = device->getTypeName() + ", " + device->getName() + ", " + juce::String (device->getCurrentSampleRate())
                             + " Hz, " + juce::String (device->getCurrentBufferSizeSamples()) + " samples";
    const auto now = juce::Time::getMillisecondCounterHiRes();
    if (description != lastStart || now - firstStartTime > 15000.0)
    {
        lastStart = description;
        firstStartTime = now;
        identicalStarts = reopenAttempts = 0;
    }
    ++identicalStarts;

    juce::StringArray sizes;
    for (auto size : device->getAvailableBufferSizes())
        sizes.add (juce::String (size));
    log ("Started " + description + ", driver prefers " + juce::String (device->getDefaultBufferSize())
                              + ", latency in " + juce::String (device->getInputLatencyInSamples()) + " out "
                              + juce::String (device->getOutputLatencyInSamples()) + ", sizes " + sizes.joinIntoString (" "));
}

void MainComponent::audioDeviceError (const juce::String& message)
{
    log ("Soundcard error: " + message);
}

void MainComponent::audioDeviceIOCallbackWithContext (const float* const* in, int numIn, float* const* out, int numOut,
                                                      int numSamples, const juce::AudioIODeviceCallbackContext&)
{
    const juce::ScopedNoDenormals noDenormals;
    const auto index = juce::jmin (inputIndex.load(), numIn - 1);
    watchdog.blockArrived (index >= 0 ? in[index] : nullptr, numSamples);

    const auto canRecord = index >= 0 && static_cast<size_t> (numSamples) <= recordingLeft.size();
    engine.process (index >= 0 ? in[index] : nullptr, numOut > 0 ? out[0] : nullptr, numOut > 1 ? out[1] : nullptr, numSamples,
                    canRecord ? recordingLeft.data() : nullptr, canRecord ? recordingRight.data() : nullptr);
    if (canRecord)
        recorder.write (recordingLeft.data(), recordingRight.data(), in[index], numSamples);

    for (int c = 2; c < numOut; ++c)
        if (out[c] != nullptr)
            juce::FloatVectorOperations::clear (out[c], numSamples);
}

//==============================================================================
void MainComponent::openSoundcard()
{
    gaveUp = false;
    identicalStarts = reopenAttempts = 0;
    for (auto* type : devices->getAvailableDeviceTypes())
        type->scanForDevices();

    if (const auto saved = savedSoundcard())
    {
        // No fallback: quietly switching to a laptop's own microphone and speakers would howl.
        devices->initialise (2, 2, saved.get(), false);
    }
    else
    {
        const auto driver = findSoundcardDriver();
        if (driver.isEmpty() || ! openSoundcardDriver (driver))
            openWindowsAudio();
    }

    watchdog.opened();
    updateDeviceInfo();
}

/** The soundcard's own ASIO driver, ignoring the generic wrappers. Empty if there isn't one. */
juce::String MainComponent::findSoundcardDriver()
{
    juce::String best;
    for (auto* type : devices->getAvailableDeviceTypes())
    {
        if (type->getTypeName() != "ASIO")
            continue;

        for (const auto& name : type->getDeviceNames())
        {
            if (name.containsIgnoreCase ("generic") || name.containsIgnoreCase ("asio4all")
                || name.containsIgnoreCase ("realtek") || name.containsIgnoreCase ("fl studio"))
                continue;
            if (best.isEmpty() || name.containsIgnoreCase ("steinberg"))
                best = name;
        }
    }
    return best;
}

/** Opens the named driver directly. Selecting ASIO first would load every installed driver in turn to compare them. */
bool MainComponent::openSoundcardDriver (const juce::String& name)
{
    juce::XmlElement setup ("DEVICESETUP");
    setup.setAttribute ("deviceType", "ASIO");
    setup.setAttribute ("audioInputDeviceName", name);
    setup.setAttribute ("audioOutputDeviceName", name);

    driverError = devices->initialise (2, 2, &setup, false);
    if (driverError.isEmpty() && devices->getCurrentAudioDevice() == nullptr)
        driverError = "it didn't open";
    if (driverError.isNotEmpty())
    {
        log (name + " didn't open: " + driverError);
        return false;
    }

    // The UR22C and its siblings have their Hi-Z switch on input 2.
    if (name.containsIgnoreCase ("steinberg"))
        inputIndex = 1;
    return true;
}

void MainComponent::openWindowsAudio()
{
    // After a failed ASIO attempt the manager would otherwise stay on ASIO and try another driver.
    if (devices->getCurrentAudioDeviceType() == "ASIO")
    {
        for (auto* type : devices->getAvailableDeviceTypes())
            if (type->getTypeName() != "ASIO" && ! type->getDeviceNames().isEmpty())
            {
                devices->setCurrentAudioDeviceType (type->getTypeName(), true);
                break;
            }
    }
    else
    {
        devices->initialiseWithDefaultDevices (2, 2);
    }

    // Windows names both ends of a soundcard alike, such as "Line (Steinberg UR22C)". Play through the one the guitar is in.
    auto setup = devices->getAudioDeviceSetup();
    const auto cardName = [] (const juce::String& name) { return name.fromFirstOccurrenceOf ("(", false, false); };
    const auto card = cardName (setup.inputDeviceName);

    if (auto* type = devices->getCurrentDeviceTypeObject(); type != nullptr && card.isNotEmpty() && cardName (setup.outputDeviceName) != card)
        for (const auto& name : type->getDeviceNames (false))
            if (cardName (name) == card)
            {
                setup.outputDeviceName = name;
                devices->setAudioDeviceSetup (setup, true);
                break;
            }

    // This could be a microphone next to speakers.
    mute.setToggleState (true, juce::sendNotification);
}

void MainComponent::switchToSoundcardDriver()
{
    const auto previous = devices->createStateXml();
    const auto previousInput = inputIndex.load();
    const auto driver = driverAvailable;
    devices->closeAudioDevice();
    juce::Thread::sleep (500); // Windows needs a moment to let go of the soundcard

    if (! openSoundcardDriver (driver) && previous != nullptr)
    {
        inputIndex = previousInput;
        devices->initialise (2, 2, previous.get(), false);
    }
    watchdog.opened();
    updateDeviceInfo();
}

/** An ASIO driver's buffer size belongs in the driver's own settings. Asking for a different one from here makes
    some drivers, Steinberg's among them, reset over and over. */
void MainComponent::showDriverSettings()
{
    settings.setValue ("driverSettingsOffered", true); // once, as some computers need a large buffer
    if (auto* device = devices->getCurrentAudioDevice())
    {
        log ("Opening the driver's settings");
        driverSettingsChanged = true;
        if (device->showControlPanel()) // false when the panel is a separate window; the driver then asks for a reset itself
            reopenAfterPause();
    }
}

/** The soundcard as last used, leaving an ASIO driver to decide its own buffer size. */
std::unique_ptr<juce::XmlElement> MainComponent::savedSoundcard() const
{
    auto saved = settings.getXmlValue ("soundcard");
    if (saved != nullptr && saved->getStringAttribute ("deviceType") == "ASIO")
        saved->removeAttribute ("audioDeviceBufferSize");
    return saved;
}

/** After its buffer size is changed, the Steinberg driver keeps reporting the old size, and asking for resets, until
    it has been let go of completely. So close it, wait, and start afresh. */
void MainComponent::reopenAfterPause()
{
    identicalStarts = 0;
    driverSettingsChanged = false;
    reopenState = devices->createStateXml();
    devices->closeAudioDevice();

    if (reopenState == nullptr || ++reopenAttempts > 3)
    {
        log ("Giving up on the soundcard");
        reopenState.reset();
        gaveUp = true;
    }
    else
    {
        if (reopenState->getStringAttribute ("deviceType") == "ASIO")
            reopenState->removeAttribute ("audioDeviceBufferSize");
        reopenIn = reopenAttempts; // seconds
        log ("Closed the soundcard, reopening in " + juce::String (reopenAttempts) + " s");
    }
    updateDeviceInfo();
}

void MainComponent::restartSoundcard()
{
    const auto state = devices->createStateXml();
    devices->closeAudioDevice();
    if (state != nullptr)
    {
        if (state->getStringAttribute ("deviceType") == "ASIO")
            state->removeAttribute ("audioDeviceBufferSize");
        devices->initialise (2, 2, state.get(), false);
    }
    else
    {
        devices->restartLastAudioDevice();
    }
    watchdog.opened();
    updateDeviceInfo();
}

void MainComponent::chooseOutput()
{
    auto* device = devices != nullptr ? devices->getCurrentAudioDevice() : nullptr;
    auto* type = devices != nullptr ? devices->getCurrentDeviceTypeObject() : nullptr;
    const auto chosen = outputChoice.getSelectedId() - 1;
    if (device == nullptr || type == nullptr || chosen < 0)
        return;

    auto setup = devices->getAudioDeviceSetup();
    if (type->hasSeparateInputsAndOutputs())
    {
        setup.outputDeviceName = outputChoice.getText();
        setup.useDefaultOutputChannels = true;
    }
    else
    {
        setup.outputChannels.clear();
        setup.outputChannels.setRange (chosen * 2, 2, true);
        setup.useDefaultOutputChannels = false;
    }

    const auto error = devices->setAudioDeviceSetup (setup, true);
    if (error.isNotEmpty())
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "That output didn't open", error, {}, this);
    watchdog.opened();
    updateDeviceInfo();
}

void MainComponent::changeListenerCallback (juce::ChangeBroadcaster* source)
{
    if (source == &animator)
    {
        for (auto* p : units) // they've arrived, so draw them at their new size
            p->repaint();
        return;
    }
    updateDeviceInfo();
    saveSettings();
}

void MainComponent::updateDeviceInfo()
{
    auto* device = devices->getCurrentAudioDevice();
    inputChoice.clear (juce::dontSendNotification);
    outputChoice.clear (juce::dontSendNotification);
    driverAvailable = device != nullptr && device->getTypeName() != "ASIO" ? findSoundcardDriver() : juce::String();

    if (device == nullptr)
    {
        status.setText ({}, juce::dontSendNotification);
        return;
    }

    const auto names = device->getInputChannelNames();
    const auto active = device->getActiveInputChannels();
    int position = 0;
    for (int i = 0; i < names.size(); ++i)
        if (active[i])
            inputChoice.addItem ("Input " + juce::String (i + 1), ++position);

    inputChoice.setTextWhenNothingSelected ("No input");
    if (position > 0)
    {
        inputIndex = juce::jlimit (0, position - 1, inputIndex.load());
        inputChoice.setSelectedId (inputIndex + 1, juce::dontSendNotification);
    }

    if (auto* type = devices->getCurrentDeviceTypeObject(); type != nullptr && type->hasSeparateInputsAndOutputs())
    {
        const auto outputs = type->getDeviceNames (false);
        outputChoice.addItemList (outputs, 1);
        outputChoice.setSelectedId (outputs.indexOf (devices->getAudioDeviceSetup().outputDeviceName) + 1, juce::dontSendNotification);
    }
    else
    {
        const auto numOutputs = device->getOutputChannelNames().size();
        for (int i = 0; i < numOutputs; i += 2)
            outputChoice.addItem (i + 1 < numOutputs ? "Outputs " + juce::String (i + 1) + "-" + juce::String (i + 2)
                                                     : "Output " + juce::String (i + 1), i / 2 + 1);
        const auto first = device->getActiveOutputChannels().findNextSetBit (0);
        if (first >= 0)
            outputChoice.setSelectedId (first / 2 + 1, juce::dontSendNotification);
    }
    outputChoice.setTooltip (outputChoice.getText());

    const auto rate = device->getCurrentSampleRate();
    const auto buffer = device->getCurrentBufferSizeSamples();
    const auto roundTrip = device->getInputLatencyInSamples() + device->getOutputLatencyInSamples();
    status.setText (device->getTypeName() + ": " + device->getName() + "   |   " + juce::String (rate / 1000.0, 1) + " kHz   |   "
                        + juce::String (buffer) + " sample buffer   |   delay "
                        + juce::String (1000.0 * roundTrip / rate, 1) + " ms",
                    juce::dontSendNotification);
    status.setTooltip ("The delay is what the driver reports");
}

/** Shows the one problem most worth fixing, with a button that fixes it. */
void MainComponent::updateNotice()
{
    juce::String message, action;
    auto* device = devices != nullptr ? devices->getCurrentAudioDevice() : nullptr;

    if (devices == nullptr)
    {
        shownNotice = Notice::none;
    }
    else if (reopenState != nullptr)
    {
        shownNotice = Notice::reopening;
        message = "Restarting the soundcard";
    }
    else if (device == nullptr && gaveUp)
    {
        shownNotice = Notice::unstable;
        message = "The soundcard's driver keeps restarting, so it was stopped";
        action = "Try again";
    }
    else if (device == nullptr)
    {
        shownNotice = Notice::noSoundcard;
        message = "No soundcard. Plug it in and press Reconnect, or pick one in Audio settings";
        action = "Reconnect";
    }
    else if (engine.muted.load())
    {
        shownNotice = Notice::muted;
        message = "The output is muted, so you won't hear anything";
        action = "Unmute";
    }
    else if (device->getTypeName() != "ASIO")
    {
        shownNotice = Notice::slowDriver;
        if (driverAvailable.isEmpty())
            message = "Windows audio adds delay. Install your soundcard's ASIO driver to reduce it";
        else
        {
            message = driverError.isEmpty() ? "Windows audio adds delay. Your soundcard's own driver is faster"
                                            : "The soundcard's own driver didn't start: " + driverError;
            action = driverError.isEmpty() ? "Use faster driver" : "Try again";
        }
    }
    else if (device->getCurrentBufferSizeSamples() > 256 && ! settings.getBoolValue ("driverSettingsOffered") && device->hasControlPanel())
    {
        shownNotice = Notice::bigBuffer;
        message = "For less delay, lower the buffer size in the driver's own settings";
        action = "Driver settings";
    }
    else if (inputIsQuiet && ! settings.getBoolValue ("quietInputDismissed"))
    {
        shownNotice = Notice::quietInput;
        message = "Your guitar comes in quietly. Turn up its input gain on the soundcard until the meter reaches amber";
        action = "Don't show again";
    }
    else
    {
        shownNotice = Notice::none;
    }

    if (midiHintTicks > 0)
    {
        message = midiHint;
        action = {};
    }

    notice.setText (message, juce::dontSendNotification);
    status.setVisible (message.isEmpty()); // they share a place
    noticeAction.setButtonText (action);
    noticeAction.setVisible (action.isNotEmpty());
}

void MainComponent::showAudioSettings()
{
    if (devices == nullptr)
        return;

    auto* selector = new juce::AudioDeviceSelectorComponent (*devices, 1, 2, 2, 2, false, false, false, false);
    selector->setSize (520, 420);

    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (selector);
    options.dialogTitle = "Audio settings";
    options.dialogBackgroundColour = panel;
    options.componentToCentreAround = this;
    options.useNativeTitleBar = true;
    options.resizable = false;
    settingsWindow = options.launchAsync();
}

//==============================================================================
void MainComponent::loadSettings()
{
    for (auto* p : engine.parameters)
        *p = juce::jlimit (p->min, p->max, static_cast<float> (settings.getDoubleValue (p->id, p->defaultValue)));
    for (auto* p : engine.switches)
        *p = settings.getBoolValue (p->id, p->defaultValue);

    inputTrim.sync();
    outputLevel.sync();
    tempoStrip.sync();
    if (const auto saved = Presets::readBoard (settings.getValue ("board")))
        presets.setBoard (*saved);
    else
    {
        if (const auto old = Presets::readOldOrder (settings.getValue ("order")))
            presets.setBoard (*old);
        presets.upgradeBoard();
    }
    showSound();
    updatePresets();
    mute.setToggleState (engine.muted.load(), juce::sendNotificationSync);
    inputIndex = settings.getIntValue ("input", 0);
    midi.load (settings.getXmlValue ("midi").get());
    openControllers();
}

void MainComponent::saveSettings()
{
    for (auto* p : engine.parameters)
        settings.setValue (p->id, p->load());
    for (auto* p : engine.switches)
        settings.setValue (p->id, p->load());
    settings.setValue ("board", Presets::describe (presets.board()));
    settings.setValue ("input", inputIndex.load());

    if (devices != nullptr && devices->getCurrentAudioDevice() != nullptr)
        if (const auto xml = devices->createStateXml())
            settings.setValue ("soundcard", xml.get());

    settings.saveIfNeeded();
}
