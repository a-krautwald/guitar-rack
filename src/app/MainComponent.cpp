#include "MainComponent.h"

namespace
{
const juce::Colour stage { 0xff161518 }, panel { 0xff222025 }, text { 0xffe6e0d4 }, dim { 0xff9a948a };
const juce::Colour bone { 0xffcfc6b0 }, oxide { 0xff7a2e23 }, ink { 0xff1d1a17 };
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
    : recorder (std::move (recordingsFolder)),
      settings (settingsToUse),
      devices (std::move (manager)),
      inputTrim ("Trim", " dB", -12.0, 24.0, 0.0, text),
      outputLevel ("Level", " dB", -60.0, 12.0, -12.0, text)
{
    setLookAndFeel (&lookAndFeel);
    setWantsKeyboardFocus (true);

    title.setText ("GUITAR RACK", juce::dontSendNotification);
    title.setFont (font (20.0f, true));
    status.setFont (font (14.0f));
    status.setColour (juce::Label::textColourId, dim);

    for (auto* c : std::initializer_list<juce::Component*> { &title, &status, &notice, &audioSettings, &fullScreen, &record, &openRecordings, &inputChoice, &outputChoice, &inputMeter,
                                                             &outputMeter, &inputTrim, &outputLevel, &mute, &tunerPedal, &gatePedal })
        addAndMakeVisible (c);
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
    quit.setBounds (getWidth() - 76, 16, 60, 28);
    fullScreen.setBounds (getWidth() - (isFullScreen ? 172 : 106), 16, 90, 28);
    audioSettings.setBounds (fullScreen.getX() - 126, 16, 120, 28);
    noticeAction.setBounds (audioSettings.getX() - 136, 16, 130, 28);
    notice.setBounds (170, 10, noticeAction.getX() - 176, 40);
    openRecordings.setBounds (getWidth() - 116, getHeight() - 40, 100, 28);
    record.setBounds (getWidth() - 242, getHeight() - 40, 120, 28);
    status.setBounds (12, getHeight() - 40, record.getX() - 24, 28);

    auto in = juce::Rectangle<int> (16, 60, 150, 432).reduced (14, 0).withTrimmedTop (38).withTrimmedBottom (14);
    inputChoice.setBounds (in.removeFromTop (28));
    inputTrim.setBounds (in.removeFromBottom (134));
    inputMeter.setBounds (in.reduced (46, 12));

    auto out = juce::Rectangle<int> (getWidth() - 166, 60, 150, 432).reduced (14, 0).withTrimmedTop (38).withTrimmedBottom (14);
    outputChoice.setBounds (out.removeFromTop (28));
    out.removeFromTop (8);
    mute.setBounds (out.removeFromTop (28));
    outputLevel.setBounds (out.removeFromBottom (134));
    outputMeter.setBounds (out.reduced (46, 12));

    tunerPedal.setBounds (190, 60, 330, 432);
    gatePedal.setBounds (544, 60, 226, 432);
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

    const auto toggle = [] (juce::Button& b) { b.setToggleState (! b.getToggleState(), juce::sendNotification); return true; };

    switch (juce::CharacterFunctions::toLowerCase (key.getTextCharacter()))
    {
        case 't': return toggle (tunerPedal.footswitch);
        case 'g': return toggle (gatePedal.footswitch);
        case 'm': return toggle (mute);
        case 'r': toggleRecording(); return true;
        default:  return false;
    }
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
    gatePedal.setOpen (engine.gateOpen);
    inputMeter.update (engine.takeInputPeak());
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

    updateRecording();
    updateNotice();
}

void MainComponent::audioDeviceAboutToStart (juce::AudioIODevice* device)
{
    recordingBlock.assign (static_cast<size_t> (juce::jmax (8192, device->getCurrentBufferSizeSamples())), 0.0f);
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

    const auto canRecord = index >= 0 && static_cast<size_t> (numSamples) <= recordingBlock.size();
    engine.process (index >= 0 ? in[index] : nullptr, numOut > 0 ? out[0] : nullptr, numOut > 1 ? out[1] : nullptr, numSamples,
                    canRecord ? recordingBlock.data() : nullptr);
    if (canRecord)
        recorder.write (recordingBlock.data(), in[index], numSamples);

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
    else if (engine.muted)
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

    if (devices != nullptr && devices->getCurrentAudioDevice() != nullptr)
        if (const auto xml = devices->createStateXml())
            settings.setValue ("soundcard", xml.get());

    settings.saveIfNeeded();
}
