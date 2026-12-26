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

        const auto name = "Guitar Rack_" + juce::Time::getCurrentTime().formatted ("%d%m%y_%H%M%S");
        const auto file = folder.getNonexistentChildFile (name, ".wav", false);
        auto newWet = createWriter (file, sampleRate, 2);
        auto newDry = createWriter (file.getSiblingFile (file.getFileNameWithoutExtension() + " dry.wav"), sampleRate, 1);
        if (newWet == nullptr || newDry == nullptr)
            return "Couldn't write to " + folder.getFullPathName();

        lastFile = file;
        rate = sampleRate;
        samples = 0;
        dropped = false;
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
    }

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
    const juce::File& file() const   { return lastFile; }
    const juce::File& directory() const { return folder; }

private:
    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> createWriter (const juce::File& target, double sampleRate, int numChannels)
    {
        std::unique_ptr<juce::OutputStream> stream = target.createOutputStream();
        if (stream == nullptr)
            return nullptr;

        auto writer = juce::WavAudioFormat().createWriterFor (stream, juce::AudioFormatWriterOptions {}
                                                                          .withSampleRate (sampleRate)
                                                                          .withNumChannels (numChannels)
                                                                          .withBitsPerSample (24));
        if (writer == nullptr)
            return nullptr;
        return std::make_unique<juce::AudioFormatWriter::ThreadedWriter> (writer.release(), thread, 1 << 17);
    }

    juce::File folder, lastFile;
    juce::TimeSliceThread thread { "Recorder" };
    juce::SpinLock lock;
    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> wet, dry;
    std::atomic<juce::int64> samples { 0 };
    std::atomic<bool> dropped { false };
    double rate = 48000.0;
};
