// OCR Pedalboard - stompbox artwork: die-cast enclosures with their paint finishes, knobs, footswitches,
// LEDs, jacks, the wah treadle, the amp head and patch cables. All vector, so it stays sharp at any size.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "pedals/Pedals.h"

namespace ocrui::pedalart {

using fx::pedal::PedalInfo;
using fx::pedal::KnobStyle;
using fx::pedal::Finish;

juce::Colour paint(const PedalInfo&);
juce::Colour ink(const PedalInfo&);

// The die-cast box: shadow, bevelled edge, finish texture, specular highlight. `on` dims nothing - real pedals
// look the same on or off - but `selected` draws the OCR neon outline.
void enclosure(juce::Graphics&, juce::Rectangle<float> body, const PedalInfo&, bool selected, juce::Colour accent);
void sideJacks(juce::Graphics&, juce::Rectangle<float> body);

// value 0..1; angle range -135..+135 degrees
void knob(juce::Graphics&, juce::Point<float> centre, float radius, float value, KnobStyle, juce::Colour inkCol, juce::Colour paintCol);
void footswitch(juce::Graphics&, juce::Point<float> centre, float radius, bool pressed);
void led(juce::Graphics&, juce::Point<float> centre, float radius, bool on, juce::Colour colour);
void miniToggle(juce::Graphics&, juce::Rectangle<float> r, bool up);
void miniFader(juce::Graphics&, juce::Rectangle<float> track, float value, juce::Colour inkCol);
void treadle(juce::Graphics&, juce::Rectangle<float> r, float position);
void ampHead(juce::Graphics&, juce::Rectangle<float> body, const PedalInfo&, bool selected, juce::Colour accent);
void logo(juce::Graphics&, juce::Rectangle<float> r, const PedalInfo&);

// A patch cable between two jacks (sag = how far the cable droops / loops), with its plugs.
void cable(juce::Graphics&, juce::Point<float> a, juce::Point<float> b, juce::Point<float> ctrlA, juce::Point<float> ctrlB, juce::Colour jacket);

} // namespace ocrui::pedalart
