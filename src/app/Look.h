#pragma once

#include "dsp/Engine.h"

#include <juce_gui_basics/juce_gui_basics.h>

/** How everything looks: colours, lettering, and the artwork, all of it drawn in code. */
namespace look
{
const juce::Colour stage { 0xff0c0a0b }, panel { 0xff1a181a }, text { 0xffe6dfcb }, dim { 0xff9d9588 };
const juce::Colour bone { 0xffd3c9b0 }, ink { 0xff17130f };
const juce::Colour amber { 0xffff9a2e }, red { 0xffff3b26 }, green { 0xff8fce6a };

/** Condensed lettering for labels and values, blackletter for names, and a marker pen for strips of tape. */
juce::Font label (float height);
juce::Font title (float height);
juce::Font marker (float height);

/** The paint, print and lettering of one pedal. */
struct Finish
{
    juce::Colour body, print;
    enum class Knob { black, metal, ivory } knob;
};
Finish finishFor (rack::Engine::Unit);

/** Keeps a finished drawing, so the artwork isn't drawn again every time a knob moves. */
class Picture
{
public:
    /** While something is on the move, the last drawing is stretched to fit instead of drawn afresh for every frame. */
    void draw (juce::Graphics&, juce::Rectangle<int> area, const std::function<juce::Image (int width, int height, float scale)>& paint, bool isMoving = false);

private:
    juce::Image image;
    juce::Point<int> size;
    float scale = 0.0f;
};

/** Pedals are this high, and as wide as there's room for. */
constexpr int pedalHeight = 314;
juce::Image paintPedal (rack::Engine::Unit, int width, int height, float scale, bool on);
juce::Image paintTuner (int width, int height, float scale);
constexpr int numValves = 6;
/** The parts of the amp that others need to find: the grille in front of the valves, and the plate with the knobs. */
inline juce::Rectangle<int> ampGrille (juce::Rectangle<int> amp) { return amp.reduced (12).withHeight (88); }
inline juce::Rectangle<int> ampPlate (juce::Rectangle<int> amp) { return amp.reduced (12).withTrimmedTop (96); }
juce::Image paintAmp (int width, int height, float scale, bool on);
/** The floor with a rug on it, and the empty board. */
juce::Image paintFloor (int width, int height, juce::Rectangle<int> board, juce::Rectangle<int> shelf, std::initializer_list<juce::Rectangle<int>> panels);

void drawKnob (juce::Graphics&, juce::Rectangle<float> area, float angle, Finish::Knob, bool focused);
void drawStomp (juce::Graphics&, juce::Rectangle<float> area, bool focused, bool highlighted, bool down);
void drawLight (juce::Graphics&, juce::Point<float> centre, bool on);
/** What a light throws onto the paint around it. */
void drawGlow (juce::Graphics&, juce::Point<float> centre);
/** A strip of tape with something written on it. */
void drawTape (juce::Graphics&, const juce::String&, juce::Point<float> centre, float maxWidth, float degrees);

/** The patch cable the signal runs through. */
void drawCable (juce::Graphics&, const juce::Path&);
void drawPlug (juce::Graphics&, juce::Point<float> centre);
/** Shows which way the signal goes. The angle is clockwise, from pointing right. */
void drawArrow (juce::Graphics&, juce::Point<float> centre, float angle);
/** A round button in the corner of something, with a cross on it. */
void drawCross (juce::Graphics&, juce::Rectangle<float> area, bool highlighted);

/** Holds on to the fonts and textures for as long as a window needs them. */
struct Assets;
class KeepAssets
{
public:
    KeepAssets();
    ~KeepAssets();

private:
    std::unique_ptr<juce::SharedResourcePointer<Assets>> assets;
};
} // namespace look
