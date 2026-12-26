#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/** How hot the valves are, from 0 to 1. They warm up while the amp is driven hard, and take a while to cool. */
class ValveHeat
{
public:
    /** Takes how hard the first valve was driven, up to about 1. Returns the size of the puff to let out now, or 0. */
    float feed (float drive, float seconds)
    {
        constexpr float hard = 0.55f, warmUp = 5.0f, coolDown = 6.0f, steaming = 0.25f;
        if (drive > hard)
            value += (1.0f - value) * (1.0f - std::exp (-seconds / warmUp));
        else
            value *= std::exp (-seconds / coolDown);

        wait -= seconds;
        if (value < steaming || wait > 0.0f)
            return 0.0f;
        wait = 0.34f - 0.22f * value;
        return value;
    }

private:
    float value = 0.0f, wait = 0.0f;
};

/** Soft steam that drifts up without getting in the way of the mouse. The smoke from Krautwald's DanskDubber. */
class Steam final : public juce::Component
{
public:
    Steam()
    {
        setInterceptsMouseClicks (false, false);
        setAccessible (false);

        // A few lumpy blobs, drawn once
        for (auto& sprite : sprites)
        {
            juce::Image image (juce::Image::ARGB, spriteSize, spriteSize, true, juce::SoftwareImageType());
            {
                juce::Graphics g (image);
                const juce::Colour colour (214, 220, 212);
                for (int i = 0; i < 9; ++i)
                {
                    const auto centre = juce::Point<float> (48.0f, 48.0f).getPointOnCircumference (between (8.0f, 32.0f), between (0.0f, 6.28f));
                    g.setGradientFill ({ colour.withAlpha (0.2f), centre, colour.withAlpha (0.0f), centre.translated (between (8.0f, 21.0f), 0.0f), true });
                    g.fillAll();
                }
            }
            sprite = juce::NativeImageType().convert (image);
        }
    }

    /** Lets out a puff, with a strength of 0 to 1. */
    void puff (juce::Rectangle<float> from, float strength)
    {
        const auto count = 2 + juce::roundToInt (strength * 2.5f);
        for (int i = 0; i < count && wisps.size() < 200; ++i)
            wisps.push_back ({ { from.getX() + from.getWidth() * between (0.2f, 0.8f), from.getY() + from.getHeight() * between (0.0f, 0.12f) },
                               { between (-13.0f, 13.0f), -(between (22.0f, 46.0f) + 18.0f * strength) },
                               between (-0.18f, 0.0f), between (1.5f, 2.8f), between (12.0f, 21.0f) + 7.0f * strength,
                               between (0.0f, 6.28f), between (-0.45f, 0.45f), 0.6f + 0.35f * strength,
                               static_cast<size_t> (i) % sprites.size() });
    }

    void advance (float seconds)
    {
        if (wisps.empty())
            return;
        for (auto& w : wisps)
        {
            w.age += seconds;
            if (w.age < 0.0f)
                continue;
            w.speed.y *= 1.0f - 0.55f * seconds;
            w.position += { (w.speed.x + 9.0f * std::sin (w.turn * 2.0f + w.age * 2.2f)) * seconds, w.speed.y * seconds };
            w.turn += w.spin * seconds;
        }
        std::erase_if (wisps, [] (const Wisp& w) { return w.age >= w.life; });
        repaint(); // also once more after the last one has gone
    }

    size_t count() const { return wisps.size(); }

    void paint (juce::Graphics& g) override
    {
        for (const auto& w : wisps)
        {
            if (w.age < 0.0f)
                continue;
            const auto t = w.age / w.life, size = w.size * (1.0f + 2.4f * t);
            const auto nearTop = juce::jlimit (0.0f, 1.0f, (w.position.y - 6.0f) / 34.0f); // thins out before the messages up there
            g.setOpacity (w.thickness * juce::jmin (1.0f, t * 7.0f) * std::pow (1.0f - t, 1.3f) * nearTop);
            g.drawImageTransformed (sprites[w.sprite], juce::AffineTransform::translation (-0.5f * spriteSize, -0.5f * spriteSize)
                                                           .scaled (2.0f * size / spriteSize)
                                                           .rotated (w.turn)
                                                           .translated (w.position));
        }
    }

private:
    struct Wisp
    {
        juce::Point<float> position, speed;
        float age, life, size, turn, spin, thickness;
        size_t sprite;
    };

    float between (float low, float high) { return low + (high - low) * random.nextFloat(); }

    static constexpr int spriteSize = 96;
    juce::Random random { 1973 };
    std::array<juce::Image, 4> sprites;
    std::vector<Wisp> wisps;
};
