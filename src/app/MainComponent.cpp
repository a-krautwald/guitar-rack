#include "MainComponent.h"

namespace
{
const juce::Colour stage { 0xff161518 }, panel { 0xff222025 }, text { 0xffe6e0d4 }, dim { 0xff9a948a };
const juce::Colour bone { 0xffcfc6b0 }, oxide { 0xff7a2e23 }, ink { 0xff1d1a17 };
const juce::Colour amber { 0xffffa62b }, green { 0xff7fd069 }, red { 0xffff4b3a };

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

//==============================================================================
Knob::Knob (const juce::String& name, const juce::String& suffix, double min, double max, double defaultValue,
            juce::Colour inkColour)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 18);
    slider.setRange (min, max, 1.0);
    slider.setValue (defaultValue, juce::dontSendNotification);
    slider.setDoubleClickReturnValue (true, defaultValue);
    slider.setTextValueSuffix (suffix);
    slider.setColour (juce::Slider::textBoxTextColourId, inkColour);
    slider.setTitle (name);

    label.setText (name, juce::dontSendNotification);
    label.setFont (font (14.0f, true));
    label.setColour (juce::Label::textColourId, inkColour);
    label.setJustificationType (juce::Justification::centred);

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
Footswitch::Footswitch (const juce::String& name) : Button (name)
{
    setClickingTogglesState (true);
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

    const auto size = juce::jmin (r.getWidth(), r.getHeight()) - 4.0f;
    const auto cap = juce::Rectangle<float> (size, size).withCentre (r.getCentre());
    g.setColour (juce::Colour (0xff4c4a4d));
    g.fillEllipse (cap);
    const auto top = cap.reduced (down ? 9.0f : 7.0f);
    g.setGradientFill ({ juce::Colour (highlighted ? 0xfff2f0ec : 0xffdcd9d3), top.getTopLeft(),
                         juce::Colour (0xff838086), top.getBottomRight(), false });
    g.fillEllipse (top);
    g.setColour (hasKeyboardFocus (true) ? amber : juce::Colours::black.withAlpha (0.6f));
    g.drawEllipse (cap, 1.5f);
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
TunerPedal::TunerPedal()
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

    const auto screen = getLocalBounds().reduced (26).withHeight (178).toFloat();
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

    const auto noteArea = screen.withHeight (104.0f);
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
    g.drawText ("TUNER", getLocalBounds().withTop (216).withHeight (30), juce::Justification::centred);
    g.setFont (font (13.0f));
    g.drawText (footswitch.getToggleState() ? "Output silenced" : "Always listening. Step on it to silence the output",
                getLocalBounds().withTop (244).withHeight (20), juce::Justification::centred);
}

void TunerPedal::resized()
{
    footswitch.setBounds (getLocalBounds().removeFromBottom (112).withTrimmedBottom (18).withSizeKeepingCentre (74, 94));
}

//==============================================================================
GatePedal::GatePedal()
    : threshold ("Threshold", " dB", -80.0, -20.0, -60.0, text),
      release ("Release", " ms", 20.0, 1000.0, 200.0, text)
{
    threshold.slider.setTooltip ("Turn up until the hum stops when you're not playing");
    footswitch.setTooltip ("Noise gate on or off (G)");
    addAndMakeVisible (threshold);
    addAndMakeVisible (release);
    addAndMakeVisible (footswitch);
}

void GatePedal::setOpen (bool nowOpen)
{
    if (std::exchange (open, nowOpen) != nowOpen)
        repaint();
}

void GatePedal::paint (juce::Graphics& g)
{
    drawEnclosure (g, getLocalBounds(), oxide);
    g.setColour (text);
    g.setFont (font (24.0f, true));
    g.drawText ("NOISE GATE", getLocalBounds().withTop (216).withHeight (30), juce::Justification::centred);
    g.setFont (font (13.0f));
    g.drawText (! footswitch.getToggleState() ? "Bypassed" : open ? "Open" : "Closed",
                getLocalBounds().withTop (244).withHeight (20), juce::Justification::centred);
}

void GatePedal::resized()
{
    auto knobs = getLocalBounds().reduced (20, 0).withTop (40).withHeight (150);
    threshold.setBounds (knobs.removeFromLeft (knobs.getWidth() / 2).reduced (4, 0));
    release.setBounds (knobs.reduced (4, 0));
    footswitch.setBounds (getLocalBounds().removeFromBottom (112).withTrimmedBottom (18).withSizeKeepingCentre (74, 94));
}

//==============================================================================
MainComponent::MainComponent (juce::PropertiesFile& settingsToUse, bool openAudio)
    : settings (settingsToUse),
      inputTrim ("Trim", " dB", -12.0, 24.0, 0.0, text),
      outputLevel ("Level", " dB", -60.0, 12.0, -12.0, text)
{
    setLookAndFeel (&lookAndFeel);
    setWantsKeyboardFocus (true);

    title.setText ("GUITAR RACK", juce::dontSendNotification);
    title.setFont (font (20.0f, true));
    status.setFont (font (14.0f));
    status.setColour (juce::Label::textColourId, dim);

    for (auto* c : std::initializer_list<juce::Component*> { &title, &status, &audioSettings, &inputChoice, &inputMeter,
                                                             &outputMeter, &inputTrim, &outputLevel, &mute, &tunerPedal, &gatePedal })
        addAndMakeVisible (c);
    addChildComponent (reconnect);

    audioSettings.onClick = [this] { showAudioSettings(); };
    reconnect.onClick = [this] { openSoundcard(); };
    inputChoice.setTitle ("Guitar input");
    inputChoice.onChange = [this]
    {
        if (inputChoice.getSelectedId() > 0)
            inputIndex = inputChoice.getSelectedId() - 1;
    };

    inputTrim.slider.onValueChange = [this] { engine.inputTrimDb = static_cast<float> (inputTrim.slider.getValue()); };
    outputLevel.slider.onValueChange = [this] { engine.outputDb = static_cast<float> (outputLevel.slider.getValue()); };
    gatePedal.threshold.slider.onValueChange = [this] { engine.gateThresholdDb = static_cast<float> (gatePedal.threshold.slider.getValue()); };
    gatePedal.release.slider.onValueChange = [this] { engine.gateReleaseMs = static_cast<float> (gatePedal.release.slider.getValue()); };

    mute.setClickingTogglesState (true);
    mute.setTooltip ("Silence the output (M)");
    mute.onStateChange = [this]
    {
        engine.muted = mute.getToggleState();
        mute.setButtonText (mute.getToggleState() ? "Muted" : "Mute");
    };
    tunerPedal.footswitch.onStateChange = [this] { engine.tunerOn = tunerPedal.footswitch.getToggleState(); tunerPedal.repaint(); };
    gatePedal.footswitch.onStateChange = [this] { engine.gateOn = gatePedal.footswitch.getToggleState(); gatePedal.repaint(); };

    loadSettings();
    setSize (960, 540);

    if (openAudio)
    {
        openSoundcard();
        devices.addAudioCallback (this);
        devices.addChangeListener (this);
    }
    updateDeviceInfo();
    startTimerHz (30);
}

MainComponent::~MainComponent()
{
    stopTimer();
    settingsWindow.deleteAndZero(); // it refers to the device manager
    devices.removeChangeListener (this);
    devices.removeAudioCallback (this);
    saveSettings();
    setLookAndFeel (nullptr);
}

void MainComponent::paint (juce::Graphics& g)
{
    g.fillAll (stage);
    g.setColour (panel);
    g.fillRoundedRectangle (juce::Rectangle<int> (16, 60, 150, 432).toFloat(), 8.0f);
    g.fillRoundedRectangle (juce::Rectangle<int> (getWidth() - 166, 60, 150, 432).toFloat(), 8.0f);

    g.setColour (text);
    g.setFont (font (16.0f, true));
    g.drawText ("Input", 16, 68, 150, 24, juce::Justification::centred);
    g.drawText ("Output", getWidth() - 166, 68, 150, 24, juce::Justification::centred);

    // The patch cable running behind the pedals.
    g.setColour (juce::Colour (0xff34313a));
    g.fillRect (166, 330, getWidth() - 332, 6);
}

void MainComponent::resized()
{
    title.setBounds (12, 14, 300, 32);
    audioSettings.setBounds (getWidth() - 146, 16, 130, 28);
    reconnect.setBounds (getWidth() - 266, 16, 110, 28);
    status.setBounds (12, getHeight() - 38, getWidth() - 24, 28);

    auto in = juce::Rectangle<int> (16, 60, 150, 432).reduced (14, 0).withTrimmedTop (38).withTrimmedBottom (14);
    inputChoice.setBounds (in.removeFromTop (28));
    inputTrim.setBounds (in.removeFromBottom (134));
    inputMeter.setBounds (in.reduced (46, 12));

    auto out = juce::Rectangle<int> (getWidth() - 166, 60, 150, 432).reduced (14, 0).withTrimmedTop (38).withTrimmedBottom (14);
    mute.setBounds (out.removeFromTop (28));
    outputLevel.setBounds (out.removeFromBottom (134));
    outputMeter.setBounds (out.reduced (46, 12));

    tunerPedal.setBounds (190, 60, 330, 432);
    gatePedal.setBounds (544, 60, 226, 432);
}

bool MainComponent::keyPressed (const juce::KeyPress& key)
{
    const auto toggle = [] (juce::Button& b) { b.setToggleState (! b.getToggleState(), juce::sendNotification); return true; };

    switch (juce::CharacterFunctions::toLowerCase (key.getTextCharacter()))
    {
        case 't': return toggle (tunerPedal.footswitch);
        case 'g': return toggle (gatePedal.footswitch);
        case 'm': return toggle (mute);
        default:  return false;
    }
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
    gatePedal.setOpen (engine.gateOpen);
    inputMeter.update (engine.takeInputPeak());
    outputMeter.update (engine.takeOutputPeak());
}

void MainComponent::audioDeviceAboutToStart (juce::AudioIODevice* device)
{
    prepare (device->getCurrentSampleRate());
}

void MainComponent::audioDeviceIOCallbackWithContext (const float* const* in, int numIn, float* const* out, int numOut,
                                                      int numSamples, const juce::AudioIODeviceCallbackContext&)
{
    const juce::ScopedNoDenormals noDenormals;
    const auto index = juce::jmin (inputIndex.load(), numIn - 1);
    engine.process (index >= 0 ? in[index] : nullptr, numOut > 0 ? out[0] : nullptr, numOut > 1 ? out[1] : nullptr, numSamples);

    for (int c = 2; c < numOut; ++c)
        if (out[c] != nullptr)
            juce::FloatVectorOperations::clear (out[c], numSamples);
}

//==============================================================================
void MainComponent::openSoundcard()
{
    for (auto* type : devices.getAvailableDeviceTypes())
        type->scanForDevices();

    if (const auto saved = settings.getXmlValue ("soundcard"))
    {
        // No fallback: quietly switching to a laptop's own microphone and speakers would howl.
        devices.initialise (2, 2, saved.get(), false);
    }
    else if (! chooseBestSoundcard())
    {
        devices.initialiseWithDefaultDevices (2, 2);
        mute.setToggleState (true, juce::sendNotification);
    }
    updateDeviceInfo();
}

/** First run: prefers an interface with its own ASIO driver over the generic wrappers. */
bool MainComponent::chooseBestSoundcard()
{
    for (auto* type : devices.getAvailableDeviceTypes())
    {
        if (type->getTypeName() != "ASIO")
            continue;

        juce::String best;
        for (const auto& name : type->getDeviceNames())
        {
            if (name.containsIgnoreCase ("generic") || name.containsIgnoreCase ("asio4all")
                || name.containsIgnoreCase ("realtek") || name.containsIgnoreCase ("fl studio"))
                continue;
            if (best.isEmpty() || name.containsIgnoreCase ("steinberg"))
                best = name;
        }
        if (best.isEmpty())
            return false;

        devices.initialise (2, 2, nullptr, false);
        devices.setCurrentAudioDeviceType ("ASIO", true);
        auto setup = devices.getAudioDeviceSetup();
        setup.inputDeviceName = setup.outputDeviceName = best;
        setup.useDefaultInputChannels = setup.useDefaultOutputChannels = true;
        if (devices.setAudioDeviceSetup (setup, true).isNotEmpty() || devices.getCurrentAudioDevice() == nullptr)
            return false;

        // The UR22C and its siblings have their Hi-Z switch on input 2.
        if (best.containsIgnoreCase ("steinberg"))
            inputIndex = 1;
        return true;
    }
    return false;
}

void MainComponent::changeListenerCallback (juce::ChangeBroadcaster*)
{
    updateDeviceInfo();
    saveSettings();
}

void MainComponent::updateDeviceInfo()
{
    auto* device = devices.getCurrentAudioDevice();
    reconnect.setVisible (device == nullptr);
    inputChoice.clear (juce::dontSendNotification);

    if (device == nullptr)
    {
        status.setText ("No soundcard. Plug it in and press Reconnect, or pick one in Audio settings.", juce::dontSendNotification);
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

    const auto rate = device->getCurrentSampleRate();
    const auto buffer = device->getCurrentBufferSizeSamples();
    const auto roundTrip = device->getInputLatencyInSamples() + device->getOutputLatencyInSamples();
    status.setText (device->getTypeName() + ": " + device->getName() + "   |   " + juce::String (rate / 1000.0, 1) + " kHz   |   "
                        + juce::String (buffer) + " sample buffer   |   delay "
                        + juce::String (1000.0 * roundTrip / rate, 1) + " ms, as reported by the driver",
                    juce::dontSendNotification);
}

void MainComponent::showAudioSettings()
{
    auto* selector = new juce::AudioDeviceSelectorComponent (devices, 1, 2, 2, 2, false, false, false, false);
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
    const auto load = [this] (Knob& knob, const char* key)
    {
        knob.slider.setValue (settings.getDoubleValue (key, knob.slider.getValue()), juce::sendNotificationSync);
    };
    load (inputTrim, "inputTrim");
    load (outputLevel, "outputLevel");
    load (gatePedal.threshold, "gateThreshold");
    load (gatePedal.release, "gateRelease");
    gatePedal.footswitch.setToggleState (settings.getBoolValue ("gateOn", true), juce::sendNotificationSync);
    mute.setToggleState (settings.getBoolValue ("muted", false), juce::sendNotificationSync);
    inputIndex = settings.getIntValue ("input", 0);
}

void MainComponent::saveSettings()
{
    settings.setValue ("inputTrim", inputTrim.slider.getValue());
    settings.setValue ("outputLevel", outputLevel.slider.getValue());
    settings.setValue ("gateThreshold", gatePedal.threshold.slider.getValue());
    settings.setValue ("gateRelease", gatePedal.release.slider.getValue());
    settings.setValue ("gateOn", gatePedal.footswitch.getToggleState());
    settings.setValue ("muted", mute.getToggleState());
    settings.setValue ("input", inputIndex.load());

    if (devices.getCurrentAudioDevice() != nullptr)
        if (const auto xml = devices.createStateXml())
            settings.setValue ("soundcard", xml.get());

    settings.saveIfNeeded();
}
