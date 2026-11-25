#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>

// Physical editor coordinates: identical framing, independent of content scaling.
namespace earoFrame
{
inline constexpr int margin = 16;
inline constexpr float radius = 26.0f;
inline void draw (juce::Graphics& g, juce::Rectangle<float> bounds)
{
    const juce::Colour cyan (0xff00e5ff);
    g.fillAll (juce::Colour (0xff02060c));
    const auto card = bounds.reduced ((float) margin);
    for (int i = 14; i >= 1; --i)
    {
        const float a = 0.07f * std::pow (1.0f - (float) i / 15.0f, 2.0f);
        g.setColour (cyan.withAlpha (a));
        g.drawRoundedRectangle (card.expanded ((float) i), radius + (float) i, 2.0f);
    }
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0b1a29), 0, card.getY(),
                                            juce::Colour (0xff07111b), 0, card.getBottom(), false));
    g.fillRoundedRectangle (card, radius);
    g.setColour (cyan.withAlpha (0.30f));
    g.drawRoundedRectangle (card.reduced (0.75f), radius, 1.5f);
}
inline void clipInterior (juce::Graphics& g, juce::Rectangle<float> bounds)
{
    juce::Path path;
    path.addRoundedRectangle (bounds.reduced ((float) margin + 1.5f), radius - 1.5f);
    g.reduceClipRegion (path);
}
}
