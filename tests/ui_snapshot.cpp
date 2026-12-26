#include "app/MainComponent.h"

#include <iostream>

/** Usage: ui_snapshot <output.png> [scale]. Plays a slightly flat low E through the real window and engine. */
int main (int argc, char* argv[])
{
    if (argc < 2)
        return 1;

    const juce::ScopedJuceInitialiser_GUI juce;
    const juce::TemporaryFile settingsFile;
    juce::PropertiesFile settings (settingsFile.getFile(), {});
    MainComponent window (settings, nullptr);

    constexpr double rate = 48000.0, hz = 82.0;
    constexpr int block = 128;
    window.prepare (rate);

    std::array<float, block> in {}, left {}, right {};
    double t = 0.0;
    for (int frame = 0; frame < 30; ++frame)
    {
        for (int b = 0; b < 12; ++b)
        {
            for (auto& x : in)
            {
                const auto phase = juce::MathConstants<double>::twoPi * hz * t;
                x = static_cast<float> (0.1 * std::sin (phase) + 0.15 * std::sin (2.0 * phase) + 0.05 * std::sin (3.0 * phase));
                t += 1.0 / rate;
            }
            window.engine.process (in.data(), left.data(), right.data(), block);
        }
        window.refresh();
    }

    const auto scale = argc > 2 ? juce::String (argv[2]).getFloatValue() : 1.0f;
    const juce::File file (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
    file.deleteFile();
    juce::FileOutputStream stream (file);
    const auto ok = juce::PNGImageFormat().writeImageToStream (window.createComponentSnapshot (window.getLocalBounds(), true, scale), stream);
    std::cout << (ok ? "wrote " : "failed ") << file.getFullPathName() << std::endl;
    return ok ? 0 : 1;
}
