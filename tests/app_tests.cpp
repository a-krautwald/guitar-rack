#include "app/MainComponent.h"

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
    check (window.keyPressed (juce::KeyPress ('3', {}, '3')) && ! window.engine.octaveOn.load(), "number keys work the pedals");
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
    testRecording();
    testSettingsAreKept();
    testQuietInput();
    testScaling();
    std::printf (failures == 0 ? "all passed\n" : "%d failed\n", failures);
    return failures == 0 ? 0 : 1;
}
