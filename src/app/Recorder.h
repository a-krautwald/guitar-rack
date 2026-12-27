#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

/** Records quick samples: one stereo WAV of the sound with the pedals, and one of the guitar on its own. */
class Recorder final
{
public:
    explicit Recorder (juce::File folderToUse) : folder (std::move (folderToUse)) { thread.startThread(); }
    ~Recorder() { stop(); }

    /** Returns an error message, or nothing if recording started. */
    juce::String start (double sampleRate)
    {
        stop();
        if (sampleRate <= 0.0)
            return "There's no soundcard to record from.";
        if (const auto made = folder.createDirectory(); made.failed())
            return made.getErrorMessage();

        // Both files together are 9 bytes a sample. Some drives don't say how much is free.
        if (const auto free = folder.getBytesFreeOnVolume(); free > 0 && static_cast<double> (free) < 9.0 * 60.0 * sampleRate)
            return "There's less than a minute of space left on the disk.";

        const auto name = "Guitar Rack_" + juce::Time::getCurrentTime().formatted ("%d%m%y_%H%M%S");
        const auto file = folder.getNonexistentChildFile (name, ".wav", false);
        auto newWet = createWriter (file, sampleRate, 2);
        auto newDry = createWriter (dryFileOf (file), sampleRate, 1);
        if (newWet == nullptr || newDry == nullptr)
            return "Couldn't write to " + folder.getFullPathName();

        lastFile = file;
        rate = sampleRate;
        samples = 0;
        dropped = failed = false;
        const juce::SpinLock::ScopedLockType sl (lock);
        wet = std::move (newWet);
        dry = std::move (newDry);
        return {};
    }

    void stop()
    {
        std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> oldWet, oldDry;
        {
            const juce::SpinLock::ScopedLockType sl (lock);
            oldWet = std::move (wet);
            oldDry = std::move (dry);
        }
        // Destroyed here, outside the lock, which writes out whatever is left.
        const auto wasRecording = oldWet != nullptr;
        oldWet.reset();
        oldDry.reset();
        if (wasRecording && failed)
        {
            fitLength (lastFile);
            fitLength (dryFileOf (lastFile));
        }
    }

    /** After a failed write the header of a WAV can promise more sound than there is, and some programs then refuse the file.
        This makes it say what's really there. */
    static void fitLength (const juce::File& wav)
    {
        constexpr int bytesPerFrameAt = 92, dataAt = 96, soundAt = 104; // as JUCE writes them
        int bytesPerFrame = 0;
        {
            juce::FileInputStream in (wav);
            char riff[4] {}, data[4] {};
            if (! in.openedOk() || in.read (riff, 4) != 4 || ! in.setPosition (bytesPerFrameAt))
                return;
            bytesPerFrame = in.readShort();
            if (! in.setPosition (dataAt) || in.read (data, 4) != 4 || std::memcmp (riff, "RIFF", 4) != 0 || std::memcmp (data, "data", 4) != 0 || bytesPerFrame <= 0)
                return; // a file above 4 GB has another kind of header
        }
        const auto sound = (wav.getSize() - soundAt) / bytesPerFrame * bytesPerFrame;
        juce::FileOutputStream out (wav);
        if (sound < 0 || ! out.openedOk())
            return;
        out.setPosition (4);
        out.writeInt (static_cast<int> (soundAt - 8 + sound));
        out.setPosition (dataAt + 4);
        out.writeInt (static_cast<int> (sound));
    }

    static juce::File dryFileOf (const juce::File& recording) { return recording.getSiblingFile (recording.getFileNameWithoutExtension() + " dry.wav"); }

    /** Audio thread. */
    void write (const float* wetLeft, const float* wetRight, const float* drySamples, int numSamples)
    {
        const juce::SpinLock::ScopedTryLockType sl (lock);
        if (! sl.isLocked() || wet == nullptr)
            return;

        const float* wetSamples[] = { wetLeft, wetRight };
        const auto wroteWet = wet->write (wetSamples, numSamples);
        const auto wroteDry = dry->write (&drySamples, numSamples);
        if (! wroteWet || ! wroteDry)
            dropped = true;
        samples += numSamples;
    }

    bool isRecording() const         { return wet != nullptr; } // UI thread, the only one that changes it
    double seconds() const           { return static_cast<double> (samples.load()) / rate; }
    double sampleRate() const        { return rate; }
    bool lostAudio() const           { return dropped; }
    /** The disk is full, or gone. */
    bool diskFailed() const          { return failed; }
    const juce::File& file() const   { return lastFile; }
    const juce::File& directory() const { return folder; }

private:
    /** Notices when writing goes wrong, which JUCE's writer keeps to itself. */
    class WatchedFile final : public juce::OutputStream
    {
    public:
        WatchedFile (std::unique_ptr<juce::FileOutputStream> s, std::atomic<bool>& f) : stream (std::move (s)), failed (f) {}
        ~WatchedFile() override { flush(); }

        void flush() override                       { stream->flush(); note (true); }
        bool setPosition (juce::int64 p) override   { return note (stream->setPosition (p)); }
        juce::int64 getPosition() override          { return stream->getPosition(); }
        bool write (const void* data, size_t size) override { return note (stream->write (data, size)); }

    private:
        bool note (bool ok)
        {
            if (! ok || stream->getStatus().failed())
                failed = true;
            return ok;
        }

        std::unique_ptr<juce::FileOutputStream> stream;
        std::atomic<bool>& failed;
    };

    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> createWriter (const juce::File& target, double sampleRate, int numChannels)
    {
        auto file = target.createOutputStream();
        if (file == nullptr)
            return nullptr;
        std::unique_ptr<juce::OutputStream> stream = std::make_unique<WatchedFile> (std::move (file), failed);

        auto writer = juce::WavAudioFormat().createWriterFor (stream, juce::AudioFormatWriterOptions {}
                                                                          .withSampleRate (sampleRate)
                                                                          .withNumChannels (numChannels)
                                                                          .withBitsPerSample (24));
        if (writer == nullptr)
            return nullptr;
        auto threaded = std::make_unique<juce::AudioFormatWriter::ThreadedWriter> (writer.release(), thread, 1 << 17);
        threaded->setFlushInterval (juce::roundToInt (sampleRate)); // every second, so that the file can be opened even after a crash
        return threaded;
    }

    std::atomic<bool> failed { false }; // outlives the files
    juce::File folder, lastFile;
    juce::TimeSliceThread thread { "Recorder" };
    juce::SpinLock lock;
    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> wet, dry;
    std::atomic<juce::int64> samples { 0 };
    std::atomic<bool> dropped { false };
    double rate = 48000.0;
};
