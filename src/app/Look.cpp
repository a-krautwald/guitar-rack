#include "Look.h"

#include <BinaryData.h>

namespace look
{
using Unit = rack::Engine::Unit;
using Point = juce::Point<float>;
using Box = juce::Rectangle<float>;
constexpr auto pi = juce::MathConstants<float>::pi;

struct Assets
{
    static constexpr int size = 256;

    Assets()
    {
        const auto load = [] (const char* data, int bytes) { return juce::Typeface::createSystemTypefaceFor (data, static_cast<size_t> (bytes)); };
        label = load (BinaryData::BarlowCondensedSemiBold_ttf, BinaryData::BarlowCondensedSemiBold_ttfSize);
        title = load (BinaryData::NewRockerRegular_ttf, BinaryData::NewRockerRegular_ttfSize);
        marker = load (BinaryData::PermanentMarkerRegular_ttf, BinaryData::PermanentMarkerRegular_ttfSize);

        juce::Random random (616);
        for (auto& x : grain)
            x = random.nextFloat();

        // Blotches of several sizes, for worn paint and print.
        blotches.fill (0.0f);
        for (int cell : { 32, 16, 8, 4 })
        {
            const auto cells = size / cell;
            std::vector<float> corners (static_cast<size_t> (cells * cells));
            for (auto& x : corners)
                x = random.nextFloat();
            const auto corner = [&] (int x, int y) { return corners[static_cast<size_t> ((y % cells) * cells + x % cells)]; };
            for (int y = 0; y < size; ++y)
                for (int x = 0; x < size; ++x)
                {
                    const auto smooth = [] (float t) { return t * t * (3.0f - 2.0f * t); };
                    const auto fx = smooth (static_cast<float> (x % cell) / static_cast<float> (cell));
                    const auto fy = smooth (static_cast<float> (y % cell) / static_cast<float> (cell));
                    const auto cx = x / cell, cy = y / cell;
                    const auto top = corner (cx, cy) + fx * (corner (cx + 1, cy) - corner (cx, cy));
                    const auto bottom = corner (cx, cy + 1) + fx * (corner (cx + 1, cy + 1) - corner (cx, cy + 1));
                    blotches[index (x, y)] += 0.25f * (top + fy * (bottom - top));
                }
        }
    }

    static size_t index (int x, int y) { return static_cast<size_t> ((y & (size - 1)) * size + (x & (size - 1))); }

    juce::Typeface::Ptr label, title, marker;
    std::array<float, size * size> grain {}, blotches {};
};

KeepAssets::KeepAssets() : assets (std::make_unique<juce::SharedResourcePointer<Assets>>()) {}
KeepAssets::~KeepAssets() = default;

namespace
{
juce::Font fontOf (const juce::Typeface::Ptr& typeface, float height) { return juce::Font (juce::FontOptions (typeface).withHeight (height)); }

/** Where the artwork centres, behind the footswitch. */
constexpr float switchY = 152.0f;

juce::Image canvas (int width, int height, float scale)
{
    return { juce::Image::ARGB, juce::roundToInt (static_cast<float> (width) * scale), juce::roundToInt (static_cast<float> (height) * scale), true, juce::SoftwareImageType() };
}

/** Calls change (pixel, x, y) for every pixel. */
template <typename Change>
void eachPixel (juce::Image& image, Change&& change)
{
    juce::Image::BitmapData data (image, juce::Image::BitmapData::readWrite);
    for (int y = 0; y < data.height; ++y)
        for (int x = 0; x < data.width; ++x)
            change (*reinterpret_cast<juce::PixelARGB*> (data.getPixelPointer (x, y)), x, y);
}

void brighten (juce::PixelARGB& p, float amount)
{
    const auto a = static_cast<int> (p.getAlpha());
    const auto change = juce::roundToInt (amount * static_cast<float> (a));
    const auto moved = [&] (juce::uint8 v) { return static_cast<juce::uint8> (juce::jlimit (0, a, v + change)); };
    p.setARGB (p.getAlpha(), moved (p.getRed()), moved (p.getGreen()), moved (p.getBlue()));
}

/** Fine grain, like powder coating, with a little unevenness. */
void addTexture (juce::Image& image, float grain, float unevenness)
{
    const juce::SharedResourcePointer<Assets> assets;
    eachPixel (image, [&] (juce::PixelARGB& p, int x, int y)
    {
        if (p.getAlpha() > 0)
            brighten (p, grain * (assets->grain[Assets::index (x, y)] - 0.5f) + unevenness * (assets->blotches[Assets::index (x / 2, y / 2)] - 0.5f));
    });
}

void line (juce::Graphics& g, Point a, Point b, float width) { g.drawLine ({ a, b }, width); }

void curve (juce::Graphics& g, Point a, Point control, Point b, float width)
{
    juce::Path p;
    p.startNewSubPath (a);
    p.quadraticTo (control, b);
    g.strokePath (p, juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

juce::Path open (const std::vector<Point>& points)
{
    juce::Path p;
    p.startNewSubPath (points.front());
    for (size_t i = 1; i < points.size(); ++i)
        p.lineTo (points[i]);
    return p;
}

juce::Path closed (const std::vector<Point>& points)
{
    auto p = open (points);
    p.closeSubPath();
    return p;
}

juce::Path polygon (std::initializer_list<Point> points)
{
    return closed ({ points.begin(), points.end() });
}

//==============================================================================
// The prints. Each is one colour on the paint, as if screen printed, and rises from behind the footswitch.
struct Print
{
    juce::Graphics& g;
    Point c;        // the footswitch
    float w, h;     // the pedal
    juce::Colour ink, body;
    juce::Random random;

    Point at (float dx, float dy) const { return { c.x + dx, c.y + dy }; }
    float half() const { return w * 0.5f; }
    void solid (const juce::Path& p) { g.setColour (ink); g.fillPath (p); }
    void carve (const juce::Path& p) { g.setColour (body); g.fillPath (p); g.setColour (ink); }
};

/** Noise gate: a portcullis in a stone arch. */
void portcullis (Print& p)
{
    const auto width = juce::jmin (p.half() - 20.0f, 82.0f), foot = 40.0f, spring = -62.0f;
    const auto arch = [&] (float x, float rise)
    {
        juce::Path path;
        path.startNewSubPath (p.at (-x, foot));
        path.lineTo (p.at (-x, spring));
        path.quadraticTo (p.at (-x * 0.9f, spring - rise * 0.7f), p.at (0.0f, spring - rise));
        path.quadraticTo (p.at (x * 0.9f, spring - rise * 0.7f), p.at (x, spring));
        path.lineTo (p.at (x, foot));
        return path;
    };
    const auto inner = arch (width, 72.0f), outer = arch (width + 13.0f, 86.0f);
    p.g.setColour (p.ink);
    p.g.strokePath (inner, juce::PathStrokeType (2.0f));
    p.g.strokePath (outer, juce::PathStrokeType (1.4f));

    // The stones between them
    const auto length = inner.getLength(), outerLength = outer.getLength();
    for (int i = 1; i < 26; ++i)
    {
        const auto t = static_cast<float> (i) / 26.0f;
        line (p.g, inner.getPointAlongPath (t * length), outer.getPointAlongPath (t * outerLength), 1.2f);
    }

    p.g.saveState();
    p.g.reduceClipRegion (inner);
    const auto step = width / 3.5f;
    for (int i = -3; i <= 3; ++i)
    {
        const auto x = static_cast<float> (i) * step;
        p.g.fillRect (Box (4.6f, 200.0f).withCentre (p.at (x, -76.0f)));
        p.solid (polygon ({ p.at (x - 5.5f, 22.0f), p.at (x + 5.5f, 22.0f), p.at (x, 38.0f) }));
    }
    for (auto y : { -96.0f, -68.0f, -40.0f, -12.0f, 14.0f })
    {
        p.g.fillRect (Box (p.w, 3.6f).withCentre (p.at (0.0f, y)));
        for (int i = -3; i <= 3; ++i)
            p.g.fillEllipse (Box (8.0f, 8.0f).withCentre (p.at (static_cast<float> (i) * step, y)));
    }
    p.g.restoreState();
}

/** Sustain: a serpent eating its own tail, so it never ends. */
void ouroboros (Print& p)
{
    p.g.setColour (p.ink.withMultipliedAlpha (0.55f));
    for (int i = 0; i < 72; ++i)
    {
        const auto a = 2.0f * pi * static_cast<float> (i) / 72.0f;
        const auto from = 50.0f, to = i % 6 == 0 ? 190.0f : i % 2 == 0 ? 96.0f : 68.0f;
        if (std::cos (a) > -0.55f) // leaves room for the name
            line (p.g, p.c.getPointOnCircumference (from, a), p.c.getPointOnCircumference (to, a), 1.0f);
    }

    const auto radius = 39.0f, start = 0.42f, end = 2.0f * pi + 0.05f;
    juce::Path snake, inside;
    constexpr int steps = 90;
    const auto thickness = [] (float t) { return 1.0f + 6.4f * std::sqrt (juce::jmin (1.0f, t * 1.7f)); };
    for (int i = 0; i <= steps; ++i)
    {
        const auto t = static_cast<float> (i) / steps;
        const auto point = p.c.getPointOnCircumference (radius + thickness (t), start + t * (end - start));
        i == 0 ? snake.startNewSubPath (point) : snake.lineTo (point);
    }
    for (int i = steps; i >= 0; --i)
    {
        const auto t = static_cast<float> (i) / steps;
        snake.lineTo (p.c.getPointOnCircumference (radius - thickness (t), start + t * (end - start)));
    }
    snake.closeSubPath();
    p.solid (snake);

    // Scales
    p.g.setColour (p.body);
    for (int i = 4; i < 46; ++i)
    {
        const auto t = static_cast<float> (i) / 48.0f, a = start + t * (end - start), r = thickness (t) - 1.0f;
        curve (p.g, p.c.getPointOnCircumference (radius - r, a), p.c.getPointOnCircumference (radius, a + 0.11f), p.c.getPointOnCircumference (radius + r, a), 1.1f);
    }

    // Head, closing on the tail
    const auto to = [&] (float r, float a) { return p.c.getPointOnCircumference (r, a); };
    p.solid (polygon ({ to (radius - 8.0f, -0.08f), to (radius - 11.0f, 0.12f), to (radius - 6.0f, 0.42f), to (radius - 1.5f, 0.56f), to (radius - 0.5f, 0.34f),
                        to (radius + 1.0f, 0.60f), to (radius + 8.0f, 0.44f), to (radius + 13.0f, 0.14f), to (radius + 9.0f, -0.08f) }));
    p.g.setColour (p.body);
    p.g.fillEllipse (Box (4.0f, 4.0f).withCentre (to (radius + 6.0f, 0.2f)));
}

void branch (Print& p, Point from, float angle, float length, float width, int depth, float spread)
{
    const auto bend = angle + (p.random.nextFloat() - 0.5f) * 0.5f;
    const auto to = from.getPointOnCircumference (length, bend);
    curve (p.g, from, from.getPointOnCircumference (length * 0.55f, angle), to, width);
    if (depth == 0)
        return;
    const auto children = p.random.nextFloat() < 0.35f ? 3 : 2;
    for (int i = 0; i < children; ++i)
    {
        const auto side = children == 2 ? static_cast<float> (i) * 2.0f - 1.0f : static_cast<float> (i) - 1.0f;
        branch (p, to, bend + side * spread * (0.7f + 0.6f * p.random.nextFloat()), length * (0.68f + 0.2f * p.random.nextFloat()),
                juce::jmax (0.8f, width * 0.64f), depth - 1, spread);
    }
}

/** Octave: a dead tree, with roots that go down as far as its branches go up. */
void deadTree (Print& p)
{
    p.g.setColour (p.ink);
    const auto reach = juce::jmin (1.0f, p.half() / 105.0f);
    for (auto side : { -1.0f, 1.0f })
    {
        curve (p.g, p.at (side * 13.0f, 34.0f), p.at (side * 9.0f, 0.0f), p.at (side * 11.0f, -44.0f), 7.0f);
        branch (p, p.at (side * 11.0f, -42.0f), side * 0.42f, 30.0f, 7.0f * reach, 5, 0.42f);
        branch (p, p.at (side * 12.0f, -16.0f), side * 1.05f * reach, 34.0f * reach, 5.0f, 4, 0.40f);
        branch (p, p.at (side * 13.0f, 26.0f), side * 1.75f, 26.0f * reach, 5.0f, 4, 0.34f);
        branch (p, p.at (side * 12.0f, 32.0f), side * 2.25f, 15.0f * reach, 4.0f, 3, 0.38f);
    }
    p.g.fillRect (Box (14.0f, 60.0f).withCentre (p.at (0.0f, -12.0f)));
    p.g.setColour (p.body);
    for (auto x : { -9.0f, -3.0f, 4.0f, 10.0f })
        curve (p.g, p.at (x, -46.0f), p.at (x * 0.5f, -20.0f), p.at (x * 1.3f, 32.0f), 1.1f);
}

/** Overdrive: a black sun. */
void sun (Print& p)
{
    constexpr int rays = 16;
    for (int i = 0; i < rays; ++i)
    {
        const auto a = 2.0f * pi * static_cast<float> (i) / rays;
        if (std::cos (a) < -0.75f)
            continue;
        const auto length = i % 2 == 0 ? 150.0f : 120.0f;
        const auto down = std::cos (a) < -0.3f;
        const auto reach = down ? 78.0f : length;
        juce::Path ray;
        if (i % 2 == 0)
        {
            ray = polygon ({ p.c.getPointOnCircumference (40.0f, a - 0.15f), p.c.getPointOnCircumference (reach, a), p.c.getPointOnCircumference (40.0f, a + 0.15f) });
        }
        else
        {
            constexpr int steps = 24;
            std::vector<Point> outline;
            for (auto side : { 1, -1 })
                for (int s = 0; s <= steps; ++s)
                {
                    const auto t = static_cast<float> (side > 0 ? s : steps - s) / steps;
                    const auto r = 40.0f + t * (reach - 40.0f);
                    outline.push_back (p.c.getPointOnCircumference (r, a + (7.0f * std::sin (t * 9.0f) + static_cast<float> (side) * 6.5f * (1.0f - t)) / r));
                }
            ray = closed (outline);
        }
        p.solid (ray);
        if (i % 2 == 0) // half of each straight ray in shadow
            p.carve (polygon ({ p.c.getPointOnCircumference (43.0f, a + 0.02f), p.c.getPointOnCircumference (reach - 8.0f, a + 0.002f), p.c.getPointOnCircumference (43.0f, a + 0.12f) }));
    }
    p.g.setColour (p.ink);
    p.g.drawEllipse (Box (74.0f, 74.0f).withCentre (p.c), 3.0f);
    p.g.drawEllipse (Box (66.0f, 66.0f).withCentre (p.c), 1.0f);
}

/** Fuzz: a goat's skull. The status light sits between its eyes. */
void goatSkull (Print& p)
{
    const auto wide = juce::jmin (1.0f, p.half() / 132.0f);
    for (auto side : { -1.0f, 1.0f })
    {
        const auto at = [&] (float x, float y) { return p.at (side * x * wide, y); };

        juce::Path horn;
        horn.startNewSubPath (at (8.0f, -56.0f));
        horn.cubicTo (at (20.0f, -128.0f), at (84.0f, -146.0f), at (110.0f, -112.0f));
        horn.cubicTo (at (134.0f, -78.0f), at (122.0f, -28.0f), at (84.0f, -14.0f));
        horn.cubicTo (at (106.0f, -38.0f), at (112.0f, -72.0f), at (92.0f, -92.0f));
        horn.cubicTo (at (72.0f, -108.0f), at (46.0f, -90.0f), at (34.0f, -46.0f));
        horn.closeSubPath();
        p.solid (horn);

        // Ridges along the horn
        juce::Path outer, inner;
        outer.startNewSubPath (at (8.0f, -56.0f));
        outer.cubicTo (at (20.0f, -128.0f), at (84.0f, -146.0f), at (110.0f, -112.0f));
        outer.cubicTo (at (134.0f, -78.0f), at (122.0f, -28.0f), at (84.0f, -14.0f));
        inner.startNewSubPath (at (34.0f, -46.0f));
        inner.cubicTo (at (46.0f, -90.0f), at (72.0f, -108.0f), at (92.0f, -92.0f));
        inner.cubicTo (at (112.0f, -72.0f), at (106.0f, -38.0f), at (84.0f, -14.0f));
        p.g.setColour (p.body);
        for (int i = 1; i < 24; ++i)
        {
            const auto t = static_cast<float> (i) / 25.0f;
            const auto a = outer.getPointAlongPath (t * outer.getLength()), b = inner.getPointAlongPath (t * inner.getLength());
            line (p.g, a, b + (a - b) * 0.25f, 1.6f);
        }

        // Ear, then half of the face
        p.solid (polygon ({ at (30.0f, -34.0f), at (74.0f, -40.0f), at (88.0f, -26.0f), at (62.0f, -20.0f), at (34.0f, -18.0f) }));
        p.carve (polygon ({ at (42.0f, -28.0f), at (70.0f, -33.0f), at (78.0f, -27.0f), at (58.0f, -24.0f) }));
        juce::Path face;
        face.startNewSubPath (at (-1.0f, -60.0f));
        face.lineTo (at (30.0f, -52.0f));
        face.lineTo (at (42.0f, -30.0f));
        face.lineTo (at (36.0f, -8.0f));
        face.lineTo (at (30.0f, 14.0f));
        face.lineTo (at (24.0f, 36.0f));
        face.lineTo (at (10.0f, 44.0f));
        face.lineTo (at (-1.0f, 40.0f));
        face.closeSubPath();
        p.solid (face);
        p.carve (polygon ({ at (12.0f, -40.0f), at (28.0f, -46.0f), at (36.0f, -31.0f), at (28.0f, -20.0f), at (15.0f, -26.0f) })); // eye
        p.carve (polygon ({ at (3.0f, 27.0f), at (11.0f, 30.0f), at (6.0f, 40.0f) }));
        p.g.setColour (p.body);
        for (int i = 0; i < 5; ++i)
            line (p.g, at (38.0f - static_cast<float> (i) * 1.8f, -14.0f + static_cast<float> (i) * 8.0f), at (29.0f, -12.0f + static_cast<float> (i) * 8.0f), 1.2f);
    }
}

/** Modulation: the phases of the moon over a rippling sea. The footswitch is the full moon. */
void moons (Print& p)
{
    const auto step = juce::jmin (1.0f, (p.half() - 16.0f) / 96.0f);
    p.g.setColour (p.ink);
    for (int i = 0; i < 40; ++i)
    {
        const auto a = 2.0f * pi * static_cast<float> (i) / 40.0f;
        if (std::cos (a) > -0.2f)
            line (p.g, p.c.getPointOnCircumference (37.0f, a), p.c.getPointOnCircumference (i % 2 == 0 ? 47.0f : 42.0f, a), 1.4f);
    }
    for (auto side : { -1.0f, 1.0f })
        for (int i = 0; i < 3; ++i)
        {
            const auto radius = std::array { 15.0f, 12.5f, 10.0f }[static_cast<size_t> (i)] * juce::jmax (0.55f, step);
            const auto dark = std::array { 0.55f, 1.0f, 1.55f }[static_cast<size_t> (i)];
            const auto centre = p.at (side * std::array { 55.0f, 78.0f, 97.0f }[static_cast<size_t> (i)] * step, -8.0f - 13.0f * static_cast<float> (i * i));

            // Lit on the side that faces the full moon: a half circle, bounded by a flatter or fuller curve.
            juce::Path lit;
            constexpr int steps = 24;
            for (int s = 0; s <= steps; ++s)
            {
                const auto a = pi * static_cast<float> (s) / steps;
                const auto point = centre + Point (-side * radius * std::sin (a), -radius * std::cos (a));
                s == 0 ? lit.startNewSubPath (point) : lit.lineTo (point);
            }
            for (int s = steps; s >= 0; --s)
            {
                const auto a = pi * static_cast<float> (s) / steps;
                lit.lineTo (centre + Point (side * radius * (1.0f - dark) * std::sin (a), -radius * std::cos (a)));
            }
            p.solid (lit);
            p.g.drawEllipse (Box (2.0f * radius, 2.0f * radius).withCentre (centre), 1.2f);
        }

    for (int row = 0; row < 6; ++row)
    {
        const auto y = 10.0f + static_cast<float> (row) * 6.0f;
        std::vector<Point> wave;
        for (auto x = 8.0f; x <= p.w - 8.0f; x += 2.0f)
        {
            wave.emplace_back (x, p.c.y + y + (1.0f + 0.35f * static_cast<float> (row)) * std::sin (x * (0.20f - 0.018f * static_cast<float> (row)) + static_cast<float> (row) * 1.9f));
        }
        p.g.strokePath (open (wave), juce::PathStrokeType (1.5f));
    }

    for (int i = 0; i < 40; ++i)
    {
        const auto size = 1.0f + 1.8f * p.random.nextFloat();
        p.g.fillEllipse (Box (size, size).withCentre ({ 10.0f + p.random.nextFloat() * (p.w - 20.0f), 10.0f + p.random.nextFloat() * 90.0f }));
    }
}

/** Super freeze: icicles above, crystals below. */
void ice (Print& p)
{
    p.g.setColour (p.ink);
    auto x = 8.0f;
    while (x < p.w - 8.0f)
    {
        const auto width = 7.0f + 12.0f * p.random.nextFloat();
        const auto edge = std::abs (x + width * 0.5f - p.half()) / p.half();
        const auto length = (26.0f + 70.0f * p.random.nextFloat()) * (0.6f + 0.9f * edge);
        const auto right = juce::jmin (x + width, p.w - 8.0f), tip = 0.5f * (x + right) + 2.0f * p.random.nextFloat();
        p.g.strokePath (polygon ({ { x, 8.0f }, { right, 8.0f }, { tip, 8.0f + length } }), juce::PathStrokeType (1.3f));
        p.solid (polygon ({ { x + 0.55f * (right - x), 8.0f }, { right, 8.0f }, { tip, 8.0f + length } }));
        x = right;
    }

    // Crystals fan out from the ground between and beside the footswitches.
    for (int i = -7; i <= 7; ++i)
    {
        const auto position = static_cast<float> (i) / 7.0f;
        const auto root = p.at (position * (p.half() - 24.0f), 42.0f);
        const auto angle = position * 0.75f + 0.25f * (p.random.nextFloat() - 0.5f);
        const auto length = (std::abs (i) % 3 == 0 ? 74.0f : 44.0f) + 16.0f * p.random.nextFloat();
        const auto thick = 5.0f + 3.0f * p.random.nextFloat();
        const auto side = Point (std::cos (angle), std::sin (angle)) * thick;
        const auto shoulder = root.getPointOnCircumference (length * 0.78f, angle), tip = root.getPointOnCircumference (length, angle);
        const auto crystal = polygon ({ root - side * 0.6f, shoulder - side, tip, shoulder + side, root + side * 0.6f });
        p.carve (crystal);
        p.g.strokePath (crystal, juce::PathStrokeType (1.4f));
        p.solid (polygon ({ root, shoulder + side * 0.15f, tip, shoulder + side, root + side * 0.6f }));
    }
}

/** Freeze: a single snowflake. */
void snowflake (Print& p)
{
    p.g.setColour (p.ink);
    const auto size = juce::jmin (1.0f, p.half() / 92.0f);
    const auto centre = p.at (0.0f, -34.0f);
    for (int arm = 0; arm < 6; ++arm)
    {
        const auto a = pi / 3.0f * static_cast<float> (arm);
        line (p.g, centre, centre.getPointOnCircumference (104.0f * size, a), 3.2f);
        for (int i = 1; i <= 7; ++i)
        {
            const auto root = centre.getPointOnCircumference ((14.0f + 12.0f * static_cast<float> (i)) * size, a);
            const auto length = std::array { 14.0f, 25.0f, 17.0f, 33.0f, 24.0f, 17.0f, 10.0f }[static_cast<size_t> (i - 1)] * size;
            for (auto side : { -1.0f, 1.0f })
            {
                const auto tip = root.getPointOnCircumference (length, a + side * pi / 3.0f);
                line (p.g, root, tip, i == 4 ? 2.6f : 1.8f);
                if (i == 2 || i == 4)
                    p.solid (polygon ({ tip.getPointOnCircumference (5.0f, a), tip.getPointOnCircumference (3.0f, a + pi / 2.0f),
                                        tip.getPointOnCircumference (5.0f, a + pi), tip.getPointOnCircumference (3.0f, a - pi / 2.0f) }));
            }
        }
    }
    for (auto r : { 14.0f, 22.0f })
    {
        juce::Path hexagon;
        hexagon.addPolygon (centre, 6, r * size, 0.0f);
        p.g.strokePath (hexagon, juce::PathStrokeType (1.8f));
    }
}

/** Delay: a churchyard cross, repeating into the distance. */
void graves (Print& p)
{
    p.g.setColour (p.ink);
    for (int i = 0; i < 9; ++i) // the ground
    {
        const auto y = 12.0f + 3.6f * static_cast<float> (i);
        curve (p.g, { 8.0f, p.c.y + y + 5.0f }, { p.c.x, p.c.y + y - 9.0f }, { p.w - 8.0f, p.c.y + y + 5.0f }, 0.8f + 0.12f * static_cast<float> (i));
    }

    const auto step = juce::jmin (1.0f, (p.half() - 12.0f) / 126.0f);
    for (int i = 5; i >= 0; --i)
        for (auto side : { -1.0f, 1.0f })
        {
            const auto depth = static_cast<float> (i);
            const auto size = std::pow (0.76f, depth);
            const auto x = side * (53.0f + 78.0f * (1.0f - std::pow (0.74f, depth)) / 0.84f) * step;
            const auto foot = 34.0f - 5.0f * depth, height = 86.0f * size, thick = 11.0f * size * juce::jmax (0.6f, step), arm = 21.0f * size * juce::jmax (0.6f, step);
            juce::Path cross;
            const auto cx = p.c.x + x, bottom = p.c.y + foot, top = bottom - height, bar = top + height * 0.24f;
            cross.addRectangle (cx - thick * 0.5f, top, thick, height);
            cross.addRectangle (cx - arm, bar, 2.0f * arm, thick);
            p.g.setColour (p.body);
            p.g.strokePath (cross, juce::PathStrokeType (3.0f));
            p.g.setColour (p.ink.withMultipliedAlpha (1.0f - 0.13f * depth));
            juce::Path ring;
            ring.addEllipse (Box (1.5f * arm, 1.5f * arm).withCentre ({ cx, bar + thick * 0.5f }));
            p.g.strokePath (ring, juce::PathStrokeType (2.6f * size));
            p.g.fillPath (cross, juce::AffineTransform());

            p.g.setColour (p.body); // the side away from the light
            line (p.g, { cx + side * thick * 0.22f, bar + thick * 1.4f }, { cx + side * thick * 0.22f, bottom }, 1.2f * size + 0.4f);
        }
}

/** Reverb: a cathedral under the stars, with the footswitch in its rose window. */
void cathedral (Print& p)
{
    p.g.setColour (p.ink);
    for (int i = 0; i < 90; ++i)
    {
        const auto size = 0.8f + 1.8f * p.random.nextFloat() * p.random.nextFloat();
        p.g.fillEllipse (Box (size, size).withCentre ({ 8.0f + p.random.nextFloat() * (p.w - 16.0f), 8.0f + p.random.nextFloat() * 110.0f }));
    }

    const auto wide = juce::jmin (1.0f, p.half() / 108.0f);
    const auto lowered = [&p] (float amount) { p.g.addTransform (juce::AffineTransform::scale (1.0f, amount, p.c.x, p.c.y + 40.0f)); }; // to clear the knobs
    p.g.saveState();
    lowered (0.80f);
    const auto gothic = [&] (float x, float foot, float width, float height)
    {
        juce::Path window;
        window.startNewSubPath (p.at (x - width, foot));
        window.lineTo (p.at (x - width, foot - height));
        window.quadraticTo (p.at (x - width * 0.8f, foot - height - width * 1.4f), p.at (x, foot - height - width * 2.0f));
        window.quadraticTo (p.at (x + width * 0.8f, foot - height - width * 1.4f), p.at (x + width, foot - height));
        window.lineTo (p.at (x + width, foot));
        window.closeSubPath();
        return window;
    };

    // Nave
    const auto gable = polygon ({ p.at (-56.0f * wide, 40.0f), p.at (-56.0f * wide, -36.0f), p.at (0.0f, -104.0f), p.at (56.0f * wide, -36.0f), p.at (56.0f * wide, 40.0f) });
    p.carve (gable);
    p.g.strokePath (gable, juce::PathStrokeType (2.2f));
    line (p.g, p.at (0.0f, -104.0f), p.at (0.0f, -126.0f), 2.2f);
    line (p.g, p.at (-6.0f, -118.0f), p.at (6.0f, -118.0f), 2.2f);
    p.g.restoreState();

    p.g.saveState();
    lowered (0.68f);
    for (auto side : { -1.0f, 1.0f })
    {
        const auto x = side * 80.0f * wide, width = 21.0f * wide;
        const auto tower = polygon ({ p.at (x - width, 40.0f), p.at (x - width, -66.0f), p.at (x, -142.0f), p.at (x + width, -66.0f), p.at (x + width, 40.0f) });
        p.solid (tower);
        for (auto e : { -1.0f, 1.0f }) // pinnacles
            p.solid (polygon ({ p.at (x + e * width - 3.5f, -56.0f), p.at (x + e * width, -92.0f), p.at (x + e * width + 3.5f, -56.0f) }));
        for (auto e : { -0.45f, 0.45f })
        {
            p.carve (gothic (x + e * width, -26.0f, 5.0f * wide, 22.0f));
            p.carve (gothic (x + e * width, 22.0f, 5.0f * wide, 24.0f));
        }
        p.g.setColour (p.body);
        for (auto y : { -66.0f, -20.0f, 28.0f })
            line (p.g, p.at (x - width, y), p.at (x + width, y), 1.4f);
        for (int i = 0; i < 6; ++i)
            line (p.g, p.at (x, -132.0f + static_cast<float> (i) * 11.0f), p.at (x + width * 0.13f * static_cast<float> (i + 1), -126.0f + static_cast<float> (i) * 11.0f), 1.0f);
    }

    p.g.restoreState();

    // Rose window
    p.g.setColour (p.ink);
    for (auto r : { 29.0f, 41.0f })
        p.g.drawEllipse (Box (2.0f * r, 2.0f * r).withCentre (p.c), 2.0f);
    for (int i = 0; i < 16; ++i)
    {
        const auto a = 2.0f * pi * static_cast<float> (i) / 16.0f;
        line (p.g, p.c.getPointOnCircumference (29.0f, a), p.c.getPointOnCircumference (41.0f, a), 1.5f);
        p.g.drawEllipse (Box (8.0f, 8.0f).withCentre (p.c.getPointOnCircumference (35.0f, a + pi / 16.0f)), 1.2f);
    }
}

void print (Print& p, Unit unit)
{
    switch (unit)
    {
        case Unit::gate:        portcullis (p); break;
        case Unit::sustain:     ouroboros (p); break;
        case Unit::octave:      deadTree (p); break;
        case Unit::overdrive:   sun (p); break;
        case Unit::fuzz:        goatSkull (p); break;
        case Unit::modulation:  moons (p); break;
        case Unit::superFreeze: ice (p); break;
        case Unit::freeze:      snowflake (p); break;
        case Unit::delay:       graves (p); break;
        case Unit::reverb:      cathedral (p); break;
        case Unit::amp:         break;
    }
}

//==============================================================================
/** A cast box with its front edge in view, chipped where it's been kicked around. */
juce::Image paintBox (int width, int height, float scale, juce::Colour body, juce::int64 seed)
{
    auto image = canvas (width, height, scale);
    const auto r = Box (static_cast<float> (width), static_cast<float> (height)).reduced (1.0f);
    const auto top = r.withTrimmedBottom (5.0f);
    juce::Random random (seed);
    {
        juce::Graphics g (image);
        g.addTransform (juce::AffineTransform::scale (scale));
        g.setColour (body.darker (1.4f));
        g.fillRoundedRectangle (r, 11.0f);
        g.setGradientFill ({ body.brighter (0.10f), top.getTopLeft(), body.darker (0.35f), top.getBottomRight(), false });
        g.fillRoundedRectangle (top, 11.0f);

        // Light from above catches the upper edge.
        g.setGradientFill ({ juce::Colours::white.withAlpha (0.30f), 0.0f, top.getY(), juce::Colours::white.withAlpha (0.02f), 0.0f, top.getY() + 60.0f, false });
        g.drawRoundedRectangle (top.reduced (1.2f), 10.0f, 1.3f);

        // Chips, mostly along the edges and corners, down to the metal
        juce::Path edge;
        edge.addRoundedRectangle (top.reduced (0.8f), 10.0f);
        const auto length = edge.getLength();
        const auto chips = juce::roundToInt (length / 16.0f);
        for (int i = 0; i < chips; ++i)
        {
            const auto where = edge.getPointAlongPath (random.nextFloat() * length);
            const auto size = 0.8f + 3.4f * random.nextFloat() * random.nextFloat() * random.nextFloat();
            juce::Path chip;
            for (int k = 0; k < 6; ++k)
            {
                const auto point = where.getPointOnCircumference (size * (0.5f + 0.7f * random.nextFloat()), 2.0f * pi * static_cast<float> (k) / 6.0f);
                k == 0 ? chip.startNewSubPath (point) : chip.lineTo (point);
            }
            chip.closeSubPath();
            g.setColour (juce::Colour (0xffa8a299).withAlpha (0.35f + 0.5f * random.nextFloat()));
            g.fillPath (chip);
        }
        for (int i = 0; i < width / 28; ++i)
        {
            const Point from { random.nextFloat() * r.getWidth(), random.nextFloat() * r.getHeight() };
            g.setColour (juce::Colours::white.withAlpha (0.03f + 0.07f * random.nextFloat()));
            line (g, from, from.getPointOnCircumference (6.0f + 26.0f * random.nextFloat(), 0.6f + 1.2f * random.nextFloat()), 0.7f);
        }
    }
    addTexture (image, body.getPerceivedBrightness() > 0.5f ? 0.045f : 0.05f, 0.09f);
    return image;
}

void drawScrews (juce::Graphics& g, Box r)
{
    for (auto corner : { r.getTopLeft(), r.getTopRight(), r.getBottomLeft(), r.getBottomRight() })
    {
        const auto head = Box (8.0f, 8.0f).withCentre (corner);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillEllipse (head.expanded (1.2f));
        g.setGradientFill ({ juce::Colour (0xff8d887f), head.getTopLeft(), juce::Colour (0xff3b3835), head.getBottomRight(), false });
        g.fillEllipse (head);
        g.setColour (juce::Colours::black.withAlpha (0.75f));
        const auto turn = corner.x * 1.7f + corner.y;
        for (auto a : { turn, turn + pi / 2.0f })
            line (g, corner.getPointOnCircumference (2.6f, a), corner.getPointOnCircumference (2.6f, a + pi), 1.1f);
    }
}
} // namespace

//==============================================================================
juce::Font label (float height)  { return fontOf (juce::SharedResourcePointer<Assets>()->label, height); }
juce::Font title (float height)  { return fontOf (juce::SharedResourcePointer<Assets>()->title, height); }
juce::Font marker (float height) { return fontOf (juce::SharedResourcePointer<Assets>()->marker, height); }

Finish finishFor (Unit unit)
{
    using K = Finish::Knob;
    const auto c = [] (juce::uint32 argb) { return juce::Colour (argb); };
    switch (unit)
    {
        case Unit::gate:        return { c (0xff29292b), c (0xffd8d2c4), K::metal };
        case Unit::sustain:     return { c (0xff2a2119), c (0xffe2c793), K::ivory };
        case Unit::octave:      return { c (0xff241b33), c (0xffcdc1e4), K::black };
        case Unit::overdrive:   return { c (0xff2b3820), c (0xffe3dcb4), K::ivory };
        case Unit::fuzz:        return { c (0xff520f0c), c (0xffeadfca), K::black };
        case Unit::modulation:  return { c (0xff12302f), c (0xffbfdcd2), K::metal };
        case Unit::superFreeze: return { c (0xff122235), c (0xffb9def0), K::metal };
        case Unit::freeze:      return { c (0xffbfc8ca), ink, K::black };
        case Unit::delay:       return { c (0xff1a1816), c (0xffd29a4a), K::black };
        case Unit::reverb:      return { c (0xff15172b), c (0xffc9cddd), K::metal };
        case Unit::amp:         break;
    }
    return { panel, text, K::black };
}

void Picture::draw (juce::Graphics& g, juce::Rectangle<int> area, const std::function<juce::Image (int, int, float)>& paint, bool isMoving)
{
    // In quarter steps, so that resizing the window doesn't redraw it for every pixel.
    const auto wanted = juce::jlimit (1.0f, 3.0f, std::ceil (g.getInternalContext().getPhysicalPixelScaleFactor() * 4.0f - 0.02f) / 4.0f);
    if (image.isNull() || (! isMoving && size != juce::Point<int> (area.getWidth(), area.getHeight())) || ! juce::approximatelyEqual (scale, wanted))
    {
        size = { area.getWidth(), area.getHeight() };
        scale = wanted;
        image = juce::NativeImageType().convert (paint (size.x, size.y, scale));
    }
    g.setOpacity (1.0f);
    g.drawImage (image, area.toFloat());
}

juce::Image paintPedal (Unit unit, int width, int height, float scale, bool on)
{
    const auto finish = finishFor (unit);
    const auto isPale = finish.body.getPerceivedBrightness() > 0.5f;
    const auto body = on ? finish.body : finish.body.withMultipliedBrightness (0.82f);
    const auto seed = 40 + static_cast<juce::int64> (unit);
    auto image = paintBox (width, height, scale, body, seed);

    // The prints are drawn for a pedal this high.
    constexpr auto printHeight = 252.0f;
    const auto enlarged = static_cast<float> (height) / printHeight, printWidth = static_cast<float> (width) / enlarged;
    auto art = canvas (width, height, scale);
    {
        juce::Graphics g (art);
        g.addTransform (juce::AffineTransform::scale (scale * enlarged));
        juce::Path inside;
        inside.addRoundedRectangle (4.0f, 4.0f, printWidth - 8.0f, printHeight - 12.0f, 6.5f);
        g.reduceClipRegion (inside);
        Print p { g, { printWidth * 0.5f, switchY }, printWidth, printHeight, finish.print, body, juce::Random (seed) };
        print (p, unit);
    }

    // The print is worn, and quieter behind the labels and the name.
    const juce::SharedResourcePointer<Assets> assets;
    const auto strength = (on ? 0.80f : 0.34f) * (isPale ? 0.75f : 1.0f);
    eachPixel (art, [&] (juce::PixelARGB& p, int x, int y)
    {
        if (p.getAlpha() == 0)
            return;
        const auto wear = juce::jlimit (0.0f, 1.0f, (assets->blotches[Assets::index (x, y + 90)] - 0.24f) * 8.0f) * (0.82f + 0.18f * assets->grain[Assets::index (x, y)]);
        const auto designY = static_cast<float> (y) / (scale * enlarged);
        const auto quiet = juce::jmap (juce::jlimit (0.0f, 1.0f, (designY - 88.0f) / 30.0f), 0.42f, 1.0f)
                         * juce::jmap (juce::jlimit (0.0f, 1.0f, (designY - 186.0f) / 14.0f), 1.0f, 0.22f);
        p.multiplyAlpha (strength * wear * quiet);
    });

    juce::Graphics g (image);
    g.drawImageAt (art, 0, 0);
    g.addTransform (juce::AffineTransform::scale (scale));
    drawScrews (g, Box (static_cast<float> (width), static_cast<float> (height) - 5.0f).reduced (12.0f));
    return image;
}

juce::Image paintTuner (int width, int height, float scale)
{
    auto image = paintBox (width, height, scale, juce::Colour (0xffb9ae94), 7);
    juce::Graphics g (image);
    g.addTransform (juce::AffineTransform::scale (scale));
    drawScrews (g, Box (static_cast<float> (width), static_cast<float> (height) - 5.0f).reduced (10.0f));
    return image;
}

//==============================================================================
juce::Image paintAmp (int width, int height, float scale, bool on)
{
    const auto grille = ampGrille ({ width, height }), plate = ampPlate ({ width, height });
    const juce::SharedResourcePointer<Assets> assets;
    auto image = canvas (width, height, scale);
    const auto r = Box (static_cast<float> (width), static_cast<float> (height)).reduced (1.0f);
    {
        // Black vinyl
        juce::Graphics g (image);
        g.addTransform (juce::AffineTransform::scale (scale));
        g.setGradientFill ({ juce::Colour (0xff232122), r.getTopLeft(), juce::Colour (0xff100f10), r.getBottomLeft(), false });
        g.fillRoundedRectangle (r, 12.0f);
    }
    addTexture (image, 0.05f, 0.16f);

    juce::Graphics g (image);
    g.addTransform (juce::AffineTransform::scale (scale));
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawRoundedRectangle (r.reduced (1.0f), 11.0f, 1.2f);

    // Valves glowing behind a perforated grille
    const auto cage = grille.toFloat();
    g.saveState();
    g.reduceClipRegion (grille);
    g.fillAll (juce::Colour (0xff070505));
    for (int i = 0; i < numValves; ++i)
    {
        const auto x = cage.getX() + cage.getWidth() * (static_cast<float> (i) + 0.5f) / static_cast<float> (numValves);
        const auto isBig = i >= 1 && i <= 4;
        const auto room = cage.getWidth() / static_cast<float> (numValves);
        const auto glass = Box (juce::jmin (room * 0.8f, isBig ? 30.0f : 19.0f), isBig ? 78.0f : 52.0f).withCentre ({ x, cage.getBottom() - (isBig ? 30.0f : 18.0f) });
        if (on)
        {
            const Point heart { x, cage.getBottom() - 26.0f };
            const auto spread = juce::jmin (room * 1.3f, isBig ? 62.0f : 34.0f);
            juce::ColourGradient glow (juce::Colour (0xffff7a1e).withAlpha (isBig ? 0.85f : 0.6f), heart, juce::Colour (0x00b02000), heart.translated (spread, 0.0f), true);
            glow.addColour (0.35, juce::Colour (0xffd23a08).withAlpha (isBig ? 0.45f : 0.3f));
            g.setGradientFill (glow);
            g.fillEllipse (Box (2.0f * spread, 2.0f * spread).withCentre (heart));
        }
        g.setColour (juce::Colour (0xffcfd2d6).withAlpha (on ? 0.20f : 0.13f));
        g.fillRoundedRectangle (glass, glass.getWidth() * 0.45f);
        g.setColour (juce::Colour (0xff2b2a2c)); // the plates inside it
        g.fillRect (glass.reduced (glass.getWidth() * 0.24f, 0.0f).withTrimmedTop (15.0f));
        if (on)
        {
            g.setColour (juce::Colour (0xffffc46b));
            g.fillRect (Box (glass.getWidth() * 0.16f, glass.getHeight()).withCentre (glass.getCentre().translated (0.0f, 20.0f)));
        }
    }

    juce::Path mesh;
    mesh.setUsingNonZeroWinding (false);
    mesh.addRectangle (cage);
    int row = 0;
    for (auto y = cage.getY() + 3.0f; y < cage.getBottom(); y += 5.6f, ++row)
        for (auto x = cage.getX() + (row % 2 == 0 ? 3.5f : 6.75f); x < cage.getRight(); x += 6.5f)
            mesh.addEllipse (Box (4.9f, 4.9f).withCentre ({ x, y }));
    g.setGradientFill ({ juce::Colour (0xff35333a), cage.getTopLeft(), juce::Colour (0xff17161a), cage.getBottomLeft(), false });
    g.fillPath (mesh);
    g.restoreState();
    g.setColour (juce::Colour (0xffb9b5ad));
    g.drawRoundedRectangle (cage, 2.0f, 2.0f);

    // Brushed aluminium
    auto metal = canvas (plate.getWidth(), plate.getHeight(), scale);
    {
        juce::Graphics m (metal);
        m.addTransform (juce::AffineTransform::scale (scale));
        const auto b = Box (static_cast<float> (plate.getWidth()), static_cast<float> (plate.getHeight()));
        juce::ColourGradient shine (juce::Colour (0xff8f8d89), 0.0f, 0.0f, juce::Colour (0xff97948f), b.getRight(), b.getBottom(), false);
        shine.addColour (0.3, juce::Colour (0xffc9c6c0));
        shine.addColour (0.55, juce::Colour (0xffa5a29d));
        shine.addColour (0.8, juce::Colour (0xffc2bfb8));
        m.setGradientFill (shine);
        m.fillRoundedRectangle (b, 4.0f);
    }
    eachPixel (metal, [&] (juce::PixelARGB& p, int x, int y)
    {
        if (p.getAlpha() > 0)
        {
            // Long streaks that run into each other
            const auto streak = [&] (int length, int offset)
            {
                const auto t = static_cast<float> (x % length) / static_cast<float> (length);
                const auto from = assets->grain[Assets::index (x / length, y + offset)], to = assets->grain[Assets::index (x / length + 1, y + offset)];
                return from + t * (to - from) - 0.5f;
            };
            brighten (p, 0.09f * streak (90, 0) + 0.06f * streak (23, 31));
        }
    });
    g.drawImage (metal, plate.toFloat());
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.drawRoundedRectangle (plate.toFloat(), 4.0f, 1.2f);

    // Metal corners
    for (int i = 0; i < 4; ++i)
    {
        const auto left = i % 2 == 0, upper = i < 2;
        const Point corner { left ? r.getX() : r.getRight(), upper ? r.getY() : r.getBottom() };
        const auto sx = left ? 1.0f : -1.0f, sy = upper ? 1.0f : -1.0f;
        g.saveState();
        juce::Path body;
        body.addRoundedRectangle (r, 12.0f);
        g.reduceClipRegion (body);
        const auto cap = polygon ({ corner, corner.translated (sx * 26.0f, 0.0f), corner.translated (sx * 9.0f, sy * 9.0f), corner.translated (0.0f, sy * 26.0f) });
        g.setGradientFill ({ juce::Colour (0xffd8d4cc), corner, juce::Colour (0xff57544f), corner.translated (sx * 20.0f, sy * 20.0f), false });
        g.fillPath (cap);
        g.restoreState();
    }
    return image;
}

juce::Image paintFloor (int width, int height, juce::Rectangle<int> board, juce::Rectangle<int> shelf, std::initializer_list<juce::Rectangle<int>> panels)
{
    const juce::SharedResourcePointer<Assets> assets;
    auto image = canvas (width, height, 1.0f);
    const auto w = static_cast<float> (width), h = static_cast<float> (height);
    {
        // A worn rug, as on most of these stages
        juce::Graphics g (image);
        g.fillAll (juce::Colour (0xff2a0f0e));
        const auto diamond = [] (Point c, float rx, float ry) { return polygon ({ c.translated (0.0f, -ry), c.translated (rx, 0.0f), c.translated (0.0f, ry), c.translated (-rx, 0.0f) }); };
        for (int row = -1; row < height / 56 + 2; ++row)
            for (int column = -1; column < width / 100 + 2; ++column)
            {
                const Point c { 50.0f + 100.0f * static_cast<float> (column) + (row % 2 == 0 ? 0.0f : 50.0f), 28.0f + 56.0f * static_cast<float> (row) };
                const auto isDark = (row + column) % 2 == 0;
                g.setColour (isDark ? juce::Colour (0xff131a26) : juce::Colour (0xff43140f));
                g.fillPath (diamond (c, 44.0f, 48.0f));
                g.setColour (juce::Colour (0xff8a6a40));
                g.strokePath (diamond (c, 44.0f, 48.0f), juce::PathStrokeType (1.6f));
                g.strokePath (diamond (c, 32.0f, 35.0f), juce::PathStrokeType (1.0f));
                g.setColour (isDark ? juce::Colour (0xff5a1a12) : juce::Colour (0xff1b2433));
                g.fillPath (diamond (c, 20.0f, 22.0f));
                g.setColour (juce::Colour (0xffa58c62));
                for (int k = 0; k < 8; ++k)
                    line (g, c, c.getPointOnCircumference (k % 2 == 0 ? 13.0f : 8.0f, pi * static_cast<float> (k) / 4.0f), 1.6f);
            }
    }
    eachPixel (image, [&] (juce::PixelARGB& p, int x, int y)
    {
        const auto weave = ((x / 2 + y) & 1) == 0 ? 0.0f : -0.035f;
        brighten (p, weave + 0.05f * (assets->grain[Assets::index (x, y)] - 0.5f) + 0.10f * (assets->blotches[Assets::index (x / 3, y / 3)] - 0.5f));
    });

    juce::Graphics g (image);
    g.fillAll (juce::Colour (0xff080506).withAlpha (0.70f));

    // Dim stage light: red from the left, violet from the right, dark in the corners
    const auto glow = [&] (Point centre, float radius, juce::Colour colour)
    {
        g.setGradientFill ({ colour, centre, colour.withAlpha (0.0f), centre.translated (radius, 0.0f), true });
        g.fillRect (0.0f, 0.0f, w, h);
    };
    glow ({ w * 0.18f, 0.0f }, w * 0.45f, juce::Colour (0x40a01c10));
    glow ({ w * 0.88f, h }, w * 0.45f, juce::Colour (0x383c1c78));
    juce::ColourGradient vignette (juce::Colours::transparentBlack, w * 0.5f, h * 0.5f, juce::Colours::black.withAlpha (0.65f), 0.0f, 0.0f, true);
    vignette.addColour (0.6, juce::Colours::transparentBlack);
    g.setGradientFill (vignette);
    g.fillRect (0.0f, 0.0f, w, h);

    // In shadow where the messages go
    for (const auto& [dark, clear] : { std::pair { 40.0f, 74.0f }, std::pair { h - 48.0f, h - 74.0f } })
    {
        g.setGradientFill ({ juce::Colours::black.withAlpha (0.6f), 0.0f, dark, juce::Colours::transparentBlack, 0.0f, clear, false });
        g.fillRect (0.0f, dark < clear ? 0.0f : clear, w, dark < clear ? clear : h - clear);
    }

    // The board: black rails with the rug showing between them
    const auto b = board.toFloat();
    juce::Path frame;
    frame.addRoundedRectangle (b, 8.0f);
    juce::DropShadow (juce::Colours::black, 18, { 0, 6 }).drawForPath (g, frame);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillPath (frame);
    constexpr int rails = 8;
    const auto pitch = b.getHeight() / rails;
    for (int i = 0; i < rails; ++i)
    {
        const auto rail = Box (b.getX(), b.getY() + pitch * static_cast<float> (i) + 5.0f, b.getWidth(), pitch - 10.0f);
        g.setGradientFill ({ juce::Colour (0xff2c2a2b), rail.getTopLeft(), juce::Colour (0xff121112), rail.getBottomLeft(), false });
        g.fillRect (rail);
    }
    g.setColour (juce::Colour (0xff3a3738));
    g.drawRoundedRectangle (b.reduced (1.0f), 7.0f, 2.0f);

    // The shelf: a plank with a lip along its front
    const auto plank = shelf.toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.fillRoundedRectangle (plank, 6.0f);
    const auto lip = plank.withTrimmedTop (plank.getHeight() - 7.0f);
    g.setGradientFill ({ juce::Colour (0xff5a4433), lip.getTopLeft(), juce::Colour (0xff20160f), lip.getBottomLeft(), false });
    g.fillRoundedRectangle (lip, 2.0f);
    g.setColour (juce::Colour (0xff3a3738));
    g.drawRoundedRectangle (plank.reduced (0.5f), 6.0f, 1.0f);

    for (const auto& area : panels)
    {
        auto face = paintBox (area.getWidth(), area.getHeight(), 1.0f, juce::Colour (0xff1c1a1c), area.getX());
        juce::Graphics f (face);
        drawScrews (f, Box (static_cast<float> (area.getWidth()), static_cast<float> (area.getHeight()) - 5.0f).reduced (11.0f));
        juce::Path shape;
        shape.addRoundedRectangle (area.toFloat(), 10.0f);
        juce::DropShadow (juce::Colours::black, 14, { 0, 4 }).drawForPath (g, shape);
        g.drawImageAt (face, area.getX(), area.getY());
    }
    return image;
}

//==============================================================================
void drawKnob (juce::Graphics& g, Box area, float angle, Finish::Knob kind, bool focused)
{
    const auto centre = area.getCentre();
    const auto size = juce::jmin (area.getWidth(), area.getHeight()), radius = size * 0.5f;

    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (area.withSizeKeepingCentre (size * 1.04f, size * 1.04f).translated (0.0f, size * 0.06f));

    // A fluted skirt that turns with the knob
    juce::Path skirt;
    constexpr int points = 72;
    for (int i = 0; i < points; ++i)
    {
        const auto a = 2.0f * pi * static_cast<float> (i) / points;
        const auto point = centre.getPointOnCircumference (radius * (0.965f + 0.035f * std::cos (18.0f * a)), a + angle);
        i == 0 ? skirt.startNewSubPath (point) : skirt.lineTo (point);
    }
    skirt.closeSubPath();
    const auto isIvory = kind == Finish::Knob::ivory;
    g.setGradientFill ({ juce::Colour (isIvory ? 0xffe9dcbc : 0xff4a474a), centre.translated (-radius, -radius),
                         juce::Colour (isIvory ? 0xff7d6f52 : 0xff050505), centre.translated (radius * 0.7f, radius), false });
    g.fillPath (skirt);

    const auto cap = Box (size, size).withCentre (centre).reduced (size * 0.13f);
    if (kind == Finish::Knob::metal)
    {
        juce::ColourGradient spun (juce::Colour (0xffe8e5df), cap.getTopLeft(), juce::Colour (0xff6d6a67), cap.getBottomRight(), false);
        spun.addColour (0.5, juce::Colour (0xffa8a5a0));
        g.setGradientFill (spun);
        g.fillEllipse (cap);
        g.setColour (juce::Colours::black.withAlpha (0.12f));
        for (auto inset : { 0.12f, 0.24f, 0.36f })
            g.drawEllipse (cap.reduced (cap.getWidth() * inset), 0.8f);
    }
    else
    {
        g.setGradientFill ({ juce::Colour (isIvory ? 0xfff0e6cc : 0xff363336), cap.getTopLeft(), juce::Colour (isIvory ? 0xffb8a884 : 0xff131213), cap.getBottomRight(), false });
        g.fillEllipse (cap);
    }
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.drawEllipse (cap, 1.0f);

    g.setColour (kind == Finish::Knob::black ? juce::Colour (0xfff3ecdc) : juce::Colour (0xff120f0d));
    line (g, centre.getPointOnCircumference (radius * 0.22f, angle), centre.getPointOnCircumference (radius * 0.92f, angle), juce::jmax (2.4f, size * 0.065f));

    if (focused)
    {
        g.setColour (amber);
        g.drawEllipse (Box (size, size).withCentre (centre).expanded (1.0f), 2.0f);
    }
}

void drawStomp (juce::Graphics& g, Box area, bool focused, bool highlighted, bool down)
{
    const auto centre = area.getCentre();
    const auto size = juce::jmin (area.getWidth(), area.getHeight()) * 0.74f;
    const auto disc = [&] (float s) { return Box (s, s).withCentre (centre); };

    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillEllipse (disc (size * 1.06f).translated (0.0f, size * 0.05f));

    // Washer, nut, then the button
    juce::ColourGradient washer (juce::Colour (0xffc9c5bd), centre.translated (-size * 0.4f, -size * 0.4f), juce::Colour (0xff55524e), centre.translated (size * 0.4f, size * 0.4f), false);
    g.setGradientFill (washer);
    g.fillEllipse (disc (size));
    juce::Path nut;
    nut.addPolygon (centre, 6, size * 0.47f, 0.26f);
    g.setGradientFill ({ juce::Colour (0xff9b978f), centre.translated (0.0f, -size * 0.45f), juce::Colour (0xff3d3b38), centre.translated (0.0f, size * 0.45f), false });
    g.fillPath (nut);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.strokePath (nut, juce::PathStrokeType (1.0f));

    const auto button = disc (size * (down ? 0.60f : 0.66f));
    juce::ColourGradient dome (juce::Colour (highlighted ? 0xffffffff : 0xfff1eee8), button.getCentre().translated (-button.getWidth() * 0.18f, -button.getHeight() * 0.22f),
                               juce::Colour (down ? 0xff4d4a47 : 0xff66625d), button.getBottomRight(), true);
    dome.addColour (0.45, juce::Colour (highlighted ? 0xffd2cec7 : 0xffb9b5ae));
    g.setGradientFill (dome);
    g.fillEllipse (button);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawEllipse (button, 1.2f);
    if (focused)
    {
        g.setColour (amber);
        g.drawEllipse (disc (size + 3.0f), 2.0f);
    }
}

void drawGlow (juce::Graphics& g, Point centre)
{
    g.setGradientFill ({ red.withAlpha (0.75f), centre, red.withAlpha (0.0f), centre.translated (24.0f, 0.0f), true });
    g.fillEllipse (Box (48.0f, 48.0f).withCentre (centre));
}

void drawLight (juce::Graphics& g, Point centre, bool on)
{
    g.setGradientFill ({ juce::Colour (0xffb8b4ac), centre.translated (-6.0f, -6.0f), juce::Colour (0xff3a3836), centre.translated (6.0f, 6.0f), false });
    g.fillEllipse (Box (14.0f, 14.0f).withCentre (centre));
    const auto lens = Box (10.0f, 10.0f).withCentre (centre);
    g.setGradientFill (on ? juce::ColourGradient (juce::Colour (0xffffd9c8), centre, red, centre.translated (5.0f, 0.0f), true)
                          : juce::ColourGradient (juce::Colour (0xff4a1510), centre, juce::Colour (0xff1d0705), centre.translated (5.0f, 0.0f), true));
    g.fillEllipse (lens);
    g.setColour (juce::Colours::white.withAlpha (on ? 0.8f : 0.3f));
    g.fillEllipse (Box (2.6f, 2.0f).withCentre (centre.translated (-1.8f, -2.2f)));
}

void drawCable (juce::Graphics& g, const juce::Path& path)
{
    const auto stroke = [&] (float width, juce::Colour colour, float down = 0.0f)
    {
        g.setColour (colour);
        g.strokePath (path, juce::PathStrokeType (width, juce::PathStrokeType::curved), juce::AffineTransform::translation (0.0f, down));
    };
    stroke (12.0f, juce::Colours::black.withAlpha (0.55f), 3.0f);
    stroke (10.0f, juce::Colour (0xff3d140b));
    stroke (7.5f, juce::Colour (0xffa83c1c));
    stroke (2.0f, juce::Colour (0xffe08a5c).withAlpha (0.55f), -1.8f);
}

void drawPlug (juce::Graphics& g, Point centre)
{
    const auto r = Box (5.0f, 19.0f).withCentre (centre);
    g.setGradientFill ({ juce::Colour (0xffe0dcd3), r.getTopLeft(), juce::Colour (0xff57534f), r.getBottomLeft(), false });
    g.fillRoundedRectangle (r, 1.0f);
}

void drawArrow (juce::Graphics& g, Point centre, float angle)
{
    juce::Path arrow;
    arrow.startNewSubPath (-4.5f, -8.5f);
    arrow.lineTo (6.5f, 0.0f);
    arrow.lineTo (-4.5f, 8.5f);
    arrow.closeSubPath();
    arrow.applyTransform (juce::AffineTransform::rotation (angle).translated (centre));
    g.setColour (stage);
    g.strokePath (arrow, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved));
    g.setColour (juce::Colour (0xffffd9a0));
    g.fillPath (arrow);
}

void drawCross (juce::Graphics& g, Box area, bool highlighted)
{
    g.setColour (highlighted ? juce::Colour (0xff9c1f12) : stage);
    g.fillEllipse (area);
    g.setColour (bone.withAlpha (highlighted ? 1.0f : 0.7f));
    g.drawEllipse (area.reduced (0.6f), 1.2f);
    const auto x = area.reduced (area.getWidth() * 0.32f);
    line (g, x.getTopLeft(), x.getBottomRight(), 1.8f);
    line (g, x.getTopRight(), x.getBottomLeft(), 1.8f);
}

void drawTape (juce::Graphics& g, const juce::String& words, Point centre, float maxWidth, float degrees)
{
    const auto font = marker (14.0f);
    const auto width = juce::jmin (maxWidth, juce::GlyphArrangement::getStringWidth (font, words) + 22.0f), height = 19.0f;
    const juce::Graphics::ScopedSaveState state (g);
    g.addTransform (juce::AffineTransform::rotation (juce::degreesToRadians (degrees), centre.x, centre.y));

    const auto strip = Box (width, height).withCentre (centre);
    juce::Path torn;
    torn.startNewSubPath (strip.getTopLeft());
    torn.lineTo (strip.getTopRight());
    for (int i = 1; i < 6; ++i) // both ends torn off
        torn.lineTo (strip.getRight() - (i % 2 == 0 ? 0.0f : 2.4f), strip.getY() + height * static_cast<float> (i) / 6.0f);
    torn.lineTo (strip.getBottomRight());
    torn.lineTo (strip.getBottomLeft());
    for (int i = 5; i > 0; --i)
        torn.lineTo (strip.getX() + (i % 2 == 0 ? 0.0f : 2.4f), strip.getY() + height * static_cast<float> (i) / 6.0f);
    torn.closeSubPath();

    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillPath (torn, juce::AffineTransform::translation (0.8f, 1.6f));
    g.setGradientFill ({ juce::Colour (0xffece4cd), strip.getTopLeft(), juce::Colour (0xffd2c8ac), strip.getBottomLeft(), false });
    g.fillPath (torn);
    g.setColour (ink);
    g.setFont (font);
    g.drawFittedText (words, strip.toNearestInt().reduced (5, 0), juce::Justification::centred, 1, 0.6f);
}
} // namespace look
