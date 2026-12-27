# Guitar Rack

![The whole board: tuner and tempo at the top, two rows of pedals joined by a red cable below, with input and output meters at the sides](docs/screenshots/window.jpg)

A guitar pedal board for Windows, for practising doom, atmospheric black metal and drone. Plug a guitar into your soundcard and play.

**[Download Guitar Rack for Windows](https://github.com/a-krautwald/guitar-rack/releases/latest)** (64-bit Windows 10 or later)

Get the file ending in `windows-x64.zip`, extract it, and open **Guitar Rack.exe**. There's nothing to install. The app isn't signed, so Windows may say that it protected your PC: choose **More info**, then **Run anyway**. Then see [Setting up](#setting-up).

Version 0.15.0 has these, in the order the signal usually passes through them:

| Pedal | What it does |
| --- | --- |
| Tuner | Always on. Step on it to silence the output |
| Noise gate | Silences hum between notes, and filters out hiss and buzz as a note rings out |
| Sustain | Compressor that makes notes ring for longer |
| Octave | Adds the notes an octave down. Works on chords |
| Overdrive | Soft clipping that keeps the lows tight, in the style of a Tube Screamer |
| Fuzz | Two clipping stages for a thick wall of sound, in the style of a Big Muff |
| Amp and cabinet | Basic valve-style amp with tone controls, and a 4x12 speaker. The valves steam when you drive them hard |
| Modulation | Chorus, phaser or tremolo |
| Super freeze | Every press holds what you're playing as a new layer, up to eight. Each stays for the **Hold** time, then fades out over the **Fade** time |
| Freeze | Holds the sound of the moment as an endless drone to play over. **Add** layers what you're playing on top |
| Delay | Tape-style echo, up to endless repeats |
| Reverb | A large hall, with tails of up to 30 seconds |

There are two of every pedal, and one amp.

![Steam rising from the amp's glowing valves](docs/screenshots/steam.gif)

## The board

Follow the red cable: from the guitar input along the upper row, back, and along the lower row to the output. The arrows show the way.

- **Add a pedal:** click it on the shelf at the bottom and it goes to its usual place, or drag it to where you want it.
- **Add a second one:** once a pedal is on the board, the shelf offers another, such as **Fuzz 2**. It goes next to the first, and has its own knobs and footswitch.
- **Move a pedal:** drag it by its body, anywhere in either row. The amp and its cabinet move the same way.
- **Take one off:** point at it and press the cross in its corner, or drag it down to the shelf. Its knobs stay as they are for the next time.
- **Start from nothing:** pick **Empty board** from the presets.

A pedal that's bypassed is dimmed, and its light is off. Order matters: a reverb before the fuzz or the amp turns into a roaring wash, and after them it's a room. Two fuzzes in a row are thicker than one, and a second noise gate after them catches the hiss they add. Without the amp and cabinet a fuzz sounds thin and fizzy. The octave, overdrive, fuzz and amp have a single input, so a stereo sound becomes mono when it passes through them.

![Two fuzzes in a row, with a second of the other pedals on the shelf](docs/screenshots/two-fuzzes.jpg)

A row holds about as much as one of every pedal. When it's full, the next pedal goes in the other row.

With the keyboard, tab to a pedal and use Ctrl and the arrow keys to move it, or Delete to take it off. Enter adds a pedal from the shelf.

## Tempo

The strip at the top has the master tempo. Drag the number up or down, double-click to type it, or tap it with **Tap** or the B key. The first tap starts a new bar, and so does a click on the beats.

A knob that sets a time or a speed has a small note next to its name. Click the name and the knob follows the tempo, in beats and bars: 1/8. is a dotted eighth, and 1/8T a triplet. Click it again to go back to the time it had. **Sync all** does this for every pedal at once. It works for the delay's time, the modulation's speed, the reverb's decay, the gate's release, and how long the freeze pedals hold and fade. A synced tremolo is at its loudest on the beat.

To the right are the sounds being held: how long the freeze has been on, and a bar for each super freeze layer with the time it has left. The slope is its fade.

Presets remember which knobs follow the tempo, but leave the tempo itself alone.

## Presets

Pick one at the top of the window: **Doom**, **Atmospheric black metal** or **Drone**, each with only the pedals it uses, or **Empty board**. **Save** keeps the current sound as a preset of your own, including the pedals on the board and their order. Presets leave the input trim, gate threshold, output level and mute alone, since those belong to your guitar and room. The threshold of a second noise gate is part of the preset. If you load a preset without saving your changes, they're kept under **Last unsaved sound**.

![The Doom preset, with the pedals it uses on the board and the rest on the shelf](docs/screenshots/preset.jpg)

## MIDI controllers

A foot controller or a box of knobs can work the pedals. Press **Map MIDI**, click a knob or a switch on the screen, then turn or press what you want it on. Go on with the next one, and press Esc or **Done** when you're finished. A controller that's plugged in later appears by itself.

![Mapping: the pedals are dimmed, and labels show which button or knob of the controller moves what](docs/screenshots/midi.jpg)

Everything on the pedals and the amp can be mapped, and so can the tuner, tap tempo, mute, record, input trim and output level. A few things to know:

- **Switches** can be on buttons that send control changes, notes or program changes. If a button only works on every other press, click its pedal in Map MIDI and choose **Latching switch** or **Momentary switch**.
- **Knobs** can be on knobs, faders, expression pedals, pitch bend and endless knobs. With **Pick up** on, nothing moves until the knob on the controller reaches the position on the screen, so the sound doesn't jump after you load a preset.
- **Pads** on a knob turn it up full for as long as you hold them. On the modulation's type they step through the choices.
- **Lights** sends the positions back to the controller, for those with lights, rings or motor faders. It's off to begin with.

The second of a pedal is mapped separately from the first. A pedal on the shelf doesn't respond, just as with the keyboard. Mappings belong to your controller, so presets leave them alone. If a controller doesn't connect, close other music software: on many computers only one program can use it at a time.

## Setting up

These steps are for a Steinberg UR22C. Other soundcards with an ASIO driver work the same way.

1. Install the Yamaha Steinberg USB Driver.
2. Plug the guitar into input 2 and turn on the HI-Z switch. The switch only applies to input 2.
3. Turn the MIX knob fully to DAW. Otherwise you hear the dry guitar on top of the processed one.
4. Turn your headphones or speakers down, then start Guitar Rack.
5. Play hard and raise input gain 2 until the input meter sits in the amber without the red light coming on.

The app uses the soundcard's own ASIO driver when it finds one, because Windows audio adds delay. The line at the top shows which is in use. If you hear nothing, check for a message at the top of the window: the app starts muted when it has to use Windows audio, in case that's a microphone next to speakers.

If there's a noticeable delay, close other audio software and lower the buffer size in the driver's own settings. Open them with **Driver settings** at the top of the window, or **Control Panel** in Audio settings. Try 256 samples, then 128, and go back up if you hear crackling. Leave the buffer size in Audio settings alone: some drivers reset repeatedly when an app asks for a different size from their own.

If something goes wrong with the soundcard, the details are in `%APPDATA%\Guitar Rack\Guitar Rack.log`.

| Key | Action |
| --- | --- |
| T | Tuner pedal: silences the output while you tune |
| 1 to 5 | Noise gate, sustain, octave, overdrive, fuzz, wherever they are on the board. The keys do nothing for a pedal on the shelf |
| 6, 7 | Amp, cabinet |
| 8 | Modulation |
| F or Space | Freeze |
| A | Add a layer to the freeze |
| S, C | Super freeze: hold a new layer, let go of them all |
| D, V | Delay, reverb |
| B | Tap the tempo |
| +, - | Faster, slower |
| M | Mute |
| R | Start or stop recording |
| F11 | Switch between full screen and a window |

With two of a pedal on the board, the keys work the first one, and not the one marked 2. Work that with the mouse or a MIDI controller. If it's the only one on the board, the keys work it.

Double-click a knob to reset it.

## Recording

Press **Record**, play, and press it again to stop. Each recording is saved as two WAV files in `Music\Guitar Rack`: the sound with the pedals in stereo, and your guitar on its own (ending in `dry`). Mute and the output level don't affect either. **Open folder** shows the latest one.

## Updates

When the app starts it asks GitHub whether there's a newer version. If there is, the **Updates** button at the top turns red and shows its number. Click it, then **Update and restart**: the app downloads the new version, puts it in place of this one and opens again. Your settings, presets and MIDI mappings stay. It never updates by itself, and not during a recording.

![The update panel, with a newer version to get](docs/screenshots/update.jpg)

- **To switch the check off,** click **Updates**, then **Check at start: on**. You can still look with **Check now**.
- **What's sent:** an ordinary request to GitHub, which sees your IP address as it does when you visit its website. Nothing about you, your guitar or your settings goes along.
- **How it knows the download is genuine:** it only downloads from this repository, over a secure connection, and the file has to match the SHA-256 fingerprint that GitHub publishes with the release. That makes an update as trustworthy as a download from the releases page. There's no separate signature, so it relies on the repository being in the right hands.
- **If it can't replace the app,** for example in a folder you can't write to, the version you have stays as it is and **Download page** takes you to the zip.

Versions before 0.15.0 can't do this, so get the zip once more if you have one of those.

## Building

You need Visual Studio with the C++ workload, and CMake 3.22 or later. JUCE is downloaded for you.

```
cmake -S . -B build -A x64
cmake --build build --config Release --target GuitarRack
```

The signal processing in `src/dsp` doesn't depend on JUCE. To build only its tests, on any system:

```
cmake -S . -B build-dsp -DGUITAR_RACK_BUILD_APP=OFF
cmake --build build-dsp
ctest --test-dir build-dsp
```

`app_tests` runs the real window against simulated soundcards, a simulated MIDI controller and simulated updates. `update_tests` has the real app replaced while it's running, and needs Windows and the internet.

## Licence

Copyright (C) 2026 Krautwald. Licensed under the [GNU Affero General Public License v3](LICENSE).

It uses [JUCE](https://juce.com) under the AGPLv3 and the Steinberg ASIO headers bundled with JUCE under the GPLv3. The lettering is New Rocker and Barlow Condensed, under the SIL Open Font License, and Permanent Marker, under the Apache License 2.0. Their licences are in `assets/fonts`, and in the `fonts` folder of the download. The licences of the libraries that JUCE includes are in its `third-party` folder. The artwork is drawn in code, in `src/app/Look.cpp`.

ASIO is a trademark and software of Steinberg Media Technologies GmbH.
