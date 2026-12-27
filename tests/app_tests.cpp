#include "app/MainComponent.h"

#include <juce_cryptography/juce_cryptography.h>

#include <cstdio>

/** Runs the real window against simulated soundcards: first-run choices, output routing and recovery. */
namespace
{
int failures = 0;
juce::File snapshotFile; // optional, shows the window with a warning up

void check (bool ok, const char* what)
{
    std::printf ("%s %s\n", ok ? "ok  " : "FAIL", what);
    failures += ok ? 0 : 1;
}

struct FakeDevice;
FakeDevice* openDevice = nullptr;
int timesOpened = 0;
int driverSize = 512; // set in the driver's own settings

struct FakeDevice final : juce::AudioIODevice
{
    FakeDevice (const juce::String& out, const juce::String& in, const juce::String& type, int outs, bool shouldFail)
        : AudioIODevice (out, type), inputName (in), numOutputs (outs), fails (shouldFail) {}
    ~FakeDevice() override { close(); }

    juce::StringArray getOutputChannelNames() override
    {
        juce::StringArray names;
        for (int i = 0; i < numOutputs; ++i)
            names.add ("Out " + juce::String (i + 1));
        return names;
    }
    juce::StringArray getInputChannelNames() override      { return { "In 1", "In 2" }; }
    juce::Array<double> getAvailableSampleRates() override { return { 48000.0 }; }
    juce::Array<int> getAvailableBufferSizes() override    { return { 64, 128, 256, 512 }; }
    int getDefaultBufferSize() override                    { return seenSize; }
    bool hasControlPanel() const override                  { return getTypeName() == "ASIO"; }
    bool showControlPanel() override
    {
        driverSize = 128;
        resetWanted = true;
        return panelBlocks;
    }

    /** What JUCE does half a second after a driver asks for a reset. */
    void resetIfWanted()
    {
        if (! std::exchange (resetWanted, false))
            return;
        auto* c = callback;
        const auto size = buffer;
        const auto in = inputs, out = outputs;
        close();
        open (in, out, 48000.0, size);
        start (c);
    }

    juce::String open (const juce::BigInteger& in, const juce::BigInteger& out, double, int size) override
    {
        if (fails)
            return "the driver is busy";
        inputs = in;
        outputs = out;
        inputs.setRange (2, 32, false);
        outputs.setRange (numOutputs, 32, false);
        buffer = size;
        // As in the log from a real UR22C: until it's let go of completely, the driver goes on reporting the
        // old size and asking for resets.
        resetWanted = getTypeName() == "ASIO" && (size != seenSize || seenSize != driverSize || alwaysResets);
        opened = true;
        openDevice = this;
        ++timesOpened;
        return {};
    }
    void close() override
    {
        stop();
        opened = false;
        if (openDevice == this)
            openDevice = nullptr;
    }
    bool isOpen() override { return opened; }
    void start (juce::AudioIODeviceCallback* c) override
    {
        callback = c;
        if (callback != nullptr)
            callback->audioDeviceAboutToStart (this);
    }
    void stop() override
    {
        if (auto* c = std::exchange (callback, nullptr))
            c->audioDeviceStopped();
    }
    bool isPlaying() override                            { return callback != nullptr; }
    juce::String getLastError() override                 { return {}; }
    int getCurrentBufferSizeSamples() override           { return buffer; }
    double getCurrentSampleRate() override               { return 48000.0; }
    int getCurrentBitDepth() override                    { return 24; }
    juce::BigInteger getActiveOutputChannels() const override { return outputs; }
    juce::BigInteger getActiveInputChannels() const override  { return inputs; }
    int getOutputLatencyInSamples() override             { return buffer; }
    int getInputLatencyInSamples() override              { return buffer; }

    /** Plays the guitar into input 2 for one window refresh. Returns the loudest output sample. */
    float run (bool frozen = false)
    {
        std::vector<float> quiet (static_cast<size_t> (buffer)), guitar (quiet.size()), left (quiet.size()), right (quiet.size());
        const float* in[] = { quiet.data(), guitar.data() };
        float* out[] = { left.data(), right.data() };
        float peak = 0.0f;
        for (int done = 0; done < 1600; done += buffer)
        {
            for (auto& x : guitar)
                x = frozen ? 0.1f : level * static_cast<float> (std::sin (0.0144 * t++));
            callback->audioDeviceIOCallbackWithContext (in, inputs.countNumberOfSetBits(), out, outputs.countNumberOfSetBits(), buffer, {});
            for (auto y : left)
                peak = juce::jmax (peak, std::abs (y));
        }
        return peak;
    }

    juce::String inputName;
    int numOutputs, buffer = 0;
    bool fails, opened = false, resetWanted = false;
    static inline bool alwaysResets = false, panelBlocks = false;
    const int seenSize = getTypeName() == "ASIO" ? driverSize : 512;
    double t = 0.0;
    float level = 0.2f;
    juce::BigInteger inputs, outputs;
    juce::AudioIODeviceCallback* callback = nullptr;
};

struct FakeType final : juce::AudioIODeviceType
{
    FakeType (const juce::String& name, juce::StringArray in, juce::StringArray out, bool separateEnds, bool shouldFail)
        : AudioIODeviceType (name), ins (in), outs (out), separate (separateEnds), fails (shouldFail) {}

    void scanForDevices() override {}
    juce::StringArray getDeviceNames (bool wantInputs) const override { return wantInputs ? ins : outs; }
    int getDefaultDeviceIndex (bool) const override { return 0; }
    int getIndexOfDevice (juce::AudioIODevice* d, bool asInput) const override
    {
        return d == nullptr ? -1 : (asInput ? ins : outs).indexOf (asInput ? static_cast<FakeDevice*> (d)->inputName : d->getName());
    }
    bool hasSeparateInputsAndOutputs() const override { return separate; }
    juce::AudioIODevice* createDevice (const juce::String& out, const juce::String& in) override
    {
        return new FakeDevice (out.isNotEmpty() ? out : in, in, getTypeName(), separate ? 2 : 4, fails);
    }

    juce::StringArray ins, outs;
    bool separate, fails;
};

struct Machine
{
    bool hasDriver = true, driverFails = false;
};

struct FakeManager final : juce::AudioDeviceManager
{
    explicit FakeManager (Machine m) : machine (m) {}
    void createAudioDeviceTypes (juce::OwnedArray<juce::AudioIODeviceType>& list) override
    {
        list.add (new FakeType ("Windows Audio", { "Line (Steinberg UR22C)", "Microphone (Laptop)" },
                                { "Speakers (Laptop)", "Line (Steinberg UR22C)" }, true, false));
        const juce::StringArray drivers = machine.hasDriver ? juce::StringArray { "Generic Low Latency ASIO Driver", "Yamaha Steinberg USB ASIO", "ZZ ASIO" }
                                                            : juce::StringArray { "ASIO4ALL v2" };
        list.add (new FakeType ("ASIO", drivers, drivers, false, machine.driverFails));
    }
    Machine machine;
};

struct Session
{
    explicit Session (Machine m = {}) : window (settings, std::make_unique<FakeManager> (m), recordings) {}
    ~Session() { recordings.deleteRecursively(); }

    /** Clean guitar, so that levels are easy to check. */
    void bypassEverything()
    {
        for (auto* p : window.engine.switches)
            *p = false;
    }

    float run (double seconds, bool frozen = false)
    {
        float peak = 0.0f;
        for (int i = 0; i < juce::roundToInt (seconds * 30.0); ++i)
        {
            peak = openDevice != nullptr ? openDevice->run (frozen) : 0.0f;
            if (i % 30 == 29 && openDevice != nullptr)
                openDevice->resetIfWanted();
            window.refresh();
        }
        return peak;
    }

    juce::TemporaryFile file;
    juce::PropertiesFile settings { file.getFile(), {} };
    juce::File recordings = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("rack-recordings", "");
    MainComponent window;
};

void testSteinbergDriver()
{
    Session s;
    check (openDevice != nullptr && openDevice->getName() == "Yamaha Steinberg USB ASIO", "first run opens the Steinberg driver");
    if (openDevice == nullptr)
        return;
    check (openDevice->buffer == 512, "with the buffer size set in the driver");
    check (s.window.inputChoice.getText() == "Input 2", "on the Hi-Z input");
    check (! s.window.mute.getToggleState(), "not muted");
    check (s.run (0.5) > 0.03f, "the guitar is audible");
    check (s.window.noticeAction.getButtonText() == "Driver settings", "a large buffer is pointed out");
    s.window.noticeAction.onClick();
    s.run (5.0);
    check (openDevice != nullptr && openDevice->buffer == 128, "a size chosen in the driver's settings is picked up");
    check (s.window.notice.getText().isEmpty(), "with nothing left to warn about");
    const auto before = timesOpened;
    s.run (10.0);
    check (timesOpened == before, "and stays stable");

    s.window.outputChoice.setSelectedId (2, juce::sendNotificationSync);
    check (openDevice->outputs[2] && openDevice->outputs[3] && ! openDevice->outputs[0], "outputs 3-4 can be chosen");
    check (s.window.outputChoice.getText() == "Outputs 3-4", "and are shown as chosen");
    check (s.run (0.5) > 0.03f, "and play the guitar");
    driverSize = 512;
}

void testBlockingDriverPanel()
{
    FakeDevice::panelBlocks = true;
    Session s;
    s.run (0.1);
    s.window.noticeAction.onClick();
    s.run (3.0);
    check (openDevice != nullptr && openDevice->buffer == 128, "a new size is picked up from a panel that blocks too");
    FakeDevice::panelBlocks = false;
    driverSize = 512;
}

void testNoDriver()
{
    Session s ({ false, false });
    check (openDevice != nullptr && openDevice->getTypeName() == "Windows Audio", "without a driver, Windows audio opens");
    if (openDevice == nullptr)
        return;
    check (s.window.outputChoice.getText() == "Line (Steinberg UR22C)", "playing through the soundcard the guitar is in");
    s.window.inputChoice.setSelectedId (2, juce::sendNotificationSync);
    check (s.run (0.5) < 0.0001f && s.window.notice.getText().contains ("muted"), "starts muted and says so");
    s.window.noticeAction.onClick();
    check (s.run (0.5) > 0.03f, "the Unmute button works");
    check (s.window.notice.getText().contains ("Install"), "suggests installing the driver");
    s.window.outputChoice.setSelectedId (1, juce::sendNotificationSync);
    check (openDevice->getName() == "Speakers (Laptop)", "another output device can be chosen");
}

void testFailingDriver()
{
    Session s ({ true, true });
    check (openDevice != nullptr && openDevice->getTypeName() == "Windows Audio", "a failing driver falls back to Windows audio");
    s.run (0.1);
    s.window.noticeAction.onClick(); // unmute
    s.run (0.1);
    check (s.window.notice.getText().contains ("the driver is busy"), "and the reason is shown");
}

void testSwitchingFromWindowsAudio()
{
    // As left behind by version 0.1.0: Windows audio saved, with the driver installed.
    juce::TemporaryFile file;
    juce::PropertiesFile settings (file.getFile(), {});
    settings.setValue ("soundcard", "<DEVICESETUP deviceType=\"Windows Audio\" audioOutputDeviceName=\"Speakers (Laptop)\""
                                    " audioInputDeviceName=\"Line (Steinberg UR22C)\"/>");
    MainComponent window (settings, std::make_unique<FakeManager> (Machine {}));
    window.mute.setToggleState (false, juce::sendNotificationSync);
    window.refresh();
    if (snapshotFile != juce::File())
        if (juce::FileOutputStream stream (snapshotFile); stream.openedOk())
            juce::PNGImageFormat().writeImageToStream (window.createComponentSnapshot (window.getLocalBounds()), stream);
    check (window.noticeAction.getButtonText() == "Use faster driver", "offers the driver to someone on Windows audio");
    window.noticeAction.onClick();
    check (openDevice != nullptr && openDevice->getName() == "Yamaha Steinberg USB ASIO", "and switches to it");
    check (window.inputChoice.getText() == "Input 2", "on the Hi-Z input");
}

void testUpgradeFromMutedDriver()
{
    // Version 0.1.0 could end up on the right driver, but muted and with the driver's own large buffer.
    juce::TemporaryFile file;
    juce::PropertiesFile settings (file.getFile(), {});
    settings.setValue ("muted", true);
    settings.setValue ("input", 1);
    settings.setValue ("soundcard", "<DEVICESETUP deviceType=\"ASIO\" audioOutputDeviceName=\"Yamaha Steinberg USB ASIO\""
                                    " audioInputDeviceName=\"Yamaha Steinberg USB ASIO\" audioDeviceBufferSize=\"512\"/>");
    MainComponent window (settings, std::make_unique<FakeManager> (Machine {}));
    window.refresh();
    check (window.noticeAction.getButtonText() == "Unmute", "a saved mute is pointed out on the ASIO driver too");
    window.noticeAction.onClick();
    window.refresh();
    check (window.noticeAction.getButtonText() == "Driver settings", "a large buffer is pointed out");
}

/** The freeze seen in 0.1.1: asking for 128 from the app when the driver is set to 512. */
void testFussyDriver()
{
    Session s;
    auto setup = s.window.soundcards()->getAudioDeviceSetup();
    setup.bufferSize = 128;
    s.window.soundcards()->setAudioDeviceSetup (setup, true);
    check (openDevice != nullptr && openDevice->buffer == 128, "128 can still be forced in Audio settings");
    auto before = timesOpened;
    s.run (20.0);
    check (timesOpened - before <= 4, "a driver that rejects it isn't restarted for ever");
    check (openDevice != nullptr && openDevice->buffer == 512, "the driver's own size is restored");
    check (s.run (0.5) > 0.03f, "and the guitar is audible");

    FakeDevice::alwaysResets = true;
    s.window.soundcards()->closeAudioDevice();
    s.window.soundcards()->restartLastAudioDevice();
    s.run (25.0);
    check (openDevice == nullptr && s.window.noticeAction.getButtonText() == "Try again", "a driver that never settles is stopped, with a message");
    FakeDevice::alwaysResets = false;
    s.window.noticeAction.onClick();
    check (s.run (1.0) > 0.03f, "Try again works");
}

void testUpgradeFromSaved128()
{
    juce::TemporaryFile file;
    juce::PropertiesFile settings (file.getFile(), {});
    settings.setValue ("soundcard", "<DEVICESETUP deviceType=\"ASIO\" audioOutputDeviceName=\"Yamaha Steinberg USB ASIO\""
                                    " audioInputDeviceName=\"Yamaha Steinberg USB ASIO\" audioDeviceBufferSize=\"128\"/>");
    MainComponent window (settings, std::make_unique<FakeManager> (Machine {}));
    check (openDevice != nullptr && openDevice->buffer == 512, "a saved size the driver isn't set to is ignored");
}

float loudest (const juce::File& file, double& seconds, int& channels)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    const std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr)
        return -1.0f;
    juce::AudioBuffer<float> audio (static_cast<int> (reader->numChannels), static_cast<int> (reader->lengthInSamples));
    channels = audio.getNumChannels();
    reader->read (&audio, 0, audio.getNumSamples(), 0, true, true);
    seconds = static_cast<double> (reader->lengthInSamples) / reader->sampleRate;
    return audio.getMagnitude (0, audio.getNumSamples());
}

void testRecording()
{
    Session s;
    s.bypassEverything();
    s.run (0.5);
    s.window.mute.setToggleState (true, juce::sendNotificationSync);
    s.window.engine.inputTrimDb = 6.0f;
    s.run (0.5);
    s.window.record.onClick();
    check (s.window.recorder.isRecording(), "recording starts");
    for (int i = 0; i < 20; ++i)
    {
        s.run (0.1);
        juce::Thread::sleep (5); // the simulated soundcard runs faster than real time
    }
    double secondsSoFar = 0.0;
    int channelsSoFar = 0;
    for (int i = 0; i < 100 && secondsSoFar < 1.0; ++i)
    {
        juce::Thread::sleep (20);
        loudest (s.window.recorder.file(), secondsSoFar, channelsSoFar);
    }
    check (secondsSoFar >= 1.0, "the file can already be opened while it's being recorded, as after a crash");
    s.window.record.onClick();

    const auto wet = s.window.recorder.file();
    double wetSeconds = 0.0, drySeconds = 0.0;
    int wetChannels = 0, dryChannels = 0;
    const auto wetPeak = loudest (wet, wetSeconds, wetChannels);
    const auto dryPeak = loudest (wet.getSiblingFile (wet.getFileNameWithoutExtension() + " dry.wav"), drySeconds, dryChannels);
    check (! s.window.recorder.lostAudio(), "nothing is dropped");
    check (juce::exactlyEqual (wetSeconds, s.window.recorder.seconds()) && wetSeconds > 2.0 && juce::exactlyEqual (wetSeconds, drySeconds), "both files are the right length");
    check (std::abs (wetPeak - 0.4f) < 0.01f, "the main file has the processed sound, whatever the mute and output level");
    check (wetChannels == 2 && dryChannels == 1, "the main file is stereo, the dry one mono");
    check (std::abs (dryPeak - 0.2f) < 0.001f, "the dry file has the guitar alone");
    check (! s.window.recorder.diskFailed(), "the disk is fine");

    // What a full disk leaves behind: less sound than the header says.
    const auto cut = wet.getSiblingFile ("cut.wav");
    juce::MemoryBlock whole;
    wet.loadFileAsData (whole);
    whole.setSize (104 + 6 * 48000 + 5); // a second, and a bit of a sample
    cut.replaceWithData (whole.getData(), whole.getSize());
    Recorder::fitLength (cut);
    double cutSeconds = 0.0;
    int cutChannels = 0;
    loudest (cut, cutSeconds, cutChannels);
    check (juce::exactlyEqual (cutSeconds, 1.0) && cutChannels == 2, "a recording that was cut off by a full disk still opens");
}

void snapshot (MainComponent& window, const juce::String& suffix)
{
    if (snapshotFile == juce::File())
        return;
    const auto file = snapshotFile.getSiblingFile (snapshotFile.getFileNameWithoutExtension() + suffix + ".png");
    file.deleteFile();
    juce::FileOutputStream stream (file);
    juce::PNGImageFormat().writeImageToStream (window.createComponentSnapshot (window.getLocalBounds()), stream);
}

void testSettingsAreKept()
{
    juce::TemporaryFile file;
    juce::PropertiesFile settings (file.getFile(), {});
    {
        MainComponent window (settings, nullptr);
        window.engine.fuzzTone = 8.5f;
        window.engine.octaveOn = true;
        window.engine.cabinetOn = false;
    }
    MainComponent window (settings, nullptr);
    check (std::abs (window.engine.fuzzTone.load() - 8.5f) < 0.01f && window.engine.octaveOn.load() && ! window.engine.cabinetOn.load(),
           "knobs and pedals are remembered");
    {
        juce::TemporaryFile damagedFile;
        juce::PropertiesFile damaged (damagedFile.getFile(), {});
        damaged.setValue ("outputLevel", "nan");
        MainComponent other (damaged, nullptr);
        check (juce::exactlyEqual (other.engine.outputDb.load(), other.engine.outputDb.defaultValue), "a damaged setting falls back to the usual one");
    }
    check (window.keyPressed (juce::KeyPress ('3', {}, '3')) && ! window.engine.octaveOn.load(), "number keys work the pedals");

    // The freeze's second footswitch, by key.
    std::vector<float> in (48000), left (in), right (in);
    for (size_t i = 0; i < in.size(); ++i)
        in[i] = 0.2f * std::sin (0.03f * static_cast<float> (i));
    const auto play = [&] { window.engine.process (in.data(), left.data(), right.data(), static_cast<int> (in.size())); window.refresh(); };
    window.prepare (48000.0);
    play();
    const auto add = [&] { return window.keyPressed (juce::KeyPress ('a', {}, 'a')); };
    check (add() && window.engine.freezeOn.load(), "Add starts a freeze when there is none");
    play();
    add();
    play();
    check (window.engine.freezeLayers.load() == 2, "and layers onto it after that");
    window.keyPressed (juce::KeyPress ('s', {}, 's'));
    play();
    check (window.engine.superLayers.load() == 1, "S triggers the super freeze");
    snapshot (window, "-freeze");
    window.keyPressed (juce::KeyPress ('c', {}, 'c'));
    play();
    check (window.engine.superLayers.load() == 0, "C clears it");
}

void testSteam()
{
    juce::TemporaryFile file;
    juce::PropertiesFile settings (file.getFile(), {});
    MainComponent window (settings, nullptr);
    window.prepare (48000.0);
    std::vector<float> in (1600), left (in), right (in); // a frame's worth
    const auto play = [&] (float seconds, float volume)
    {
        for (int frame = 0; frame < juce::roundToInt (30.0f * seconds); ++frame)
        {
            for (size_t i = 0; i < in.size(); ++i)
                in[i] = volume * std::sin (0.0125f * static_cast<float> (i));
            window.engine.process (in.data(), left.data(), right.data(), static_cast<int> (in.size()));
            window.refresh();
        }
    };

    window.engine.fuzzOn = false;
    play (4.0f, 0.004f);
    check (window.steam.count() == 0, "a quiet guitar leaves the valves cool");
    play (8.0f, 0.3f);
    check (window.steam.count() > 0, "playing hard makes them steam");
    snapshot (window, "-steam");
    check (window.steam.count() < 100, "but not without limit");
    play (15.0f, 0.0f);
    check (window.steam.count() == 0, "and they cool down again");
    window.engine.ampOn = false;
    play (8.0f, 0.3f);
    check (window.steam.count() == 0, "an amp that's off doesn't steam");
}

void testRearranging()
{
    using Unit = rack::Engine::Unit;
    juce::TemporaryFile file;
    juce::PropertiesFile settings (file.getFile(), {});
    {
        MainComponent window (settings, nullptr);
        auto& reverb = window.pedal (Unit::reverb);
        auto& fuzz = window.pedal (Unit::fuzz);

        // Drag the reverb by its body to just left of the fuzz, with real mouse events.
        const auto source = juce::Desktop::getInstance().getMainMouseSource();
        const juce::Point<float> grab (6.0f, 200.0f);
        const auto event = [&] (juce::Point<float> position)
        {
            const auto now = juce::Time::getCurrentTime();
            return juce::MouseEvent (source, position, juce::ModifierKeys::leftButtonModifier, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                     &reverb, &reverb, now, grab, now, 1, true);
        };
        const auto target = fuzz.getPosition().translated (-reverb.getWidth() / 2 - 20, 0);
        reverb.mouseDown (event (grab));
        reverb.mouseDrag (event (grab + (target - reverb.getPosition()).toFloat()));
        check (reverb.getPosition() == target, "a dragged pedal follows the mouse");
        check (window.engine.board() == rack::Engine::usualBoard(), "the sound waits until it's dropped");
        snapshot (window, "-drag");
        reverb.mouseUp (event (grab));
        const rack::Engine::Items expected { Unit::gate, Unit::sustain, Unit::octave, Unit::overdrive, Unit::reverb, Unit::fuzz,
                                             Unit::amp, Unit::modulation, Unit::superFreeze, Unit::freeze, Unit::delay };
        check (window.engine.board() == expected, "dropping it puts it before the fuzz");

        reverb.mouseDown (event (grab));
        reverb.mouseUp (event (grab));
        check (window.engine.board() == expected, "a click doesn't move it");

        // The amp goes anywhere too.
        auto& amp = window.boardUnit (Unit::amp);
        const auto dropAmp = [&] (juce::Point<int> centre) { amp.onDrag (centre - juce::Point<int> (amp.getWidth() / 2, amp.getHeight() / 2)); amp.onDrop(); window.resized(); };
        dropAmp ({ 220, 300 });
        check (window.engine.board().front() == Unit::amp, "the amp can go first");
        dropAmp ({ 1380, 700 });
        check (window.engine.board().back() == Unit::amp && amp.getY() == window.pedal (Unit::delay).getY(), "or last, in the lower row");
        dropAmp ({ window.pedal (Unit::freeze).getBounds().getCentreX() + 10, 700 });
        const auto order = window.engine.board();
        check (std::find (order.begin(), order.end(), Unit::amp) - std::find (order.begin(), order.end(), Unit::freeze) == 1, "or between two pedals");
        window.resized();
        snapshot (window, "-amp-below");
        dropAmp ({ 1380, 700 });

        // All of them in one row.
        for (auto unit : { Unit::modulation, Unit::superFreeze, Unit::freeze, Unit::delay })
        {
            window.pedal (unit).onDrag ({ 1300, 160 });
            window.pedal (unit).onDrop();
        }
        check (window.engine.board().back() == Unit::amp, "every pedal can go before the amp");
        window.resized();
        snapshot (window, "-full-row");
    }
    MainComponent window (settings, nullptr);
    check (window.engine.board().back() == Unit::amp, "the order is remembered");
    check (window.boardUnit (Unit::amp).getY() > window.pedal (Unit::fuzz).getY(), "and so are the rows");
    check (window.pedal (Unit::reverb).getX() < window.pedal (Unit::fuzz).getX() && window.pedal (Unit::reverb).getY() == window.pedal (Unit::fuzz).getY(),
           "and shown");
}

void testBuildingABoard()
{
    using Unit = rack::Engine::Unit;
    using Units = rack::Engine::Items;
    juce::TemporaryFile file;
    juce::PropertiesFile settings (file.getFile(), {});
    {
        MainComponent window (settings, nullptr);
        auto& engine = window.engine;
        engine.fuzzTone = 8.0f;
        window.presets.save ("Mine");
        check (window.shelfItem (Unit::fuzz).getButtonText() == "Fuzz 2" && ! window.shelfItem (Unit::amp).isVisible(), "the shelf has a second of each pedal, but not of the amp");
        window.pedal (Unit::fuzz).remove.onClick();
        check (! engine.isOnBoard (Unit::fuzz) && ! window.pedal (Unit::fuzz).isVisible() && window.shelfItem (Unit::fuzz).getButtonText() == "Fuzz", "the cross puts a pedal on the shelf");
        check (window.presets.isEdited(), "which counts as a change to the preset");
        const auto wasOn = engine.fuzzOn.load();
        window.keyPressed (juce::KeyPress ('5', {}, '5'));
        check (engine.fuzzOn.load() == wasOn, "its key does nothing there");
        engine.fuzzOn = false;
        window.pedal (Unit::fuzz).sync();
        window.shelfItem (Unit::fuzz).onClick();
        check (engine.board() == rack::Engine::usualBoard() && engine.fuzzOn.load() && juce::exactlyEqual (engine.fuzzTone.load(), 8.0f),
               "a click puts it back in its place, on, with its knobs as they were");

        // Drag one down to the shelf.
        auto& delay = window.pedal (Unit::delay);
        delay.onDrag ({ delay.getX(), 700 });
        snapshot (window, "-to-shelf");
        check (engine.isOnBoard (Unit::delay), "nothing happens until it's dropped");
        delay.onDrop();
        check (! engine.isOnBoard (Unit::delay), "a pedal can be dragged to the shelf");

        window.presets.load (Presets::emptyBoardName);
        window.resized();
        check (engine.board() == Units { Unit::amp }, "the empty board has just the amp");
    }
    {
        MainComponent window (settings, nullptr);
        auto& engine = window.engine;
        check (engine.board() == Units { Unit::amp }, "an empty board stays empty after a restart");
        snapshot (window, "-empty");

        // Onto the board from the shelf, with real mouse events.
        juce::Component& item = window.shelfItem (Unit::reverb);
        const auto source = juce::Desktop::getInstance().getMainMouseSource();
        const juce::Point<float> grab (10.0f, 10.0f);
        const auto event = [&] (juce::Point<float> position, bool moved)
        {
            const auto now = juce::Time::getCurrentTime();
            return juce::MouseEvent (source, position, juce::ModifierKeys::leftButtonModifier, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &item, &item, now, grab, now, 1, moved);
        };
        const auto target = juce::Point<int> (500, 280) - item.getPosition();
        item.mouseDown (event (grab, false));
        item.mouseDrag (event (target.toFloat(), true));
        check (window.pedal (Unit::reverb).isVisible() && window.pedal (Unit::reverb).getBounds().contains (500, 280), "a pedal from the shelf follows the mouse");
        item.mouseUp (event (target.toFloat(), true));
        check (engine.board() == Units { Unit::reverb, Unit::amp } && engine.reverbOn.load(), "and lands where it's dropped, switched on");
        item.mouseDown (event (grab, false));
        item.mouseDrag (event (target.toFloat(), true));
        item.mouseDrag (event (grab.translated (20.0f, 5.0f), true));
        item.mouseUp (event (grab.translated (20.0f, 5.0f), true));
        check (engine.board() == Units { Unit::reverb, Unit::amp }, "dropping a second one back on the shelf leaves it there");
        window.pedal (Unit::reverb).remove.onClick();

        for (auto unit : { Unit::fuzz, Unit::freeze, Unit::octave })
            window.shelfItem (unit).onClick();
        check (engine.board() == Units { Unit::octave, Unit::fuzz, Unit::amp, Unit::freeze }, "clicked pedals go in their usual order");
        check (! engine.freezeOn.load(), "a freeze doesn't grab the sound when it's added");
        engine.freezeOn = true;
        window.pedal (Unit::freeze).sync();
        window.pedal (Unit::freeze).remove.onClick();
        check (! engine.freezeOn.load(), "and lets go when it's taken off");
        window.keyPressed (juce::KeyPress ('6', {}, '6'));
        window.boardUnit (Unit::amp).remove.onClick();
        check (engine.board() == Units { Unit::octave, Unit::fuzz } && window.shelfItem (Unit::amp).isVisible(), "even the amp can go on the shelf");
        window.shelfItem (Unit::amp).onClick();
        check (engine.board() == Units { Unit::octave, Unit::fuzz, Unit::amp } && engine.ampOn.load(), "and comes back after the fuzz, switched on");
        window.resized();
        snapshot (window, "-small");
        check (window.savePreset ("Small").isEmpty(), "a board can be saved");
        window.presets.load ("Mine");
        check (engine.board().size() == rack::Engine::numUnits, "a preset brings its whole board");
        window.presets.load ("Small");
        check (engine.board() == Units { Unit::octave, Unit::fuzz, Unit::amp }, "or its small one");
    }
}

/** Picks a preset from the list. Returns false if it isn't there. */
bool choose (MainComponent& w, const juce::String& name)
{
    for (int i = 0; i < w.presetChoice.getNumItems(); ++i)
        if (w.presetChoice.getItemText (i) == name)
        {
            w.presetChoice.setSelectedId (w.presetChoice.getItemId (i), juce::sendNotificationSync);
            return true;
        }
    return false;
}

/** Plays the part of a MIDI controller. The time moves on by itself, faster than that of the window. */
struct Controller
{
    explicit Controller (MainComponent& w) : window (w) {}

    void send (const juce::MidiMessage& m, double wait = 10.0) { window.midiArrived ("Pedalboard", m, now += wait); }
    void cc (int number, int value, double wait = 10.0)       { send (juce::MidiMessage::controllerEvent (1, number, value), wait); }
    void stomp (int number)
    {
        cc (number, 127);
        cc (number, 0);
    }
    void sweep (int number, int from, int to)
    {
        for (int v = from; v != to; v += from < to ? 1 : -1)
            cc (number, v);
        cc (number, to);
    }

    MainComponent& window;
    double now = 1000.0;
};

void testTwoOfAKind()
{
    using Unit = rack::Engine::Unit;
    using Units = rack::Engine::Items;
    const rack::Engine::Item fuzz2 { Unit::fuzz, 1 }, freeze2 { Unit::freeze, 1 }, super2 { Unit::superFreeze, 1 };
    const auto press = [] (MainComponent& w, char key) { w.keyPressed (juce::KeyPress (key, {}, static_cast<juce::juce_wchar> (key))); };
    juce::TemporaryFile file;
    juce::PropertiesFile settings (file.getFile(), {});
    {
        MainComponent window (settings, nullptr);
        auto& engine = window.engine;
        choose (window, "Doom"); // gate, octave, fuzz, amp, reverb
        window.resized();
        window.midi.assign ({ "Pedalboard", MidiSource::Type::controller, 1, 20 }, "fuzzOn", MidiStyle::momentary);
        window.shelfItem (Unit::fuzz).onClick();
        check (engine.board() == Units { Unit::gate, Unit::octave, Unit::fuzz, fuzz2, Unit::amp, Unit::reverb } && engine.second.fuzzOn.load(), "a click puts a second fuzz after the first, switched on");
        check (window.pedal (fuzz2).isVisible() && window.pedal (fuzz2).getName() == "Fuzz 2" && ! window.shelfItem (Unit::fuzz).isVisible(), "and then there are no more of them");
        check (window.presets.isEdited(), "which counts as a change to the preset");
        window.pedal (fuzz2).knobs[1]->slider.setValue (9.0, juce::sendNotificationSync);
        check (juce::exactlyEqual (engine.second.fuzzTone.load(), 9.0f) && juce::exactlyEqual (engine.fuzzTone.load(), 4.0f), "its knobs are its own");
        window.resized();
        snapshot (window, "-two-fuzzes");

        // The keys and an existing MIDI mapping stay with the first.
        press (window, '5');
        check (! engine.fuzzOn.load() && engine.second.fuzzOn.load(), "the key works the first one");
        Controller controller (window);
        controller.stomp (20);
        check (engine.fuzzOn.load() && engine.second.fuzzOn.load(), "and so does a button that was mapped before");
        window.setMapping (true);
        window.midiMapper.tileFor ("fuzzOn2")->onClick();
        controller.stomp (24);
        window.setMapping (false);
        controller.stomp (24);
        check (engine.fuzzOn.load() && ! engine.second.fuzzOn.load(), "the second has a MIDI name of its own");

        // Drag the second in front of the first.
        auto& second = window.pedal (fuzz2);
        second.onDrag ({ window.pedal (Unit::octave).getX() - second.getWidth() / 2 - 20, second.getY() });
        second.onDrop();
        check (engine.board() == Units { Unit::gate, fuzz2, Unit::octave, Unit::fuzz, Unit::amp, Unit::reverb }, "either can go anywhere");
        check (window.savePreset ("Two fuzzes").isEmpty() && ! window.presets.isEdited(), "two of a kind can be saved");

        window.pedal (Unit::fuzz).remove.onClick();
        check (window.shelfItem (Unit::fuzz).getButtonText() == "Fuzz" && engine.isOnBoard (fuzz2), "taking the first off leaves the second");
        press (window, '5');
        check (engine.second.fuzzOn.load(), "which the key works now");

        choose (window, "Drone");
        check (! engine.isOnBoard (fuzz2) && juce::exactlyEqual (engine.second.fuzzTone.load(), 4.0f), "a preset without a second fuzz puts it away");
        choose (window, "Two fuzzes");
        check (engine.board() == Units { Unit::gate, fuzz2, Unit::octave, Unit::fuzz, Unit::amp, Unit::reverb } && juce::exactlyEqual (engine.second.fuzzTone.load(), 9.0f)
                   && ! engine.second.fuzzOn.load(), "and yours brings it back as it was");
    }
    {
        MainComponent window (settings, nullptr);
        auto& engine = window.engine;
        check (engine.isOnBoard (fuzz2) && juce::exactlyEqual (engine.second.fuzzTone.load(), 9.0f) && ! window.presets.isEdited(), "it's still there after a restart");
        Controller controller (window);
        const auto wasOn = engine.second.fuzzOn.load();
        controller.stomp (24);
        check (engine.second.fuzzOn.load() != wasOn, "and so is its mapping");

        // From the shelf by mouse, which leaves the first where it is.
        juce::Component& item = window.shelfItem (Unit::reverb);
        const auto source = juce::Desktop::getInstance().getMainMouseSource();
        const juce::Point<float> grab (10.0f, 10.0f);
        const auto event = [&] (juce::Point<float> position, bool moved)
        {
            const auto now = juce::Time::getCurrentTime();
            return juce::MouseEvent (source, position, juce::ModifierKeys::leftButtonModifier, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &item, &item, now, grab, now, 1, moved);
        };
        const auto target = (juce::Point<int> (220, 280) - item.getPosition()).toFloat();
        item.mouseDown (event (grab, false));
        item.mouseDrag (event (target, true));
        item.mouseDrag (event (target.translated (1.0f, 0.0f), true));
        item.mouseUp (event (target, true));
        check (engine.board().front() == rack::Engine::Item { Unit::reverb, 1 } && engine.board().back() == Unit::reverb && engine.board().size() == 7, "a second one can be dragged from the shelf");

        // Two freezes and two super freezes
        std::vector<float> in (24000), left (in), right (in);
        for (size_t i = 0; i < in.size(); ++i)
            in[i] = 0.2f * std::sin (0.03f * static_cast<float> (i));
        window.prepare (48000.0);
        const auto play = [&] { engine.process (in.data(), left.data(), right.data(), static_cast<int> (in.size())); window.refresh(); };
        for (auto unit : { Unit::freeze, Unit::freeze, Unit::superFreeze, Unit::superFreeze })
            window.shelfItem (unit).onClick();
        play();
        press (window, 'a');
        press (window, 's');
        play();
        check (engine.freezeLayers.load() == 1 && engine.second.freezeLayers.load() == 0 && engine.superLayers.load() == 1 && engine.second.superLayers.load() == 0, "A and S work the first ones");
        window.pedal (freeze2).stomp (0).onClick();
        play();
        window.pedal (freeze2).stomp (0).onClick();
        for (int i = 0; i < 3; ++i)
        {
            window.pedal (super2).stomp (0).onClick();
            play();
        }
        check (engine.freezeLayers.load() == 1 && engine.second.freezeLayers.load() == 2 && engine.superLayers.load() == 1 && engine.second.superLayers.load() == 3, "the second ones hold layers of their own");
        window.resized();
        snapshot (window, "-two-freezes");
        window.pedal (super2).stomp (1).onClick();
        play();
        play();
        check (engine.superLayers.load() == 1 && engine.second.superLayers.load() == 0, "and let go on their own");
        window.pedal (freeze2).remove.onClick();
        check (engine.freezeOn.load() && ! engine.second.freezeOn.load(), "also when one is taken off");

        // Everything there is
        choose (window, Presets::emptyBoardName);
        window.resized();
        for (int copy = 0; copy < 2; ++copy)
            for (auto unit : rack::Engine::usualOrder)
                if (window.shelfItem (unit).isVisible())
                    window.shelfItem (unit).onClick();
        check (engine.board().size() == 21, "two of each pedal fit with the amp");
        window.resized();
        snapshot (window, "-everything");
        auto narrowest = 1000;
        for (const auto& i : engine.board())
            for (auto& k : window.boardUnit (i).knobs)
                if (i != Unit::amp) // which has two rows of them
                    narrowest = juce::jmin (narrowest, k->getWidth());
        check (narrowest >= 18, "with room to turn every knob");
        auto& delay = window.pedal (Unit::delay);
        const auto lower = delay.getY();
        delay.onDrag ({ 600, 160 });
        delay.onDrop();
        window.resized();
        check (delay.getY() == lower, "a row that's full takes no more");
    }
}

void testTempoStrip()
{
    using Unit = rack::Engine::Unit;
    juce::TemporaryFile file;
    juce::PropertiesFile settings (file.getFile(), {});
    {
        MainComponent window (settings, nullptr);
        auto& engine = window.engine;
        auto& strip = window.tempoStrip;
        window.prepare (48000.0);
        for (int i = 0; i < 5; ++i)
            strip.tapAt (1000.0 + 750.0 * i);
        check (juce::exactlyEqual (engine.tempoBpm.load(), 80.0f) && strip.number.getText() == "80", "tapping sets the tempo");
        for (int i = 0; i < 5; ++i)
            strip.tapAt (20000.0 + 1000.0 * i);
        check (juce::exactlyEqual (engine.tempoBpm.load(), 60.0f), "also a slower one");
        window.keyPressed (juce::KeyPress ('+', {}, '+'));
        strip.number.setText ("72.5", juce::sendNotificationSync);
        check (std::abs (engine.tempoBpm.load() - 72.5f) < 0.01f, "it can be typed");
        strip.number.setText ("999", juce::sendNotificationSync);
        check (juce::exactlyEqual (engine.tempoBpm.load(), 240.0f) && strip.number.getText() == "240", "within reason");
        engine.tempoBpm = 120.0f;
        strip.sync();

        auto& time = *window.pedal (Unit::delay).knobs[0];
        time.syncButton->onClick();
        check (! engine.delayTiming.synced.load(), "a knob is free to begin with");
        time.syncButton->setToggleState (true, juce::sendNotificationSync);
        time.syncButton->onClick();
        check (engine.delayTiming.synced.load() && time.slider.getTextFromValue (time.slider.getValue()) == "1/4", "480 ms follows 120 bpm as a quarter note");
        time.slider.setValue (time.slider.getValueFromText ("1/8."), juce::sendNotificationSync);
        check (std::abs (engine.delayTiming.seconds (engine.tempo()) - 0.375f) < 0.001f && juce::exactlyEqual (engine.delayMs.load(), 480.0f), "turning it picks another length");

        strip.syncAll.onClick();
        check (std::all_of (engine.timings.begin(), engine.timings.end(), [] (auto* t) { return t->synced.load(); }), "Sync all has everything follow");
        check (window.pedal (Unit::superFreeze).knobs[0]->slider.getTextFromValue (window.pedal (Unit::superFreeze).knobs[0]->slider.getValue()).contains ("bars"), "in bars where that suits");

        // Some layers for the picture
        std::vector<float> in (24000), left (in), right (in);
        for (size_t i = 0; i < in.size(); ++i)
            in[i] = 0.2f * std::sin (0.03f * static_cast<float> (i));
        engine.superHoldTiming.division = static_cast<float> (rack::twoBars);
        window.pedal (Unit::freeze).footswitch->setToggleState (true, juce::sendNotification);
        for (int i = 0; i < 9; ++i)
        {
            if (i % 2 == 0)
                engine.triggerSuperFreeze();
            engine.process (in.data(), left.data(), right.data(), static_cast<int> (in.size()));
            window.refresh();
        }
        check (engine.superLayers.load() > 2, "layers pile up");
        window.resized();
        snapshot (window, "-tempo");
        check (window.savePreset ("In time").isEmpty(), "a synced sound can be saved");
        window.presets.load ("Doom");
        check (! engine.delayTiming.synced.load() && juce::exactlyEqual (engine.tempoBpm.load(), 120.0f), "a preset brings its own sync, but not the tempo");
        window.presets.load ("In time");
        check (engine.delayTiming.synced.load() && juce::exactlyEqual (engine.delayTiming.division.load(), 4.0f), "and back again");
        strip.syncAll.onClick();
        check (! engine.delayTiming.synced.load() && juce::exactlyEqual (engine.delayMs.load(), 480.0f), "letting go of them all brings the old times back");
    }
    MainComponent window (settings, nullptr);
    check (window.tempoStrip.number.getText() == "120", "the tempo is remembered");
}

void testMidi()
{
    using Unit = rack::Engine::Unit;
    juce::TemporaryFile file;
    juce::PropertiesFile settings (file.getFile(), {});
    {
        MainComponent window (settings, nullptr);
        auto& engine = window.engine;
        auto& map = window.midi;
        auto& mapper = window.midiMapper;
        Controller controller (window);

        juce::StringArray ids;
        for (const auto& t : map.targets)
            ids.addIfNotAlreadyThere (t.id);
        check (ids.size() == static_cast<int> (map.targets.size()), "every knob and switch has a MIDI name of its own");
        controller.stomp (20);
        check (engine.fuzzOn.load(), "an unknown button does nothing");

        // Learning
        window.mapMidi.onClick();
        check (mapper.isVisible() && mapper.tileFor ("fuzzOn") != nullptr, "mapping shows what can be mapped");
        mapper.tileFor ("fuzzOn")->onClick();
        controller.stomp (20);
        check (map.forTarget ("fuzzOn") != nullptr && map.forTarget ("fuzzOn")->style == MidiStyle::momentary, "a button is learned");
        check (engine.fuzzOn.load(), "without stepping on the pedal");
        mapper.tileFor ("fuzzTone")->onClick();
        controller.sweep (21, 100, 90);
        controller.cc (99, 5);
        check (map.forTarget ("fuzzTone")->source.number == 21, "so is a knob, in spite of a jittery neighbour");
        mapper.tileFor ("delayRepeats")->onClick();
        for (int i = 0; i < 5; ++i)
            controller.cc (22, 1, i == 0 ? 1000.0 : 10.0);
        check (map.forTarget ("delayRepeats")->style == MidiStyle::endless1, "an endless knob is recognised");
        mapper.tileFor ("octaveOn")->onClick();
        controller.cc (23, 127, 1000.0);
        mapper.refresh (controller.now + 2000.0);
        check (map.forTarget ("octaveOn")->style == MidiStyle::latching, "and a button that latches");
        mapper.tileFor ("superFreezeTrigger")->onClick();
        controller.send (juce::MidiMessage::noteOn (10, 36, 0.8f), 1000.0);
        controller.send (juce::MidiMessage::noteOff (10, 36));
        mapper.tileFor ("modulationType")->onClick();
        controller.send (juce::MidiMessage::programChange (1, 4), 1000.0);
        mapper.tileFor ("outputLevel")->onClick();
        controller.send (juce::MidiMessage::noteOn (10, 37, 0.8f), 1000.0);
        check (map.forTarget ("outputLevel") == nullptr && mapper.message.getText().contains ("fader"), "a pad can't turn the output up full");
        mapper.tileFor ("reverbMix")->onClick();
        controller.send (juce::MidiMessage::programChange (1, 9), 1000.0);
        check (map.forTarget ("reverbMix") == nullptr, "and a program change can't turn a knob");
        controller.send (juce::MidiMessage::noteOn (10, 38, 0.8f), 1000.0);
        check (map.forTarget ("reverbMix") != nullptr, "but a pad can");
        mapper.showControllers ({ "Pedalboard" }, {});
        snapshot (window, "-midi");
        window.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
        check (! mapper.isVisible(), "Esc ends it");

        // Stomps
        controller.stomp (20);
        check (! engine.fuzzOn.load() && ! window.pedal (Unit::fuzz).footswitch->getToggleState(), "a button steps on the pedal");
        controller.stomp (20);
        check (engine.fuzzOn.load(), "and again");
        controller.cc (23, 0);
        const auto afterOne = engine.octaveOn.load();
        controller.cc (23, 127);
        check (afterOne && ! engine.octaveOn.load(), "each press of a latching button counts");
        controller.send (juce::MidiMessage::programChange (1, 4));
        controller.send (juce::MidiMessage::programChange (1, 4));
        check (juce::exactlyEqual (engine.modulationType.load(), 2.0f), "program changes step through a selector");
        controller.send (juce::MidiMessage::programChange (1, 4));
        check (juce::exactlyEqual (engine.modulationType.load(), 0.0f), "and start over");
        controller.send (juce::MidiMessage::noteOn (10, 38, 0.8f));
        const auto held = engine.reverbMix.load();
        controller.send (juce::MidiMessage::noteOff (10, 38));
        check (juce::exactlyEqual (held, 10.0f) && juce::exactlyEqual (engine.reverbMix.load(), 4.0f), "a pad turns a knob up for as long as it's held");
        std::vector<float> in (48000), left (in), right (in);
        for (size_t i = 0; i < in.size(); ++i)
            in[i] = 0.2f * std::sin (0.03f * static_cast<float> (i));
        window.prepare (48000.0);
        engine.process (in.data(), left.data(), right.data(), 48000);
        controller.send (juce::MidiMessage::noteOn (10, 36, 0.8f));
        engine.process (in.data(), left.data(), right.data(), 48000);
        check (engine.superLayers.load() == 1, "a pad freezes a layer");

        // Knobs: the tone is at 4 out of 10
        controller.cc (21, 100);
        check (juce::exactlyEqual (engine.fuzzTone.load(), 4.0f), "a knob waits until it's picked up");
        window.refresh();
        check (window.notice.getText().contains ("keep turning"), "with a hint");
        controller.sweep (21, 100, 0);
        check (juce::exactlyEqual (engine.fuzzTone.load(), 0.0f), "then it follows");
        controller.sweep (21, 0, 127);
        check (juce::exactlyEqual (engine.fuzzTone.load(), 10.0f), "all the way");
        window.pedal (Unit::fuzz).knobs[1]->slider.setValue (5.0, juce::sendNotificationSync);
        controller.cc (21, 120);
        check (juce::exactlyEqual (engine.fuzzTone.load(), 5.0f), "it lets go when the knob is moved by hand");
        map.pickUp = false;
        controller.cc (21, 0);
        check (juce::exactlyEqual (engine.fuzzTone.load(), 0.0f), "or jumps, with pick up off");
        map.pickUp = true;
        for (int i = 0; i < 10; ++i)
            controller.cc (22, 1);
        check (std::abs (engine.delayRepeats.load() - 6.0f) < 0.05f, "an endless knob turns up");
        for (int i = 0; i < 20; ++i)
            controller.cc (22, 127);
        check (std::abs (engine.delayRepeats.load() - 4.0f) < 0.05f, "and down");
        map.assign ({ "Pedalboard", MidiSource::Type::controller, 1, 30 }, "fuzzLevel", MidiStyle::endless1);
        for (int i = 0; i < 25; ++i)
            controller.cc (30, 1);
        check (std::abs (engine.fuzzLevelDb.load() - 6.0f) < 0.6f, "also where the knob moves in whole decibels");

        // A knob that follows the tempo picks a number of beats.
        map.assign ({ "Pedalboard", MidiSource::Type::controller, 1, 31 }, "delayTime", MidiStyle::position);
        auto& time = *window.pedal (Unit::delay).knobs[0];
        time.syncButton->setToggleState (true, juce::sendNotificationSync);
        time.syncButton->onClick();
        const auto milliseconds = engine.delayMs.load();
        controller.sweep (31, 0, 127);
        check (juce::exactlyEqual (engine.delayTiming.division.load(), static_cast<float> (rack::half)) && juce::exactlyEqual (engine.delayMs.load(), milliseconds),
               "a knob that follows the tempo picks a length");

        // On the shelf
        window.takeOffBoard (window.pedal (Unit::fuzz));
        const auto wasOn = engine.fuzzOn.load();
        controller.stomp (20);
        controller.sweep (21, 0, 127);
        check (engine.fuzzOn.load() == wasOn && juce::exactlyEqual (engine.fuzzTone.load(), 0.0f), "a pedal on the shelf is left alone");
        window.addToBoard (window.pedal (Unit::fuzz));

        // Lights
        std::vector<juce::MidiMessage> sent;
        window.sendMidi = [&sent] (const juce::String&, const juce::MidiMessage& m) { sent.push_back (m); };
        window.refresh();
        check (sent.empty(), "nothing is sent to the controller unless asked for");
        map.sendLights = true;
        window.refresh();
        const auto isLit = [&sent] (int number, int value)
        {
            return std::any_of (sent.begin(), sent.end(), [&] (auto& m) { return m.isController() && m.getControllerNumber() == number && m.getControllerValue() == value; });
        };
        check (isLit (20, 127), "then it lights up a pedal that's on");
        sent.clear();
        window.refresh();
        check (sent.empty(), "once");
        window.pedal (Unit::fuzz).footswitch->setToggleState (false, juce::sendNotification);
        window.refresh();
        check (sent.size() == 1 && isLit (20, 0), "and puts it out");
        map.sendLights = false;

        // One pairing for each
        window.setMapping (true);
        mapper.tileFor ("sustainOn")->onClick();
        controller.cc (20, 127, 1000.0);
        check (map.forTarget ("fuzzOn") == nullptr && mapper.message.getText().contains ("instead of Fuzz"), "a button moves from one pedal to another");
        window.keyPressed (juce::KeyPress (juce::KeyPress::deleteKey));
        check (map.forTarget ("sustainOn") == nullptr, "Delete takes it off");
        controller.cc (20, 127, 1000.0);
        window.setMapping (false);
    }
    MainComponent window (settings, nullptr);
    Controller controller (window);
    const auto before = window.engine.sustainOn.load();
    controller.stomp (20);
    check (window.engine.sustainOn.load() != before, "mappings are remembered");
    window.midi.load (juce::parseXML ("<MIDI><MAP target='nope' style='momentary' type='note' channel='1' number='1'/>"
                                      "<MAP target='fuzzOn' style='position' type='note' channel='1' number='1'/>"
                                      "<MAP target='fuzzOn' style='momentary' type='note' channel='17' number='1'/><X/></MIDI>").get());
    check (window.midi.all().empty(), "and damaged ones are dropped");

    check (MidiMap::guessStyle ({ 10, 11, 12, 13 }) == MidiStyle::position && MidiMap::guessStyle ({ 127, 127, 126 }) == MidiStyle::endless1
               && MidiMap::guessStyle ({ 63, 63, 62 }) == MidiStyle::endless2 && MidiMap::guessStyle ({ 1, 1, 65, 65 }) == MidiStyle::endless3,
           "the kinds of endless knobs are told apart");
    check (MidiMap::steps (MidiStyle::endless1, 123) == -5 && MidiMap::steps (MidiStyle::endless2, 59) == -5 && MidiMap::steps (MidiStyle::endless3, 69) == -5, "and turn the right way");
    check (! MidiEvent::read ({}, juce::MidiMessage::midiClock()) && ! MidiEvent::read ({}, juce::MidiMessage::allNotesOff (1)), "a controller's clock is ignored");
    check (MidiPorts::nameOf ("2- Pedalboard") == "Pedalboard" && MidiPorts::nameOf ("FCB- 1010") == "FCB- 1010", "a controller keeps its name in another USB port");
}

/** Version 0.9.0 always had every pedal on the board. */
void testBoardsFrom090()
{
    const auto open = [] (bool edited)
    {
        juce::TemporaryFile file;
        juce::PropertiesFile settings (file.getFile(), {});
        {
            MainComponent window (settings, nullptr);
            window.presets.load ("Doom");
            if (edited)
                window.engine.fuzzTone = 9.0f;
        }
        settings.removeValue ("board");
        settings.setValue ("order", "gate sustain octave overdrive fuzz amp modulation superFreeze freeze delay reverb");
        const auto window = std::make_unique<MainComponent> (settings, nullptr);
        return std::pair { window->engine.board().size(), window->presets.isEdited() };
    };
    check (open (false) == std::pair { size_t { 5 }, false }, "a built-in preset that was in use gets its new board");
    check (open (true) == std::pair { rack::Engine::numUnits, true }, "but a sound of your own keeps every pedal");
}

/** Version 0.11.0 saved the board without its rows. */
void testBoardsFrom011()
{
    using Unit = rack::Engine::Unit;
    juce::TemporaryFile file;
    juce::PropertiesFile settings (file.getFile(), {});
    settings.setValue ("board", "gate fuzz amp delay reverb");
    settings.setValue ("preset", "Mine");
    settings.setValue ("presets", "<PRESETS><PRESET name=\"Mine\"><VALUE id=\"board\" value=\"gate fuzz amp delay reverb\"/></PRESET></PRESETS>");
    {
        MainComponent window (settings, nullptr);
        check (window.boardUnit (Unit::amp).getY() < window.pedal (Unit::delay).getY() && ! window.presets.isEdited(), "a board from 0.11.0 has its lower row after the amp");
        for (auto unit : { Unit::gate, Unit::fuzz, Unit::amp, Unit::delay, Unit::reverb })
            window.boardUnit (unit).remove.onClick();
        check (window.engine.board().empty(), "a board can be cleared completely");
        snapshot (window, "-nothing");
    }
    MainComponent window (settings, nullptr);
    check (window.engine.board().empty(), "and stays that way after a restart");
}

void testPresetsFromBeforeSuperFreeze()
{
    juce::TemporaryFile file;
    juce::PropertiesFile settings (file.getFile(), {});
    settings.setValue ("order", "gate fuzz sustain octave overdrive amp modulation freeze delay reverb");
    settings.setValue ("fuzzTone", 7.0);
    settings.setValue ("preset", "Mine");
    settings.setValue ("presets", "<PRESETS><PRESET name=\"Mine\"><VALUE id=\"fuzzTone\" value=\"7\"/>"
                                  "<VALUE id=\"order\" value=\"gate fuzz sustain octave overdrive amp modulation freeze delay reverb\"/></PRESET></PRESETS>");
    MainComponent window (settings, nullptr);
    using Unit = rack::Engine::Unit;
    const auto order = window.engine.board();
    check (order[1] == Unit::fuzz && order[6] == Unit::modulation && order[7] == Unit::superFreeze, "a board from an older version gets the new pedal");
    check (window.presetChoice.getText() == "Mine", "and an older preset doesn't count as edited");
}

void testPresets()
{
    juce::TemporaryFile file;
    juce::PropertiesFile settings (file.getFile(), {});
    {
        MainComponent window (settings, nullptr);
        auto& engine = window.engine;
        engine.fuzzTone = 9.0f; // a sound made in an earlier version
        engine.outputDb = -20.0f;
        engine.gateThresholdDb = -50.0f;

        for (const auto& name : window.presets.builtIn())
        {
            check (choose (window, name) && window.presetChoice.getText() == name && ! window.presets.isEdited(), "a built-in preset loads");
            window.resized();
            snapshot (window, "-" + name);
        }
        choose (window, "Drone");
        check (engine.reverbOn.load() && engine.reverbSeconds.load() > 15.0f, "Drone has a long reverb");
        check (juce::exactlyEqual (engine.outputDb.load(), -20.0f) && juce::exactlyEqual (engine.gateThresholdDb.load(), -50.0f),
               "presets leave the output level and gate threshold alone");
        check (choose (window, Presets::unsavedName) && juce::exactlyEqual (engine.fuzzTone.load(), 9.0f), "the sound from before the presets isn't lost");

        choose (window, "Doom");
        engine.fuzzTone = 2.0f;
        auto order = engine.board();
        std::swap (order[1], order[2]);
        engine.setBoard (order);
        for (int i = 0; i < 12; ++i)
            window.refresh();
        check (window.presetChoice.getText() == "Doom (edited)", "a change shows");
        check (window.savePreset ("doom").isNotEmpty() && window.savePreset ("  ").isNotEmpty(), "built-in names are protected");
        check (window.savePreset ("Funeral <&>").isEmpty() && window.presetChoice.getText() == "Funeral <&>", "saving under a new name works");
        choose (window, "Drone");
    }
    MainComponent window (settings, nullptr);
    check (window.presetChoice.getText() == "Drone", "the last preset is remembered");
    check (choose (window, "Funeral <&>") && juce::exactlyEqual (window.engine.fuzzTone.load(), 2.0f)
               && window.engine.board()[1] == rack::Engine::Unit::fuzz && window.engine.octaveOn.load(),
           "your own preset comes back with its order");
    window.presets.remove ("Funeral <&>");
    check (! window.presets.has ("Funeral <&>") && juce::exactlyEqual (window.engine.fuzzTone.load(), 2.0f), "deleting a preset keeps the sound");
}

void testQuietInput()
{
    Session s;
    s.settings.setValue ("driverSettingsOffered", true);
    s.run (21.0);
    check (s.window.notice.getText().isEmpty(), "a healthy input level isn't complained about");
    openDevice->level = 0.04f; // about -28 dB
    s.run (41.0);
    check (s.window.notice.getText().contains ("quietly"), "a quiet guitar is pointed out");
    openDevice->level = 0.2f;
    s.run (0.5);
    check (s.window.notice.getText().isEmpty(), "until it's turned up");
}

void testScaling()
{
    auto content = std::make_unique<juce::Component>();
    content->setSize (960, 540);
    auto* inner = content.get();
    ScaledView view (std::move (content));
    view.setSize (1920, 1200);
    check (view.getLocalArea (inner, inner->getLocalBounds()) == juce::Rectangle<int> (0, 60, 1920, 1080), "the layout fills a 16:10 screen, centred");
}

/** GitHub's answer about a release, with this download in it. */
juce::String answerFor (const juce::String& version, const juce::MemoryBlock& zip)
{
    return R"({"tag_name": "v)" + version + R"(", "assets": [{"name": "notes.txt", "size": 1}, {"name": "GuitarRack-)" + version
           + R"(-windows-x64.zip", "size": )" + juce::String (zip.getSize()) + R"(, "digest": "sha256:)" + juce::SHA256 (zip).toHexString() + R"("}]})";
}

juce::MemoryBlock zipWith (const juce::StringPairArray& files)
{
    juce::ZipFile::Builder builder;
    for (const auto& name : files.getAllKeys())
        builder.addEntry (std::make_unique<juce::MemoryInputStream> (files[name].toRawUTF8(), files[name].getNumBytesAsUTF8(), true), 9, name, {});
    juce::MemoryBlock zip;
    juce::MemoryOutputStream out (zip, false);
    builder.writeToStream (out, nullptr);
    out.flush();
    return zip;
}

void testReadingReleases()
{
    const juce::MemoryBlock zip ("abc", 3);
    const auto good = answerFor ("0.16.0", zip);
    const auto release = Updater::read (good);
    check (release && release->version == "0.16.0" && release->size == 3 && Updater::verify (*release, zip).wasOk(), "a release is understood");
    check (release && release->zipUrl() == "https://github.com/a-krautwald/guitar-rack/releases/download/v0.16.0/GuitarRack-0.16.0-windows-x64.zip", "and where its download is");
    check (release && Updater::verify (*release, juce::MemoryBlock ("abd", 3)).failed() && Updater::verify (*release, juce::MemoryBlock ("ab", 2)).failed(),
           "a changed or shorter download isn't accepted");
    for (const auto& bad : { juce::String(), juce::String ("<html>"), juce::String ("[]"), juce::String (R"({"message": "Not Found"})"), good.replace ("v0.16.0", "0.16.0"),
                             good.replace ("v0.16.0", "v0.16"), good.replace ("v0.16.0", "v0.16.0/../../evil"), good.replace ("sha256:", "md5:"),
                             good.replace ("sha256:", "sha256:00"), good.replace ("windows-x64", "linux"), good.replace ("\"size\": 3", "\"size\": -3") })
        check (! Updater::read (bad), ("not a release: " + bad.substring (0, 50)).toRawUTF8());

    check (Updater::isNewer ("0.15.1", "0.15.0") && Updater::isNewer ("0.16.0", "0.15.9") && Updater::isNewer ("0.100.0", "0.99.0") && Updater::isNewer ("1.0.0", "0.99.9"), "newer versions are newer");
    check (! Updater::isNewer ("0.15.0", "0.15.0") && ! Updater::isNewer ("0.14.9", "0.15.0") && ! Updater::isNewer ("0.9.0", "0.10.0") && ! Updater::isNewer ("x", "0.1.0"), "the same and older ones aren't");
}

void testUpdating()
{
    const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("rack-update", "");
    folder.getChildFile ("third-party").createDirectory();
    const auto app = folder.getChildFile ("Rack renamed.exe"), readme = folder.getChildFile ("README.md"), own = folder.getChildFile ("my notes.txt");
    const auto previous = Updater::previousVersionOf (app);
    app.replaceWithText ("MZ old");
    readme.replaceWithText ("old");
    own.replaceWithText ("mine");

    juce::StringPairArray files;
    files.set ("Guitar Rack.exe", "MZ new");
    files.set ("README.md", "new");
    files.set ("third-party/zlib.txt", "licence");
    files.set ("../rack-outside.txt", "outside");
    const auto zip = zipWith (files);

    Session s;
    auto& w = s.window;
    enum class Web { fine, offline, tampered, cutOff } web = Web::offline;
    int answers = 0;
    juce::String latest = "99.0.0";
    std::atomic<bool> hold { false };
    w.updater.app = app;
    w.updater.fetch = [&] (const juce::String& url, juce::MemoryBlock& result, juce::int64 limit, const Updater::Progress& progress)
    {
        ++answers;
        if (web == Web::offline)
            return juce::Result::fail ("Offline.");
        if (url == Updater::latestUrl())
        {
            const auto answer = answerFor (latest, zip);
            result.append (answer.toRawUTF8(), answer.getNumBytesAsUTF8());
            return juce::Result::ok();
        }
        check (url.endsWith ("/v99.0.0/GuitarRack-99.0.0-windows-x64.zip") && limit == static_cast<juce::int64> (zip.getSize()), "the right download is fetched");
        result = zip;
        if (web == Web::tampered)
            result[result.getSize() / 2] ^= 1;
        if (web == Web::cutOff)
            result.setSize (result.getSize() / 2);
        while (hold)
        {
            if (! progress (limit / 2))
                return juce::Result::fail ("Stopped.");
            juce::Thread::sleep (5);
        }
        return juce::Result::ok();
    };
    int restarts = 0;
    w.onRestart = [&] (const juce::File& f) { restarts += f == app ? 1 : 0; };
    const auto wait = [&]
    {
        for (int i = 0; i < 1000; ++i)
        {
            const auto state = w.updater.status().state;
            if (state != Updater::State::checking && state != Updater::State::downloading)
                break;
            juce::Thread::sleep (5);
        }
        w.refresh();
    };
    const auto press = [&] { w.updatePanel.action.onClick(); wait(); };

    w.refresh();
    check (answers == 0 && w.checksForUpdates(), "the window itself doesn't go online");
    w.updates.onClick();
    check (w.updatePanel.isVisible() && w.updatePanel.action.getButtonText() == "Check now", "Updates opens the panel");
    snapshot (w, "-updates");
    w.updatePanel.checks.onClick();
    w.refresh();
    check (! w.checksForUpdates() && w.updatePanel.checks.getButtonText().endsWith ("off"), "checking can be switched off");
    w.updatePanel.checks.onClick();

    press();
    check (w.updatePanel.message.getText() == "Offline." && w.updatePanel.link.isVisible() && w.updates.getButtonText() == "Updates", "being offline is only mentioned in the panel");
    web = Web::fine;
    latest = JUCE_APPLICATION_VERSION_STRING;
    press();
    check (w.updater.status().state == Updater::State::upToDate && ! w.updates.getToggleState(), "the latest version has nothing to get");
    latest = "0.1.0";
    press();
    check (w.updater.status().state == Updater::State::upToDate, "and never goes back to an older one");
    latest = "99.0.0";
    press();
    check (w.updates.getButtonText() == "Get 99.0.0" && w.updates.getToggleState() && w.updatePanel.action.getButtonText() == "Update and restart", "a newer one is offered");
    snapshot (w, "-update-available");

    for (auto broken : { Web::offline, Web::tampered, Web::cutOff })
    {
        web = broken;
        press();
        check (w.updater.status().state == Updater::State::failed && app.loadFileAsString() == "MZ old" && folder.getNumberOfChildFiles (juce::File::findFiles) == 3 && restarts == 0,
               "a download that failed, was tampered with or was cut off leaves the app alone");
    }
    snapshot (w, "-update-failed");
    check (w.updatePanel.action.getButtonText() == "Try again" && w.updates.getButtonText() == "Get 99.0.0", "and can be tried again");

    web = Web::fine;
    s.run (0.5);
    w.record.onClick();
    w.refresh();
    check (! w.updatePanel.action.isEnabled(), "there's no updating during a recording");
    w.record.onClick();
    w.refresh();
    check (w.updatePanel.action.isEnabled(), "until it's stopped");

    hold = true;
    w.updatePanel.action.onClick();
    juce::Thread::sleep (50);
    w.refresh();
    check (! w.updatePanel.action.isEnabled() && w.updater.status().progress > 0.4f, "progress shows while it downloads");
    snapshot (w, "-update-downloading");
    w.record.onClick();
    hold = false;
    wait();
    check (restarts == 0 && w.updater.status().state == Updater::State::installed, "a recording that was started meanwhile isn't cut off");
    w.record.onClick();
    w.refresh();
    check (restarts == 0 && w.updatePanel.action.getButtonText() == "Restart now", "and the restart waits to be asked for after it");
    w.updatePanel.action.onClick();
    check (restarts == 1, "and then comes");
    check (app.loadFileAsString() == "MZ new" && previous.loadFileAsString() == "MZ old", "the new version is in place, under the name the app had, and the old one is kept");
    check (readme.loadFileAsString() == "new" && folder.getChildFile ("third-party/zlib.txt").loadFileAsString() == "licence" && own.loadFileAsString() == "mine",
           "the licences came along and other files are left alone");
    check (! folder.getSiblingFile ("rack-outside.txt").exists(), "and nothing is written outside the folder");
    w.updater.removePreviousVersion();
    check (! previous.exists() && app.existsAsFile(), "the old version goes once the new one has started");
    check (w.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)) && ! w.updatePanel.isVisible(), "Esc closes the panel");

    // On its own, with none of the other files around it
    const auto alone = folder.getChildFile ("alone");
    alone.createDirectory();
    alone.getChildFile ("Guitar Rack.exe").replaceWithText ("MZ old");
    check (Updater::replace (alone.getChildFile ("Guitar Rack.exe"), zip).wasOk() && alone.getNumberOfChildFiles (juce::File::findFilesAndDirectories) == 2,
           "an app without its licences beside it doesn't get them");
    files.set ("Guitar Rack.exe", "nonsense");
    check (Updater::replace (app, zipWith (files)).failed() && app.loadFileAsString() == "MZ new", "a zip without a program in it is refused");
    check (Updater::replace (app, juce::MemoryBlock ("not a zip", 9)).failed() && app.loadFileAsString() == "MZ new", "and so is something else");
    check (Updater::replace (folder.getChildFile ("gone/Guitar Rack.exe"), zip).failed(), "a folder that can't be written to is reported");
    folder.deleteRecursively();

    // Closing the window in the middle of a download
    hold = true;
    const auto before = juce::Time::getMillisecondCounter();
    {
        Updater updater;
        updater.app = app;
        updater.fetch = w.updater.fetch;
        updater.check();
        while (updater.status().state != Updater::State::available)
            juce::Thread::sleep (5);
        updater.install();
        juce::Thread::sleep (50);
    }
    check (juce::Time::getMillisecondCounter() - before < 2000 && ! app.exists(), "closing the app stops a download");
}

void testRecovery()
{
    Session s;
    s.run (5.0);
    auto before = timesOpened;
    s.run (5.0);
    check (timesOpened == before, "a working soundcard is left alone");
    s.run (3.0, true);
    check (timesOpened == before + 1, "a frozen input restarts the soundcard once");
    check (s.run (0.5) > 0.03f, "and the guitar is back");

    s.run (5.0);
    before = timesOpened;
    for (int i = 0; i < 60; ++i)
        s.window.refresh(); // no audio blocks arriving at all
    check (timesOpened > before, "a stalled soundcard is restarted");
}
} // namespace

int main (int argc, char* argv[])
{
    const juce::ScopedJuceInitialiser_GUI juce;
    if (argc > 1)
        snapshotFile = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]);

    testSteinbergDriver();
    testBlockingDriverPanel();
    testNoDriver();
    testFailingDriver();
    testSwitchingFromWindowsAudio();
    testUpgradeFromMutedDriver();
    testFussyDriver();
    testUpgradeFromSaved128();
    testRecovery();
    testReadingReleases();
    testUpdating();
    testRecording();
    testSettingsAreKept();
    testSteam();
    testRearranging();
    testBuildingABoard();
    testTwoOfAKind();
    testBoardsFrom090();
    testBoardsFrom011();
    testTempoStrip();
    testMidi();
    testPresets();
    testPresetsFromBeforeSuperFreeze();
    testQuietInput();
    testScaling();
    std::printf (failures == 0 ? "all passed\n" : "%d failed\n", failures);
    return failures == 0 ? 0 : 1;
}
