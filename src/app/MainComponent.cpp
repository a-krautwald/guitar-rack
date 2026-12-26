#include "MainComponent.h"

namespace
{
const juce::Colour stage { 0xff161518 }, panel { 0xff222025 }, text { 0xffe6e0d4 }, dim { 0xff9a948a };
const juce::Colour bone { 0xffcfc6b0 }, oxide { 0xff7a2e23 }, ink { 0xff1d1a17 };
const juce::Rectangle<int> inputStrip { 16, 64, 150, 772 }, outputStrip { 1434, 64, 150, 772 };
constexpr int boardLeft = 182, boardWidth = 1236, pedalHeight = 268, pedalGap = 14;
constexpr std::array<int, 2> rowTops { 288, 568 };
const juce::Colour amber { 0xffffa62b }, green { 0xff7fd069 }, red { 0xffff4b3a };

void log (const juce::String& message)
{
    juce::Logger::writeToLog (juce::Time::getCurrentTime().toString (false, true, true, true) + "  " + message);
}

juce::Font font (float height, bool bold = false)
{
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
}

void drawEnclosure (juce::Graphics& g, juce::Rectangle<int> bounds, juce::Colour colour)
{
    const auto r = bounds.toFloat().reduced (1.0f);
    g.setGradientFill ({ colour.brighter (0.08f), r.getTopLeft(), colour.darker (0.25f), r.getBottomLeft(), false });
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.drawRoundedRectangle (r, 10.0f, 1.5f);

    for (auto corner : { r.reduced (12.0f).getTopLeft(), r.reduced (12.0f).getTopRight(),
                         r.reduced (12.0f).getBottomLeft(), r.reduced (12.0f).getBottomRight() })
    {
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre (corner));
    }
}

void drawStomp (juce::Graphics& g, juce::Rectangle<float> r, const juce::Component& button, bool highlighted, bool down)
{
    const auto size = juce::jmin (r.getWidth(), r.getHeight()) - 4.0f;
    const auto cap = juce::Rectangle<float> (size, size).withCentre (r.getCentre());
    g.setColour (juce::Colour (0xff4c4a4d));
    g.fillEllipse (cap);
    const auto top = cap.reduced (down ? 9.0f : 7.0f);
    g.setGradientFill ({ juce::Colour (highlighted ? 0xfff2f0ec : 0xffdcd9d3), top.getTopLeft(),
                         juce::Colour (0xff838086), top.getBottomRight(), false });
    g.fillEllipse (top);
    g.setColour (button.hasKeyboardFocus (true) ? amber : juce::Colours::black.withAlpha (0.6f));
    g.drawEllipse (cap, 1.5f);
}
} // namespace

//==============================================================================
RackLookAndFeel::RackLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, stage);
    setColour (juce::TextButton::buttonColourId, panel.brighter (0.1f));
    setColour (juce::TextButton::buttonOnColourId, red.darker (0.3f));
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    setColour (juce::ComboBox::backgroundColourId, panel.brighter (0.1f));
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::Label::textColourId, text);
}

void RackLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float position,
                                        float startAngle, float endAngle, juce::Slider& slider)
{
    const auto area = juce::Rectangle<int> (x, y, width, height).toFloat();
    const auto size = juce::jmin (area.getWidth(), area.getHeight()) - 6.0f;
    const auto r = juce::Rectangle<float> (size, size).withCentre (area.getCentre());
    const auto centre = r.getCentre();

    g.setColour (slider.findColour (juce::Slider::textBoxTextColourId).withAlpha (0.55f));
    for (int i = 0; i <= 10; ++i)
    {
        const auto angle = startAngle + (endAngle - startAngle) * static_cast<float> (i) / 10.0f;
        g.drawLine ({ centre.getPointOnCircumference (size * 0.46f, angle), centre.getPointOnCircumference (size * 0.5f, angle) }, 1.5f);
    }

    const auto cap = r.reduced (size * 0.1f);
    g.setGradientFill ({ juce::Colour (0xff3c393d), cap.getTopLeft(), juce::Colour (0xff121113), cap.getBottomRight(), false });
    g.fillEllipse (cap);
    g.setColour (slider.hasKeyboardFocus (true) ? amber : juce::Colours::black);
    g.drawEllipse (cap, 1.5f);

    const auto angle = startAngle + (endAngle - startAngle) * position;
    g.setColour (juce::Colours::white);
    g.drawLine ({ centre.getPointOnCircumference (size * 0.16f, angle), centre.getPointOnCircumference (size * 0.37f, angle) }, 3.0f);
}

juce::Label* RackLookAndFeel::createSliderTextBox (juce::Slider& slider)
{
    // Room for the value on a crowded board.
    auto* box = LookAndFeel_V4::createSliderTextBox (slider);
    box->setMinimumHorizontalScale (0.65f);
    box->setBorderSize ({});
    return box;
}

//==============================================================================
Knob::Knob (rack::Parameter& p, juce::Colour inkColour) : parameter (p)
{
    const juce::String unit (p.unit);
    const auto whole = unit == " dB" || unit == " ms" || ! p.choices.empty();
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxTextColourId, inkColour);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
    slider.setRange (p.min, p.max, whole ? 1.0 : 0.1);
    slider.setNumDecimalPlacesToDisplay (whole ? 0 : 1);
    slider.setTextValueSuffix (p.unit);
    if (! p.choices.empty())
    {
        slider.textFromValueFunction = [&p] (double v) { return juce::String (p.choices[static_cast<size_t> (juce::roundToInt (v))]); };
        slider.valueFromTextFunction = [&p] (const juce::String& typed)
        {
            for (size_t i = 0; i < p.choices.size(); ++i)
                if (juce::String (p.choices[i]).startsWithIgnoreCase (typed.trim()))
                    return static_cast<double> (i);
            return static_cast<double> (p.load());
        };
        slider.updateText();
    }
    slider.setDoubleClickReturnValue (true, p.defaultValue);
    slider.setTitle (p.name);
    slider.onValueChange = [this] { parameter = static_cast<float> (slider.getValue()); };
    sync();

    label.setText (p.name, juce::dontSendNotification);
    label.setFont (font (14.0f, true));
    label.setColour (juce::Label::textColourId, inkColour);
    label.setJustificationType (juce::Justification::centred);
    label.setMinimumHorizontalScale (0.65f);
    label.setBorderSize ({});

    addAndMakeVisible (slider);
    addAndMakeVisible (label);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromTop (20));
    slider.setBounds (r);
}

//==============================================================================
Footswitch::Footswitch (rack::Switch& p, const juce::String& name, const juce::String& key) : Button (name), parameter (p)
{
    setClickingTogglesState (true);
    setTooltip (name + " on or off (" + key + ")");
    onStateChange = [this]
    {
        parameter = getToggleState();
        if (auto* parent = getParentComponent())
            parent->repaint();
    };
    sync();
}

void Footswitch::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    auto r = getLocalBounds().toFloat();
    const auto light = juce::Rectangle<float> (12.0f, 12.0f).withCentre (r.removeFromTop (18.0f).getCentre());
    if (getToggleState())
    {
        g.setColour (red.withAlpha (0.3f));
        g.fillEllipse (light.expanded (3.0f));
    }
    g.setColour (getToggleState() ? red : juce::Colour (0xff3a1512));
    g.fillEllipse (light);

    drawStomp (g, r, *this, highlighted, down);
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
    g.setFont (font (14.0f, true));
    g.drawText (getName(), r.removeFromTop (18.0f), juce::Justification::centred);
    drawStomp (g, r, *this, highlighted, down);
}

//==============================================================================
void LevelMeter::update (float peak)
{
    const auto db = juce::Decibels::gainToDecibels (peak, -80.0f);
    shownDb = juce::jmax (db, shownDb - 1.2f);
    clipFrames = peak >= 0.99f ? 45 : juce::jmax (0, clipFrames - 1);
    repaint();
}

void LevelMeter::paint (juce::Graphics& g)
{
    constexpr int segments = 24;
    const auto r = getLocalBounds().toFloat();
    const auto step = r.getHeight() / segments;

    for (int i = 0; i < segments; ++i)
    {
        const auto db = juce::jmap (static_cast<float> (i), 0.0f, segments - 1.0f, -60.0f, 0.0f);
        const auto isTop = i == segments - 1;
        const auto lit = isTop ? clipFrames > 0 : shownDb >= db;
        const auto colour = isTop ? red : db > -12.0f ? amber : green;
        g.setColour (lit ? colour : colour.withAlpha (0.13f));
        g.fillRect (r.getX(), r.getBottom() - step * static_cast<float> (i + 1) + 1.0f, r.getWidth(), step - 2.0f);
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
    drawEnclosure (g, getLocalBounds(), bone);

    const auto screen = getLocalBounds().reduced (18).withTrimmedRight (112).toFloat();
    g.setColour (juce::Colour (0xff0d0c0e));
    g.fillRoundedRectangle (screen, 6.0f);

    const auto inTune = reading && std::abs (reading->cents) < 3.0f;
    const auto colour = inTune ? green : amber;

    // One bar for every 5 cents, with the centre bar meaning in tune.
    auto scale = screen.reduced (14.0f, 0.0f).withTop (screen.getBottom() - 62.0f).withHeight (34.0f);
    const auto step = scale.getWidth() / 21.0f;
    const auto active = reading ? juce::roundToInt (reading->cents / 5.0f) : 99;
    for (int i = -10; i <= 10; ++i)
    {
        const auto isCentre = i == 0;
        const auto lit = isCentre ? inTune : reading && ! inTune && (i == active || (active == 0 && i == (reading->cents > 0 ? 1 : -1)));
        const auto height = isCentre ? 34.0f : i % 5 == 0 ? 26.0f : 18.0f;
        g.setColour (lit ? colour : juce::Colour (0xff343136));
        g.fillRoundedRectangle (juce::Rectangle<float> (step - 4.0f, height)
                                    .withCentre ({ scale.getX() + step * (static_cast<float> (i) + 10.5f), scale.getCentreY() }), 2.0f);
    }

    g.setFont (font (12.0f));
    g.setColour (dim);
    auto captions = scale.withY (scale.getBottom() + 4.0f).withHeight (16.0f);
    g.drawText ("flat", captions, juce::Justification::left);
    g.drawText ("sharp", captions, juce::Justification::right);

    const auto noteArea = screen.withHeight (108.0f);
    if (reading)
    {
        g.setColour (colour);
        g.setFont (font (82.0f, true));
        g.drawText (juce::MidiMessage::getMidiNoteName (reading->midiNote, true, true, 4), noteArea, juce::Justification::centred);

        g.setColour (dim);
        const auto cents = juce::roundToInt (reading->cents);
        g.setFont (font (12.0f));
        g.drawText (juce::String (reading->hz, 1) + " Hz   " + (cents > 0 ? "+" : "") + juce::String (cents) + " cents",
                    captions, juce::Justification::centred);
    }
    else
    {
        g.setColour (dim);
        g.setFont (font (16.0f));
        g.drawText ("Play a single string", noteArea, juce::Justification::centred);
    }

    g.setColour (ink);
    g.setFont (font (24.0f, true));
    const auto side = getLocalBounds().removeFromRight (128).withTrimmedRight (12);
    g.drawText ("TUNER", side.withTop (24).withHeight (28), juce::Justification::centred);
    g.setFont (font (13.0f));
    g.drawFittedText (footswitch.getToggleState() ? "Output silenced" : "Step on it to silence the output",
                      side.withTop (52).withHeight (36), juce::Justification::centredTop, 2, 1.0f);
}

void TunerPedal::resized()
{
    footswitch.setBounds (getLocalBounds().removeFromRight (128).withTrimmedRight (12).withTop (getHeight() - 108).withHeight (90).withSizeKeepingCentre (74, 90));
}

//==============================================================================
Pedal::Pedal (rack::Engine::Unit u, const juce::String& name, const juce::String& key, juce::Colour bodyColour, juce::Colour inkColour,
              rack::Switch* onOff, std::initializer_list<rack::Parameter*> parameters)
    : Component (name), unit (u), body (bodyColour), ink (inkColour)
{
    for (auto* p : parameters)
        addAndMakeVisible (*knobs.emplace_back (std::make_unique<Knob> (*p, ink)));
    if (onOff != nullptr)
    {
        footswitch = std::make_unique<Footswitch> (*onOff, name, key);
        addAndMakeVisible (*footswitch);
    }
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    for (auto* c : getChildren())
        c->setMouseCursor (juce::MouseCursor::NormalCursor);
}

void Pedal::mouseDown (const juce::MouseEvent& e) { grabbedAt = e.getPosition(); }

void Pedal::mouseDrag (const juce::MouseEvent& e)
{
    dragging = dragging || e.getDistanceFromDragStart() > 5;
    if (dragging && onDrag)
        onDrag (e.getEventRelativeTo (getParentComponent()).getPosition() - grabbedAt);
}

void Pedal::mouseUp (const juce::MouseEvent&)
{
    if (std::exchange (dragging, false) && onDrop)
        onDrop();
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

void Pedal::sync()
{
    for (auto& k : knobs)
        k->sync();
    if (footswitch != nullptr)
        footswitch->sync();
}

void Pedal::paint (juce::Graphics& g)
{
    drawEnclosure (g, getLocalBounds(), body);
    g.setColour (ink);
    g.setFont (font (21.0f, true));
    g.drawFittedText (getName().toUpperCase(), 10, getHeight() - 142, getWidth() - 20, 26, juce::Justification::centred, 1, 0.6f);
    g.setFont (font (13.0f));
    g.drawText (footswitch == nullptr || footswitch->getToggleState() ? caption : "Bypassed", 0, getHeight() - 118, getWidth(), 18, juce::Justification::centred);
}

void Pedal::resized()
{
    const auto count = static_cast<int> (knobs.size());
    const auto width = juce::jmin (90, (getWidth() - 12) / count);
    for (int i = 0; i < count; ++i)
        knobs[static_cast<size_t> (i)]->setBounds (getWidth() / 2 - count * width / 2 + i * width, 20, width, 100);
    std::vector<juce::Component*> switches;
    if (footswitch != nullptr)
        switches.push_back (footswitch.get());
    for (auto& stomp : stomps)
        switches.push_back (stomp.get());

    const auto total = static_cast<int> (switches.size());
    const auto size = juce::jmin (74, (getWidth() - 12) / total);
    const auto gap = total > 1 ? juce::jmin (24, (getWidth() - 12 - total * size) / (total - 1)) : 0;
    auto x = (getWidth() - total * size - (total - 1) * gap) / 2;
    for (auto* c : switches)
    {
        c->setBounds (x, getHeight() - 98, size, 90);
        x += size + gap;
    }
}

//==============================================================================
AmpPanel::AmpPanel (rack::Engine& engine)
    : ampSwitch (engine.ampOn, "Amp", "6"), cabinetSwitch (engine.cabinetOn, "Speaker cabinet", "7")
{
    for (auto* p : { &engine.ampGain, &engine.ampBass, &engine.ampMid, &engine.ampTreble, &engine.ampPresence, &engine.ampLevelDb })
        addAndMakeVisible (*knobs.emplace_back (std::make_unique<Knob> (*p, ink)));
    addAndMakeVisible (ampSwitch);
    addAndMakeVisible (cabinetSwitch);
}

void AmpPanel::sync()
{
    for (auto& k : knobs)
        k->sync();
    ampSwitch.sync();
    cabinetSwitch.sync();
}

void AmpPanel::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (juce::Colour (0xff232126));
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (juce::Colours::black);
    g.drawRoundedRectangle (r, 10.0f, 2.0f);

    // Speaker cloth
    const auto cloth = getLocalBounds().reduced (14).withTrimmedBottom (130);
    g.setColour (juce::Colour (0xff37332f));
    g.fillRect (cloth);
    g.saveState();
    g.reduceClipRegion (cloth);
    g.setColour (juce::Colour (0xff2a2724));
    for (int x = cloth.getX() - cloth.getHeight(); x < cloth.getRight(); x += 7)
    {
        g.drawLine (static_cast<float> (x), static_cast<float> (cloth.getBottom()), static_cast<float> (x + cloth.getHeight()), static_cast<float> (cloth.getY()), 1.5f);
        g.drawLine (static_cast<float> (x), static_cast<float> (cloth.getY()), static_cast<float> (x + cloth.getHeight()), static_cast<float> (cloth.getBottom()), 1.5f);
    }
    g.restoreState();
    g.setColour (bone);
    g.drawRect (cloth, 2);
    g.setFont (font (26.0f, true));
    g.drawText ("AMP", cloth, juce::Justification::centred);

    const auto plate = getLocalBounds().reduced (14).removeFromBottom (122);
    g.setColour (bone);
    g.fillRoundedRectangle (plate.toFloat(), 4.0f);
    g.setColour (ink);
    g.setFont (font (14.0f, true));
    g.drawText ("Amp", ampSwitch.getX() - 20, plate.getY() + 8, ampSwitch.getWidth() + 40, 18, juce::Justification::centred);
    g.drawText ("Cabinet", cabinetSwitch.getX() - 20, plate.getY() + 8, cabinetSwitch.getWidth() + 40, 18, juce::Justification::centred);
}

void AmpPanel::resized()
{
    const auto plate = getLocalBounds().reduced (14).removeFromBottom (122);
    for (size_t i = 0; i < knobs.size(); ++i)
        knobs[i]->setBounds (plate.getX() + 16 + static_cast<int> (i) * 98, plate.getY() + 7, 92, 108);
    ampSwitch.setBounds (plate.getRight() - 196, plate.getY() + 28, 74, 90);
    cabinetSwitch.setBounds (plate.getRight() - 94, plate.getY() + 28, 74, 90);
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

MainComponent::MainComponent (juce::PropertiesFile& settingsToUse, std::unique_ptr<juce::AudioDeviceManager> manager,
                              juce::File recordingsFolder)
    : presets (engine, settingsToUse),
      recorder (std::move (recordingsFolder)),
      settings (settingsToUse),
      devices (std::move (manager)),
      inputTrim (engine.inputTrimDb, text),
      outputLevel (engine.outputDb, text),
      tunerPedal (engine.tunerOn),
      gatePedal (rack::Engine::Unit::gate, "Noise gate", "1 or G", juce::Colour (0xff4b5157), text, &engine.gateOn, { &engine.gateThresholdDb, &engine.gateReleaseMs }),
      sustainPedal (rack::Engine::Unit::sustain, "Sustain", "2", juce::Colour (0xff2f5a6b), text, &engine.sustainOn, { &engine.sustainAmount, &engine.sustainLevelDb }),
      octavePedal (rack::Engine::Unit::octave, "Octave", "3", juce::Colour (0xff4a3a63), text, &engine.octaveOn, { &engine.octaveDown, &engine.octaveDry }),
      overdrivePedal (rack::Engine::Unit::overdrive, "Overdrive", "4", juce::Colour (0xff4f7042), text, &engine.overdriveOn,
                      { &engine.overdriveDrive, &engine.overdriveTone, &engine.overdriveLevelDb }),
      fuzzPedal (rack::Engine::Unit::fuzz, "Fuzz", "5", oxide, text, &engine.fuzzOn, { &engine.fuzzAmount, &engine.fuzzTone, &engine.fuzzLevelDb }),
      modulationPedal (rack::Engine::Unit::modulation, "Modulation", "8", juce::Colour (0xff2c6e63), text, &engine.modulationOn,
                       { &engine.modulationType, &engine.modulationSpeed, &engine.modulationDepth }),
      superFreezePedal (rack::Engine::Unit::superFreeze, "Super freeze", {}, juce::Colour (0xff3d7f9e), text, nullptr,
                        { &engine.superHold, &engine.superFade, &engine.superLevelDb }),
      freezePedal (rack::Engine::Unit::freeze, "Freeze", "F or Space", juce::Colour (0xffb9cbd3), ink, &engine.freezeOn, { &engine.freezeLevelDb, &engine.freezeFade }),
      delayPedal (rack::Engine::Unit::delay, "Delay", "D", juce::Colour (0xff8a6a2c), text, &engine.delayOn,
                  { &engine.delayMs, &engine.delayRepeats, &engine.delayTone, &engine.delayMix }),
      reverbPedal (rack::Engine::Unit::reverb, "Reverb", "V", juce::Colour (0xff27324f), text, &engine.reverbOn,
                   { &engine.reverbSeconds, &engine.reverbTone, &engine.reverbMix }),
      ampPanel (engine)
{
    setLookAndFeel (&lookAndFeel);
    setWantsKeyboardFocus (true);

    title.setText ("GUITAR RACK", juce::dontSendNotification);
    title.setFont (font (20.0f, true));
    status.setFont (font (14.0f));
    status.setColour (juce::Label::textColourId, dim);

    for (auto* c : std::initializer_list<juce::Component*> { &title, &status, &notice, &audioSettings, &fullScreen, &record, &openRecordings, &inputChoice, &outputChoice, &inputMeter,
                                                             &outputMeter, &inputTrim, &outputLevel, &mute, &tunerPedal, &ampPanel, &presetChoice, &savePresetButton })
        addAndMakeVisible (c);
    for (auto* p : pedals)
    {
        addAndMakeVisible (p);
        p->onDrag = [this, p] (juce::Point<int> topLeft) { drag (*p, topLeft); };
        p->onDrop = [this] { drop(); };
    }
    presetChoice.setTitle ("Preset");
    presetChoice.onChange = [this] { presetChosen(); };
    savePresetButton.setTooltip ("Keep this sound as a preset of your own");
    savePresetButton.onClick = [this] { askForPresetName(); };
    freezePedal.addStomp ("Add", "Add what you're playing to the frozen sound (A)").onClick = [this] { addToFreeze(); };
    superTrigger = &superFreezePedal.addStomp ("Freeze", "Hold what you're playing as a new layer, which fades out by itself (S)");
    superTrigger->onClick = [this] { engine.triggerSuperFreeze(); };
    superFreezePedal.addStomp ("Clear", "Let go of every layer (C)").onClick = [this] { engine.clearSuperFreeze(); };
    superFreezePedal.knobs[0]->slider.setTooltip ("How long each layer stays before it starts to fade");
    superFreezePedal.knobs[1]->slider.setTooltip ("How long the fade takes");
    gatePedal.knobs[0]->slider.setTooltip ("Turn up until the hum stops when you're not playing");
    addChildComponent (noticeAction);
    addChildComponent (quit);

    notice.setFont (font (14.0f));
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
    g.fillAll (stage);
    g.setColour (panel);
    g.fillRoundedRectangle (inputStrip.toFloat(), 8.0f);
    g.fillRoundedRectangle (outputStrip.toFloat(), 8.0f);

    g.setColour (text);
    g.setFont (font (16.0f, true));
    g.drawText ("Input", inputStrip.withHeight (36), juce::Justification::centred);
    g.drawText ("Output", outputStrip.withHeight (36), juce::Justification::centred);

    // The patch cable running behind the pedals.
    g.setColour (juce::Colour (0xff34313a));
    for (auto y : rowTops)
        g.fillRect (inputStrip.getRight(), y + 132, outputStrip.getX() - inputStrip.getRight(), 6);

    for (size_t row = 0; row < rows.size(); ++row)
    {
        const auto isEmpty = rows[row].empty();
        const auto isTarget = dragged != nullptr && std::find (rows[row].begin(), rows[row].end(), dragged) != rows[row].end();
        if (! isEmpty && ! isTarget)
            continue;

        const auto space = (isTarget ? slot : juce::Rectangle<int> (boardLeft, rowTops[row], boardWidth, pedalHeight)).toFloat().reduced (2.0f);
        g.setColour (stage);
        g.fillRoundedRectangle (space, 10.0f);
        g.setColour (isTarget ? amber : dim.withAlpha (0.5f));
        g.drawRoundedRectangle (space, 10.0f, 2.0f);
        g.setFont (font (15.0f));
        g.drawFittedText (row == 0 ? "Before the amp" : "After the amp", space.toNearestInt().reduced (8), juce::Justification::centred, 2);
    }
}

void MainComponent::resized()
{
    title.setBounds (12, 14, 164, 32);
    quit.setBounds (getWidth() - 76, 16, 60, 28);
    fullScreen.setBounds (getWidth() - (isFullScreen ? 172 : 106), 16, 90, 28);
    audioSettings.setBounds (fullScreen.getX() - 126, 16, 120, 28);
    noticeAction.setBounds (audioSettings.getX() - 136, 16, 130, 28);
    presetChoice.setBounds (182, 16, 270, 28);
    savePresetButton.setBounds (460, 16, 70, 28);
    notice.setBounds (544, 10, noticeAction.getX() - 550, 40);
    openRecordings.setBounds (getWidth() - 116, getHeight() - 40, 100, 28);
    record.setBounds (getWidth() - 242, getHeight() - 40, 120, 28);
    status.setBounds (12, getHeight() - 40, record.getX() - 24, 28);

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

    tunerPedal.setBounds (182, 64, 384, 212);
    ampPanel.setBounds (580, 64, 838, 212);
    layOutPedals (false);
}

//==============================================================================
Pedal& MainComponent::pedal (rack::Engine::Unit unit)
{
    return **std::find_if (pedals.begin(), pedals.end(), [unit] (auto* p) { return p->unit == unit; });
}

/** The front row plays into the amp, and the back row comes after it. */
void MainComponent::fillRows()
{
    size_t row = 0;
    for (auto& r : rows)
        r.clear();
    for (auto unit : engine.order())
    {
        if (unit == rack::Engine::Unit::amp)
            row = 1;
        else
            rows[row].push_back (&pedal (unit));
    }
}

void MainComponent::layOutPedals (bool animate)
{
    for (size_t row = 0; row < rows.size(); ++row)
    {
        // Pedals with more knobs are wider, and a crowded row squeezes them all.
        auto total = 0.0f;
        for (const auto* p : rows[row])
            total += p->widthNeeded();
        const auto space = static_cast<float> (boardWidth - pedalGap * (static_cast<int> (rows[row].size()) - 1));
        const auto unitWidth = juce::jmin (space / total, 80.0f);

        auto x = static_cast<float> (boardLeft) + 0.5f * (space - unitWidth * total);
        for (auto* p : rows[row])
        {
            const auto width = unitWidth * p->widthNeeded();
            const auto bounds = juce::Rectangle<int>::leftTopRightBottom (juce::roundToInt (x), rowTops[row],
                                                                           juce::roundToInt (x + width), rowTops[row] + pedalHeight);
            x += width + static_cast<float> (pedalGap);
            if (p == dragged)
                slot = bounds;
            else if (animate)
                animator.animateComponent (p, bounds, 1.0f, 140, false, 1.0, 0.0);
            else
            {
                animator.cancelAnimation (p, false);
                p->setBounds (bounds);
            }
        }
    }
    repaint();
}

void MainComponent::drag (Pedal& p, juce::Point<int> topLeft)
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

    // It goes before the first pedal whose middle is further right than its own.
    const auto centre = p.getBounds().getCentre();
    const auto row = static_cast<size_t> (centre.y > (rowTops[0] + pedalHeight + rowTops[1]) / 2 ? 1 : 0);
    const auto before = rows;
    for (auto& r : rows)
        std::erase (r, &p);
    auto place = rows[row].begin();
    while (place != rows[row].end() && animator.getComponentDestination (*place).getCentreX() < centre.x)
        ++place;
    rows[row].insert (place, &p);

    if (isNew || rows != before)
        layOutPedals (true);
}

void MainComponent::drop()
{
    if (auto* p = std::exchange (dragged, nullptr))
        p->setAlpha (1.0f);

    rack::Engine::Order order {};
    size_t i = 0;
    for (const auto* p : rows[0])
        order[i++] = p->unit;
    order[i++] = rack::Engine::Unit::amp;
    for (const auto* p : rows[1])
        order[i++] = p->unit;
    engine.setOrder (order);
    layOutPedals (true);
}

/** Moves the pedal that has the keyboard focus, for those who don't use a mouse. */
bool MainComponent::nudge (juce::KeyPress key)
{
    for (auto* p : pedals)
    {
        if (! p->hasKeyboardFocus (true))
            continue;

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
            else if (key.isKeyCode (row == 0 ? juce::KeyPress::downKey : juce::KeyPress::upKey))
            {
                auto& other = rows[1 - row];
                const auto index = juce::jmin (found - r.begin(), static_cast<std::ptrdiff_t> (other.size()));
                r.erase (found);
                other.insert (other.begin() + index, p);
            }
            drop();
            return true;
        }
    }
    return false;
}

//==============================================================================
/** Brings everything on the board in line with the engine, after a preset or saved settings were loaded. */
void MainComponent::showSound()
{
    for (auto* p : pedals)
        p->sync();
    ampPanel.sync();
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
    if (key == juce::KeyPress::escapeKey && isFullScreen && onFullScreen)
    {
        onFullScreen (false);
        return true;
    }

    if (key.getModifiers().isCtrlDown() && nudge (key))
        return true;

    const auto toggle = [] (juce::Button& b) { b.setToggleState (! b.getToggleState(), juce::sendNotification); return true; };

    switch (juce::CharacterFunctions::toLowerCase (key.getTextCharacter()))
    {
        case '1': return toggle (*gatePedal.footswitch);
        case '2': return toggle (*sustainPedal.footswitch);
        case '3': return toggle (*octavePedal.footswitch);
        case '4': return toggle (*overdrivePedal.footswitch);
        case '5': return toggle (*fuzzPedal.footswitch);
        case '6': return toggle (ampPanel.ampSwitch);
        case '7': return toggle (ampPanel.cabinetSwitch);
        case '8': return toggle (*modulationPedal.footswitch);
        case ' ':
        case 'f': return toggle (*freezePedal.footswitch);
        case 'a': addToFreeze(); return true;
        case 's': engine.triggerSuperFreeze(); return true;
        case 'c': engine.clearSuperFreeze(); return true;
        case 'd': return toggle (*delayPedal.footswitch);
        case 'v': return toggle (*reverbPedal.footswitch);
        case 't': return toggle (tunerPedal.footswitch);
        case 'g': return toggle (*gatePedal.footswitch);
        case 'm': return toggle (mute);
        case 'r': toggleRecording(); return true;
        default:  return false;
    }
}

/** With nothing frozen yet, this freezes the first layer. */
void MainComponent::addToFreeze()
{
    if (engine.freezeOn.load())
        engine.addToFreeze();
    else
        freezePedal.footswitch->setToggleState (true, juce::sendNotification);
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
    {
        recorder.stop();
        if (recorder.lostAudio())
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Some of the recording is missing",
                                                    "The disk couldn't keep up.", {}, this);
    }
    else
    {
        const auto hasSoundcard = devices == nullptr || devices->getCurrentAudioDevice() != nullptr;
        const auto error = recorder.start (hasSoundcard ? deviceSampleRate.load() : 0.0);
        if (error.isNotEmpty())
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Recording didn't start", error, {}, this);
    }
    updateRecording();
}

void MainComponent::updateRecording()
{
    // A recording can't change sample rate halfway through.
    if (recorder.isRecording() && ! juce::exactlyEqual (recorder.sampleRate(), deviceSampleRate.load()))
        recorder.stop();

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
    const auto layers = engine.freezeLayers.load();
    freezePedal.setCaption (layers > 1 ? "Holding " + juce::String (layers) + " layers" : "Holding");
    const auto superLayers = engine.superLayers.load();
    superFreezePedal.setCaption (superLayers == 0 ? juce::String ("Ready") : "Holding " + juce::String (superLayers) + (superLayers == 1 ? " layer" : " layers"));
    superTrigger->setLit (superLayers > 0);
    gatePedal.setCaption (engine.gateOpen ? "Open" : "Closed");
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

    updateRecording();
    updateNotice();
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

void MainComponent::changeListenerCallback (juce::ChangeBroadcaster*)
{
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
        status.setText (reopenState != nullptr ? juce::String() : "No soundcard. Plug it in and press Reconnect, or pick one in Audio settings.", juce::dontSendNotification);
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
        message = "No soundcard";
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

    notice.setText (message, juce::dontSendNotification);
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
    if (const auto order = Presets::readOrder (settings.getValue ("order")))
        engine.setOrder (*order);
    showSound();
    updatePresets();
    mute.setToggleState (engine.muted.load(), juce::sendNotificationSync);
    inputIndex = settings.getIntValue ("input", 0);
}

void MainComponent::saveSettings()
{
    for (auto* p : engine.parameters)
        settings.setValue (p->id, p->load());
    for (auto* p : engine.switches)
        settings.setValue (p->id, p->load());
    settings.setValue ("order", Presets::describe (engine.order()));
    settings.setValue ("input", inputIndex.load());

    if (devices != nullptr && devices->getCurrentAudioDevice() != nullptr)
        if (const auto xml = devices->createStateXml())
            settings.setValue ("soundcard", xml.get());

    settings.saveIfNeeded();
}
