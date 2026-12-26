#include "visage.h"

#include "WebFonts.h"

namespace visage
{
EmbeddedFile fonts::Lato_Regular_ttf { "Lato-Regular.ttf" };

void Canvas::roundedArc (float x, float y, float diameter, float thickness, float centre, float length)
{
    const auto radius = (diameter - thickness) * 0.5f, middleX = x + diameter * 0.5f, middleY = y + diameter * 0.5f;
    const auto middle = centre + juce::MathConstants<float>::halfPi, half = juce::jmin (length, juce::MathConstants<float>::pi * 0.999f);
    juce::Path path;
    path.addCentredArc (middleX, middleY, radius, radius, 0.0f, middle - half, middle + half, true);
    g.strokePath (path, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

/** Visage places hinted glyphs in physical pixels: whole advances, no kerning, the baseline below the middle of a T. */
void Canvas::text (const juce::String& string, const Font& font, Font::Justification justification, float x, float y,
                   float textWidth, float textHeight)
{
    static const juce::FontOptions lato (juce::Typeface::createSystemTypefaceFor (WebFonts::LatoRegular_ttf,
                                                                                  (size_t) WebFonts::LatoRegular_ttfSize));
    constexpr auto capitalHeight = 1433.0f / 2000.0f, lineHeight = 1.2f;

    const auto scale = juce::jmax (0.1f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const auto size = std::round (font.size * scale);
    const juce::Font latoFont (lato.withPointHeight (size / scale));
    const juce::Font otherFont (juce::FontOptions {}.withPointHeight (size / scale));

    struct Glyph { juce::String text; float advance; bool isLato; };
    std::vector<Glyph> glyphs;
    auto total = 0.0f;

    for (auto c = string.getCharPointer(); ! c.isEmpty(); ++c)
    {
        const auto isLato = *c < 0x2500; // the panel's arrows aren't in the font
        auto text = juce::String::charToString (*c);
        const auto advance = isLato ? std::round (juce::GlyphArrangement::getStringWidth (latoFont, text) * scale)
                                    : std::round (size * lineHeight);
        glyphs.push_back ({ std::move (text), advance, isLato });
        total += advance;
    }

    auto pen = x * scale;
    if (justification == Font::kCenter)
        pen += (textWidth * scale - total) * 0.5f;
    else if (justification == Font::kRight)
        pen += textWidth * scale - total;

    const auto baseline = y * scale + std::floor ((textHeight * scale + std::round (capitalHeight * size)) * 0.5f);

    juce::GlyphArrangement arrangement;
    for (const auto& glyph : glyphs)
    {
        arrangement.addLineOfText (glyph.isLato ? latoFont : otherFont, glyph.text, pen / scale, baseline / scale);
        pen += glyph.advance;
    }
    arrangement.draw (g);
}

void Frame::paint (juce::Graphics& g)
{
    if (! visible || w <= 0.0f || h <= 0.0f)
        return;

    juce::Graphics::ScopedSaveState state (g);
    g.addTransform (juce::AffineTransform::translation (left, top));
    if (! g.reduceClipRegion (juce::Rectangle<float> (w, h).getSmallestIntegerContainer()))
        return;

    Canvas canvas (g, w, h);
    draw (canvas);
    for (auto& callback : drawCallbacks.list)
        callback (canvas);

    for (auto* child : children)
        child->paint (g);
}
} // namespace visage
