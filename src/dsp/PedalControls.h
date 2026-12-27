#pragma once

#include "Parameter.h"
#include "Space.h"
#include "SuperFreeze.h"
#include "Tempo.h"

#include <array>
#include <atomic>
#include <deque>
#include <string>
#include <vector>

namespace rack
{
/** The knobs and footswitches of one of each pedal, and what those pedals have to report. There's a second set for the second
    of each pedal, whose ids end in a 2. */
struct PedalControls
{
    explicit PedalControls (int whichCopy) : copy (whichCopy) {}

    const int copy; // 0 or 1

private:
    std::deque<std::string> ids; // doesn't move them when it grows

    const char* id (const char* name) { return copy == 0 ? name : ids.emplace_back (std::string (name) + std::to_string (copy + 1)).c_str(); }

public:
    Switch    gateOn          { id ("gateOn"), true };
    Parameter gateThresholdDb { id ("gateThreshold"), "Threshold", " dB", -80.0f, -20.0f, -60.0f };
    Parameter gateReleaseMs   { id ("gateRelease"), "Release", " ms", 20.0f, 1000.0f, 200.0f };
    Timing    gateTiming { gateReleaseMs, Timing::Kind::milliseconds, id ("gateSync"), id ("gateDivision"), sixteenth, quarter, eighth };

    Switch    sustainOn       { id ("sustainOn"), false };
    Parameter sustainAmount   { id ("sustainAmount"), "Sustain", "", 0.0f, 10.0f, 5.0f };
    Parameter sustainLevelDb  { id ("sustainLevel"), "Level", " dB", -12.0f, 12.0f, 0.0f };

    Switch    octaveOn        { id ("octaveOn"), false };
    Parameter octaveDown      { id ("octaveDown"), "Octave down", "", 0.0f, 10.0f, 7.0f };
    Parameter octaveDry       { id ("octaveDry"), "Guitar", "", 0.0f, 10.0f, 10.0f };

    Switch    overdriveOn     { id ("overdriveOn"), false };
    Parameter overdriveDrive  { id ("overdriveDrive"), "Drive", "", 0.0f, 10.0f, 5.0f };
    Parameter overdriveTone   { id ("overdriveTone"), "Tone", "", 0.0f, 10.0f, 5.0f };
    Parameter overdriveLevelDb { id ("overdriveLevel"), "Level", " dB", -12.0f, 12.0f, 0.0f };

    Switch    fuzzOn          { id ("fuzzOn"), true };
    Parameter fuzzAmount      { id ("fuzzAmount"), "Fuzz", "", 0.0f, 10.0f, 6.0f };
    Parameter fuzzTone        { id ("fuzzTone"), "Tone", "", 0.0f, 10.0f, 4.0f };
    Parameter fuzzLevelDb     { id ("fuzzLevel"), "Level", " dB", -12.0f, 12.0f, 0.0f };

    // These make the sound stereo. The octave, distortions and amp have a single input, as real ones do.
    Switch    modulationOn    { id ("modulationOn"), false };
    Parameter modulationType  { id ("modulationType"), "Type", "", 0.0f, 2.0f, 0.0f, { "Chorus", "Phaser", "Tremolo" } };
    Parameter modulationSpeed { id ("modulationSpeed"), "Speed", "", 0.0f, 10.0f, 4.0f };
    Timing    modulationTiming { modulationSpeed, Timing::Kind::speed, id ("modulationSync"), id ("modulationDivision"), sixteenth, eightBars, quarter };
    Parameter modulationDepth { id ("modulationDepth"), "Depth", "", 0.0f, 10.0f, 5.0f };

    Switch    delayOn         { id ("delayOn"), false };
    Parameter delayMs         { id ("delayTime"), "Time", " ms", 50.0f, Delay::longestMs, 480.0f };
    Timing    delayTiming { delayMs, Timing::Kind::milliseconds, id ("delaySync"), id ("delayDivision"), sixteenth, half, quarter };
    Parameter delayRepeats    { id ("delayRepeats"), "Repeats", "", 0.0f, 10.0f, 5.0f };
    Parameter delayTone       { id ("delayTone"), "Tone", "", 0.0f, 10.0f, 4.0f };
    Parameter delayMix        { id ("delayMix"), "Mix", "", 0.0f, 10.0f, 3.0f };

    Switch    freezeOn        { id ("freezeOn"), false }; // Not saved, since there'd be nothing to hold
    Parameter freezeLevelDb   { id ("freezeLevel"), "Level", " dB", -24.0f, 6.0f, -6.0f };
    Parameter freezeFade      { id ("freezeFade"), "Fade", " s", 0.0f, 10.0f, 1.0f };
    Timing    freezeTiming { freezeFade, Timing::Kind::seconds, id ("freezeSync"), id ("freezeDivision"), sixteenth, fourBars, oneBar };

    Parameter superHold       { id ("superFreezeHold"), "Hold", " s", 0.5f, 60.0f, 8.0f };
    Timing    superHoldTiming { superHold, Timing::Kind::seconds, id ("superFreezeHoldSync"), id ("superFreezeHoldDivision"), quarter, sixteenBars, twoBars };
    Parameter superFade       { id ("superFreezeFade"), "Fade", " s", 0.1f, 30.0f, 4.0f };
    Timing    superFadeTiming { superFade, Timing::Kind::seconds, id ("superFreezeFadeSync"), id ("superFreezeFadeDivision"), quarter, eightBars, oneBar };
    Parameter superLevelDb    { id ("superFreezeLevel"), "Level", " dB", -24.0f, 6.0f, -6.0f };

    Switch    reverbOn        { id ("reverbOn"), false };
    Parameter reverbSeconds   { id ("reverbDecay"), "Decay", " s", 1.0f, 30.0f, 8.0f };
    Timing    reverbTiming { reverbSeconds, Timing::Kind::seconds, id ("reverbSync"), id ("reverbDivision"), half, fourBars, twoBars };
    Parameter reverbTone      { id ("reverbTone"), "Tone", "", 0.0f, 10.0f, 4.0f };
    Parameter reverbMix       { id ("reverbMix"), "Mix", "", 0.0f, 10.0f, 4.0f };

    /** Everything worth saving. */
    const std::vector<Parameter*> pedalParameters {
        &gateThresholdDb, &gateReleaseMs, &sustainAmount, &sustainLevelDb, &octaveDown, &octaveDry,
        &overdriveDrive, &overdriveTone, &overdriveLevelDb, &fuzzAmount, &fuzzTone, &fuzzLevelDb,
        &modulationType, &modulationSpeed, &modulationDepth, &delayMs, &delayRepeats, &delayTone, &delayMix,
        &freezeLevelDb, &freezeFade, &superHold, &superFade, &superLevelDb, &reverbSeconds, &reverbTone, &reverbMix,
        &gateTiming.division, &modulationTiming.division, &delayTiming.division, &freezeTiming.division, &superHoldTiming.division, &superFadeTiming.division, &reverbTiming.division };
    const std::vector<Switch*> pedalSwitches {
        &gateOn, &sustainOn, &octaveOn, &overdriveOn, &fuzzOn, &modulationOn, &delayOn, &reverbOn,
        &gateTiming.synced, &modulationTiming.synced, &delayTiming.synced, &freezeTiming.synced, &superHoldTiming.synced, &superFadeTiming.synced, &reverbTiming.synced };
    const std::vector<Timing*> pedalTimings { &gateTiming, &modulationTiming, &delayTiming, &freezeTiming, &superHoldTiming, &superFadeTiming, &reverbTiming };

    std::atomic<bool> gateOpen { false };

    /** Layers the sound of the moment on top of what the freeze pedal holds. */
    void addToFreeze() { addRequested = true; }
    std::atomic<int> freezeLayers { 0 };
    std::atomic<float> freezeSeconds { 0.0f }; // since it was stepped on

    /** Holds the sound of the moment as a new layer, which fades out by itself. */
    void triggerSuperFreeze() { superTriggered = true; }
    void clearSuperFreeze()   { superCleared = true; }
    std::atomic<int> superLayers { 0 };
    /** How long each layer still has at full strength, and fading. Both 0 for an unused place. */
    struct LayerLeft
    {
        std::atomic<float> hold { 0.0f }, fade { 0.0f };
    };
    std::array<LayerLeft, SuperFreeze::mostLayers> superLayersLeft;

protected:
    friend class Engine;
    std::atomic<bool> addRequested { false }, superTriggered { false }, superCleared { false };
};
} // namespace rack
