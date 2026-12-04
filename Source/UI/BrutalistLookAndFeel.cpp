#include "BrutalistLookAndFeel.h"
#include <algorithm>
#include <cmath>

namespace monolith::ui {

BrutalistLookAndFeel::BrutalistLookAndFeel() {
    applyTheme(0);
}

void BrutalistLookAndFeel::applyTheme(int themeIndex) {
    currentThemeIndex = std::max(0, std::min(static_cast<int>(ThemeId::Count) - 1, themeIndex));

    switch (static_cast<ThemeId>(currentThemeIndex)) {
        case ThemeId::StudioGreyscale: {
            Palette::obsidian       = juce::Colour(0xff1c1d20);
            Palette::steel          = juce::Colour(0xff24262a);
            Palette::steelRaised    = juce::Colour(0xff343840);
            Palette::bayDark        = juce::Colour(0xff151619);
            Palette::headerBg       = juce::Colour(0xff2c2f35);
            Palette::panelBorder    = juce::Colour(0xff5c616b);
            Palette::panelHighlight = juce::Colour(0xffaeb4bf);
            Palette::panelBorderDim = juce::Colour(0xff35383f);
            Palette::gridLine       = juce::Colour(0xff8d93a0);
            Palette::gridDim        = juce::Colour(0xff383c44);
            Palette::tickMark       = juce::Colour(0xff6d7380);
            Palette::knobOutline    = juce::Colour(0xff9ca3b0);
            Palette::textPrimary    = juce::Colour(0xffd8dce3);
            Palette::textMuted      = juce::Colour(0xff9aa1ae);
            Palette::accent         = juce::Colour(0xffc8cdd6);
            Palette::oxideRed       = juce::Colour(0xff7f8694);
            Palette::activeFill     = juce::Colour(0xffc8cdd6);
            Palette::activeText     = juce::Colour(0xff181a1e);
            Palette::wfStop0        = juce::Colour(0xff151619);
            Palette::wfStop1        = juce::Colour(0xff3d414a);
            Palette::wfStop2        = juce::Colour(0xff858b98);
            Palette::wfStop3        = juce::Colour(0xffd8dce3);
            Palette::scopeGlow      = juce::Colour(0xff858b98);
            Palette::scopeCore      = juce::Colour(0xffd8dce3);
            break;
        }
        case ThemeId::HighContrastMono: {
            Palette::obsidian       = juce::Colour(0xff080809);
            Palette::steel          = juce::Colour(0xff0e0e10);
            Palette::steelRaised    = juce::Colour(0xff1b1b1f);
            Palette::bayDark        = juce::Colour(0xff050506);
            Palette::headerBg       = juce::Colour(0xff121215);
            Palette::panelBorder    = juce::Colour(0xff7a7a84);
            Palette::panelHighlight = juce::Colour(0xfff5f5f7);
            Palette::panelBorderDim = juce::Colour(0xff2c2c32);
            Palette::gridLine       = juce::Colour(0xffd8d8de);
            Palette::gridDim        = juce::Colour(0xff34343c);
            Palette::tickMark       = juce::Colour(0xff6e6e78);
            Palette::knobOutline    = juce::Colour(0xffc8c8d0);
            Palette::textPrimary    = juce::Colour(0xfff5f5f7);
            Palette::textMuted      = juce::Colour(0xffb4b4bc);
            Palette::accent         = juce::Colour(0xfff5f5f7);
            Palette::oxideRed       = juce::Colour(0xff9c9ca6);
            Palette::activeFill     = juce::Colour(0xfff0f0f2);
            Palette::activeText     = juce::Colour(0xff050506);
            Palette::wfStop0        = juce::Colour(0xff050506);
            Palette::wfStop1        = juce::Colour(0xff2e2e34);
            Palette::wfStop2        = juce::Colour(0xff8e8e98);
            Palette::wfStop3        = juce::Colour(0xfff5f5f7);
            Palette::scopeGlow      = juce::Colour(0xff9a9aa4);
            Palette::scopeCore      = juce::Colour(0xfff5f5f7);
            break;
        }
        case ThemeId::ArcticSonar: {
            Palette::obsidian       = juce::Colour(0xff0d121a);
            Palette::steel          = juce::Colour(0xff16202c);
            Palette::steelRaised    = juce::Colour(0xff223144);
            Palette::bayDark        = juce::Colour(0xff0a0f16);
            Palette::headerBg       = juce::Colour(0xff1d2b3c);
            Palette::panelBorder    = juce::Colour(0xff3f5773);
            Palette::panelHighlight = juce::Colour(0xff38bdf8);
            Palette::panelBorderDim = juce::Colour(0xff243344);
            Palette::gridLine       = juce::Colour(0xff647d99);
            Palette::gridDim        = juce::Colour(0xff2c3f56);
            Palette::tickMark       = juce::Colour(0xff546f8c);
            Palette::knobOutline    = juce::Colour(0xff7d99b8);
            Palette::textPrimary    = juce::Colour(0xffeef4fa);
            Palette::textMuted      = juce::Colour(0xffa9bdd3);
            Palette::accent         = juce::Colour(0xff38bdf8);
            Palette::oxideRed       = juce::Colour(0xfff45b69);
            Palette::activeFill     = juce::Colour(0xff38bdf8);
            Palette::activeText     = juce::Colour(0xff0a0f16);
            Palette::wfStop0        = juce::Colour(0xff0a0f16);
            Palette::wfStop1        = juce::Colour(0xff0e7490);
            Palette::wfStop2        = juce::Colour(0xff38bdf8);
            Palette::wfStop3        = juce::Colour(0xffeef4fa);
            Palette::scopeGlow      = juce::Colour(0xff38bdf8);
            Palette::scopeCore      = juce::Colour(0xffeef4fa);
            break;
        }
        case ThemeId::SovietLabAmber: {
            Palette::obsidian       = juce::Colour(0xff121316);
            Palette::steel          = juce::Colour(0xff1a1c21);
            Palette::steelRaised    = juce::Colour(0xff292d36);
            Palette::bayDark        = juce::Colour(0xff0d0e11);
            Palette::headerBg       = juce::Colour(0xff22252c);
            Palette::panelBorder    = juce::Colour(0xff505561);
            Palette::panelHighlight = juce::Colour(0xffe59a38);
            Palette::panelBorderDim = juce::Colour(0xff2e3138);
            Palette::gridLine       = juce::Colour(0xff787e8c);
            Palette::gridDim        = juce::Colour(0xff323640);
            Palette::tickMark       = juce::Colour(0xff666b78);
            Palette::knobOutline    = juce::Colour(0xff9ba1ae);
            Palette::textPrimary    = juce::Colour(0xffe6e8ed);
            Palette::textMuted      = juce::Colour(0xffa6acb8);
            Palette::accent         = juce::Colour(0xffe59a38);
            Palette::oxideRed       = juce::Colour(0xffd14a3e);
            Palette::activeFill     = juce::Colour(0xffe59a38);
            Palette::activeText     = juce::Colour(0xff0d0e11);
            Palette::wfStop0        = juce::Colour(0xff0d0e11);
            Palette::wfStop1        = juce::Colour(0xff6e4716);
            Palette::wfStop2        = juce::Colour(0xffe59a38);
            Palette::wfStop3        = juce::Colour(0xfff2e8d5);
            Palette::scopeGlow      = juce::Colour(0xffe59a38);
            Palette::scopeCore      = juce::Colour(0xfff2e8d5);
            break;
        }
        case ThemeId::LightDrafting: {
            Palette::obsidian       = juce::Colour(0xffcfd3da);
            Palette::steel          = juce::Colour(0xffdde0e6);
            Palette::steelRaised    = juce::Colour(0xffbcc2cc);
            Palette::bayDark        = juce::Colour(0xffe8eaef);
            Palette::headerBg       = juce::Colour(0xffc6cbd3);
            Palette::panelBorder    = juce::Colour(0xff6c727e);
            Palette::panelHighlight = juce::Colour(0xff1e2126);
            Palette::panelBorderDim = juce::Colour(0xffa3a9b4);
            Palette::gridLine       = juce::Colour(0xff4e5460);
            Palette::gridDim        = juce::Colour(0xffb4b9c4);
            Palette::tickMark       = juce::Colour(0xff666c78);
            Palette::knobOutline    = juce::Colour(0xff3e434d);
            Palette::textPrimary    = juce::Colour(0xff181a1f);
            Palette::textMuted      = juce::Colour(0xff4a505c);
            Palette::accent         = juce::Colour(0xff23272e);
            Palette::oxideRed       = juce::Colour(0xff6e7482);
            Palette::activeFill     = juce::Colour(0xff23272e);
            Palette::activeText     = juce::Colour(0xffeef0f4);
            Palette::wfStop0        = juce::Colour(0xffe8eaef);
            Palette::wfStop1        = juce::Colour(0xffa6acb6);
            Palette::wfStop2        = juce::Colour(0xff545a66);
            Palette::wfStop3        = juce::Colour(0xff181a1f);
            Palette::scopeGlow      = juce::Colour(0xff686e7a);
            Palette::scopeCore      = juce::Colour(0xff181a1f);
            break;
        }
        default: break;
    }

    Palette::amber       = Palette::accent;
    Palette::amberDim    = Palette::accent.withAlpha(0.28f);
    Palette::oxideRedDim = Palette::oxideRed.withAlpha(0.28f);

    setColour(juce::ResizableWindow::backgroundColourId, Palette::obsidian);
    setColour(juce::Label::textColourId, Palette::textPrimary);
    setColour(juce::ComboBox::backgroundColourId, Palette::bayDark);
    setColour(juce::ComboBox::textColourId, Palette::textPrimary);
    setColour(juce::ComboBox::outlineColourId, Palette::panelBorder);
    setColour(juce::ComboBox::arrowColourId, Palette::accent);
    setColour(juce::PopupMenu::backgroundColourId, Palette::steel);
    setColour(juce::PopupMenu::textColourId, Palette::textPrimary);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, Palette::steelRaised);
    setColour(juce::PopupMenu::highlightedTextColourId, Palette::textPrimary);
    setColour(juce::TextButton::buttonColourId, Palette::bayDark);
    setColour(juce::TextButton::buttonOnColourId, Palette::activeFill);
    setColour(juce::TextButton::textColourOffId, Palette::textPrimary);
    setColour(juce::TextButton::textColourOnId, Palette::activeText);
    setColour(juce::Slider::textBoxTextColourId, Palette::textPrimary);
    setColour(juce::Slider::textBoxOutlineColourId, Palette::panelBorder);
}

juce::Font BrutalistLookAndFeel::uiFont(float size, bool bold) {
    return juce::Font(juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain));
}

juce::Font BrutalistLookAndFeel::monoFont(float size, bool bold) {
    return juce::Font(juce::FontOptions(
        juce::Font::getDefaultMonospacedFontName(),
        size,
        bold ? juce::Font::bold : juce::Font::plain));
}

void BrutalistLookAndFeel::drawTechGlyph(juce::Graphics& g, juce::Rectangle<float> area,
                                         TechGlyph glyph, juce::Colour colour) {
    g.setColour(colour);
    const float cx = area.getCentreX();
    const float cy = area.getCentreY();
    const float r  = std::min(area.getWidth(), area.getHeight()) * 0.42f;

    switch (glyph) {
        case TechGlyph::MonolithLogo: {
            auto slab = area.reduced(area.getWidth() * 0.30f, area.getHeight() * 0.14f);
            g.drawRect(slab, 1.1f);
            g.drawLine(slab.getCentreX(), slab.getY(), slab.getCentreX(), slab.getBottom(), 1.0f);
            g.setColour(Palette::accent);
            g.drawLine(area.getX() + 1.0f, cy, area.getRight() - 1.0f, cy, 1.2f);
            break;
        }
        case TechGlyph::LayerA: {
            juce::Path p;
            p.addTriangle(cx, cy - r, cx - r * 0.9f, cy + r * 0.8f, cx + r * 0.9f, cy + r * 0.8f);
            g.strokePath(p, juce::PathStrokeType(1.15f));
            break;
        }
        case TechGlyph::LayerB: {
            juce::Path p;
            p.addTriangle(cx, cy + r, cx - r * 0.9f, cy - r * 0.8f, cx + r * 0.9f, cy - r * 0.8f);
            g.strokePath(p, juce::PathStrokeType(1.15f));
            break;
        }
        case TechGlyph::MorphCore: {
            g.drawRect(cx - r, cy - r, r * 2.0f, r * 2.0f, 1.0f);
            g.drawLine(cx - r, cy, cx + r, cy, 0.9f);
            g.drawLine(cx, cy - r, cx, cy + r, 0.9f);
            g.setColour(Palette::accent);
            g.drawEllipse(cx - 2.2f, cy - 2.2f, 4.4f, 4.4f, 1.0f);
            break;
        }
        case TechGlyph::Spectral: {
            for (int i = -1; i <= 1; ++i) {
                const float y = cy + static_cast<float>(i) * (r * 0.58f);
                g.drawLine(cx - r, y, cx + r, y, 1.1f);
            }
            break;
        }
        case TechGlyph::Tape: {
            g.drawEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f, 1.1f);
            g.drawEllipse(cx - r * 0.35f, cy - r * 0.35f, r * 0.7f, r * 0.7f, 1.0f);
            break;
        }
        case TechGlyph::Filter: {
            juce::Path p;
            p.startNewSubPath(cx - r, cy + r * 0.55f);
            p.lineTo(cx - r * 0.1f, cy - r * 0.55f);
            p.lineTo(cx + r * 0.4f, cy - r * 0.55f);
            p.lineTo(cx + r, cy + r * 0.55f);
            g.strokePath(p, juce::PathStrokeType(1.15f));
            break;
        }
        case TechGlyph::Reverb: {
            juce::Path p;
            p.startNewSubPath(cx, cy - r);
            p.lineTo(cx + r, cy);
            p.lineTo(cx, cy + r);
            p.lineTo(cx - r, cy);
            p.closeSubPath();
            g.strokePath(p, juce::PathStrokeType(1.1f));
            break;
        }
    }
}

void BrutalistLookAndFeel::drawPanelFrame(juce::Graphics& g, juce::Rectangle<float> bounds,
                                          const juce::String& title, TechGlyph glyph,
                                          bool highlight, bool sectionEnabled,
                                          int chainSlotNumber, bool isDragHovered) {
    g.setColour(sectionEnabled ? Palette::steel : Palette::bayDark);
    g.fillRect(bounds);

    const auto borderCol = !sectionEnabled
        ? (isDragHovered ? Palette::panelHighlight : Palette::panelBorderDim)
        : ((highlight || isDragHovered) ? Palette::panelHighlight : Palette::panelBorder);
    g.setColour(borderCol);
    g.drawRect(bounds, 1.0f);

    if (highlight && sectionEnabled) {
        g.setColour(Palette::gridDim);
        g.drawRect(bounds.reduced(2.0f), 0.75f);
    }

    auto fullBounds = bounds;
    auto header = bounds.removeFromTop(26.0f);
    const auto headerFill = isDragHovered
        ? (sectionEnabled ? Palette::steelRaised : Palette::steel)
        : (sectionEnabled ? Palette::headerBg : Palette::bayDark);
    g.setColour(headerFill);
    g.fillRect(header);
    g.setColour(isDragHovered ? Palette::panelHighlight : (sectionEnabled ? Palette::panelBorder : Palette::panelBorderDim));
    g.drawLine(header.getX(), header.getBottom(), header.getRight(), header.getBottom(), 1.0f);

    constexpr float kTick = 5.0f;
    g.setColour(sectionEnabled ? (highlight ? Palette::accent : Palette::textPrimary) : Palette::panelBorderDim);
    g.drawLine(fullBounds.getX(), fullBounds.getY(), fullBounds.getX() + kTick, fullBounds.getY(), 1.2f);
    g.drawLine(fullBounds.getX(), fullBounds.getY(), fullBounds.getX(), fullBounds.getY() + kTick, 1.2f);
    g.drawLine(fullBounds.getRight() - kTick, fullBounds.getBottom(), fullBounds.getRight(), fullBounds.getBottom(), 1.2f);
    g.drawLine(fullBounds.getRight(), fullBounds.getBottom() - kTick, fullBounds.getRight(), fullBounds.getBottom(), 1.2f);

    const auto titleCol = !sectionEnabled
        ? Palette::textMuted.withAlpha(0.45f)
        : (highlight ? Palette::accent : Palette::textPrimary);

    if (chainSlotNumber >= 1) {
        // 6-dot architectural drag grip + 1-based signal chain slot badge
        g.setColour(isDragHovered ? Palette::panelHighlight : Palette::textMuted);
        const float cy = header.getCentreY();
        for (int r = 0; r < 3; ++r) {
            const float dy = cy - 4.5f + static_cast<float>(r) * 3.6f;
            for (int c = 0; c < 2; ++c) {
                const float dx = header.getX() + 6.0f + static_cast<float>(c) * 4.0f;
                g.fillRect(dx, dy, 1.8f, 1.8f);
            }
        }

        auto badgeRect = juce::Rectangle<float>(header.getX() + 16.0f, cy - 7.0f, 15.0f, 14.0f);
        g.setColour(isDragHovered ? Palette::accent : Palette::bayDark);
        g.fillRect(badgeRect);
        g.setColour(isDragHovered ? Palette::panelHighlight : (sectionEnabled ? Palette::panelBorder : Palette::panelBorderDim));
        g.drawRect(badgeRect, 1.0f);

        g.setFont(monoFont(9.5f, true));
        g.setColour(isDragHovered ? Palette::activeText : (sectionEnabled ? Palette::textPrimary : Palette::textMuted.withAlpha(0.55f)));
        g.drawText(juce::String(chainSlotNumber), badgeRect, juce::Justification::centred, false);

        auto glyphRect = juce::Rectangle<float>(header.getX() + 35.0f, cy - 7.0f, 14.0f, 14.0f);
        drawTechGlyph(g, glyphRect, glyph, titleCol);

        g.setColour(titleCol);
        g.setFont(uiFont(12.0f, true));
        g.drawText(title, header.withTrimmedLeft(53.0f).withTrimmedRight(54.0f),
                   juce::Justification::centredLeft, true);
    } else {
        auto glyphRect = header.reduced(6.0f, 5.0f).removeFromLeft(14.0f);
        drawTechGlyph(g, glyphRect, glyph, titleCol);

        g.setColour(titleCol);
        g.setFont(uiFont(12.0f, true));
        g.drawText(title, header.withTrimmedLeft(24.0f).withTrimmedRight(54.0f),
                   juce::Justification::centredLeft, true);
    }
}

void BrutalistLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                                            float sliderPosProportional, float rotaryStartAngle,
                                            float rotaryEndAngle, juce::Slider& /*slider*/) {
    const float radius = std::min(static_cast<float>(width), static_cast<float>(height)) * 0.40f;
    const float cx = static_cast<float>(x) + static_cast<float>(width) * 0.5f;
    const float cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
    const float span  = rotaryEndAngle - rotaryStartAngle;
    const float angle = rotaryStartAngle + sliderPosProportional * span;

    // 11 radial architectural tick marks
    g.setColour(Palette::tickMark);
    const float tickR0 = radius + 1.5f;
    const float tickR1 = radius + 4.0f;
    for (int i = 0; i <= 10; ++i) {
        const float ta = rotaryStartAngle + (static_cast<float>(i) * 0.1f) * span;
        const float s = std::sin(ta);
        const float c = std::cos(ta);
        g.drawLine(cx + s * tickR0, cy - c * tickR0, cx + s * tickR1, cy - c * tickR1,
                   (i == 0 || i == 5 || i == 10) ? 1.1f : 0.75f);
    }

    juce::Path bgArc;
    bgArc.addCentredArc(cx, cy, radius, radius, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour(Palette::gridDim);
    g.strokePath(bgArc, juce::PathStrokeType(1.1f));

    if (sliderPosProportional > 0.001f) {
        juce::Path valArc;
        valArc.addCentredArc(cx, cy, radius, radius, 0.0f, rotaryStartAngle, angle, true);
        g.setColour(Palette::accent);
        g.strokePath(valArc, juce::PathStrokeType(1.9f));
    }

    const float bodyR = radius * 0.70f;
    g.setColour(Palette::bayDark);
    g.fillEllipse(cx - bodyR, cy - bodyR, bodyR * 2.0f, bodyR * 2.0f);
    g.setColour(Palette::knobOutline);
    g.drawEllipse(cx - bodyR, cy - bodyR, bodyR * 2.0f, bodyR * 2.0f, 1.1f);

    const float px0 = cx + std::sin(angle) * 2.2f;
    const float py0 = cy - std::cos(angle) * 2.2f;
    const float px1 = cx + std::sin(angle) * (bodyR * 0.90f);
    const float py1 = cy - std::cos(angle) * (bodyR * 0.90f);
    g.setColour(Palette::textPrimary);
    g.drawLine(px0, py0, px1, py1, 1.6f);

    g.setColour(Palette::tickMark);
    g.drawEllipse(cx - 1.6f, cy - 1.6f, 3.2f, 3.2f, 0.9f);
}

void BrutalistLookAndFeel::drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                                            float sliderPos, float /*minSliderPos*/, float /*maxSliderPos*/,
                                            juce::Slider::SliderStyle style, juce::Slider& slider) {
    const auto bounds = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                               static_cast<float>(width), static_cast<float>(height));
    if (style == juce::Slider::LinearHorizontal || style == juce::Slider::LinearBar) {
        auto track = bounds.reduced(2.0f, bounds.getHeight() * 0.34f);
        g.setColour(Palette::bayDark);
        g.fillRect(track);

        const float clampedPos = juce::jlimit(track.getX(), track.getRight(), sliderPos);
        const double minV = slider.getMinimum();
        const double maxV = slider.getMaximum();
        const bool isBipolar = (minV < 0.0 && maxV > 0.0);

        if (isBipolar) {
            const float zeroNorm = static_cast<float>((0.0 - minV) / (maxV - minV));
            const float zeroX = track.getX() + zeroNorm * track.getWidth();
            const float x0 = std::min(zeroX, clampedPos);
            const float x1 = std::max(zeroX, clampedPos);
            g.setColour((clampedPos >= zeroX ? Palette::accent : Palette::oxideRed).withAlpha(0.78f));
            g.fillRect(x0, track.getY(), x1 - x0, track.getHeight());
            g.setColour(Palette::panelBorder);
            g.drawRect(track, 1.0f);
            g.setColour(Palette::textMuted);
            g.drawLine(zeroX, track.getY() - 2.0f, zeroX, track.getBottom() + 2.0f, 1.0f);
        } else {
            auto fill = track.withWidth(std::max(0.0f, clampedPos - track.getX()));
            g.setColour(Palette::accent.withAlpha(0.75f));
            g.fillRect(fill);
            g.setColour(Palette::panelBorder);
            g.drawRect(track, 1.0f);
        }

        auto cursor = juce::Rectangle<float>(clampedPos - 4.0f, bounds.getY() + 2.0f, 8.0f, bounds.getHeight() - 4.0f);
        g.setColour(Palette::bayDark);
        g.fillRect(cursor);
        g.setColour(Palette::textPrimary);
        g.drawRect(cursor, 1.1f);
        g.drawLine(clampedPos, cursor.getY() + 2.0f, clampedPos, cursor.getBottom() - 2.0f, 1.0f);
    } else {
        LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos, 0.0f, 0.0f, style, slider);
    }
}

void BrutalistLookAndFeel::drawComboBox(juce::Graphics& g, int width, int height, bool isButtonDown,
                                        int /*buttonX*/, int /*buttonY*/, int /*buttonW*/, int /*buttonH*/,
                                        juce::ComboBox& box) {
    auto bounds = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)).reduced(0.5f);
    g.setColour(isButtonDown ? Palette::steelRaised : Palette::bayDark);
    g.fillRect(bounds);
    g.setColour(box.hasKeyboardFocus(true) ? Palette::accent : Palette::panelBorder);
    g.drawRect(bounds, 1.0f);

    const float ax = static_cast<float>(width) - 11.0f;
    const float ay = static_cast<float>(height) * 0.5f;
    juce::Path chevron;
    chevron.startNewSubPath(ax - 3.5f, ay - 1.5f);
    chevron.lineTo(ax, ay + 2.2f);
    chevron.lineTo(ax + 3.5f, ay - 1.5f);
    g.setColour(Palette::accent);
    g.strokePath(chevron, juce::PathStrokeType(1.25f));
}

juce::Font BrutalistLookAndFeel::getComboBoxFont(juce::ComboBox&) {
    return uiFont(11.5f, true);
}

void BrutalistLookAndFeel::positionComboBoxText(juce::ComboBox& box, juce::Label& label) {
    label.setBounds(6, 1, box.getWidth() - 20, box.getHeight() - 2);
    label.setFont(getComboBoxFont(box));
}

void BrutalistLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& button,
                                                const juce::Colour& /*backgroundColour*/,
                                                bool shouldDrawButtonAsHighlighted,
                                                bool shouldDrawButtonAsDown) {
    auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
    const bool enabled = button.isEnabled();
    const bool toggled = button.getToggleState();
    const bool isDanger = button.getName() == "DANGER_TOGGLE";

    if (toggled) {
        g.setColour(Palette::activeFill);
        g.fillRect(bounds);
        g.setColour(Palette::textPrimary);
        g.drawRect(bounds, 1.0f);
    } else {
        juce::Colour bg = Palette::bayDark;
        if (enabled && shouldDrawButtonAsDown)
            bg = Palette::steelRaised;
        else if (enabled && shouldDrawButtonAsHighlighted)
            bg = Palette::steel;

        g.setColour(bg);
        g.fillRect(bounds);
        const juce::Colour baseBorder = isDanger ? Palette::oxideRed : Palette::panelBorder;
        const juce::Colour borderCol = !enabled
            ? Palette::panelBorderDim
            : (shouldDrawButtonAsHighlighted ? (isDanger ? Palette::oxideRed.brighter(0.25f) : Palette::accent) : baseBorder);
        g.setColour(borderCol);
        g.drawRect(bounds, 1.0f);
    }
}

void BrutalistLookAndFeel::drawButtonText(juce::Graphics& g, juce::TextButton& button,
                                          bool /*shouldDrawButtonAsHighlighted*/,
                                          bool /*shouldDrawButtonAsDown*/) {
    const bool enabled = button.isEnabled();
    const bool toggled = button.getToggleState();
    const bool isDanger = button.getName() == "DANGER_TOGGLE";
    g.setFont(uiFont(10.5f, true));
    juce::Colour textCol = toggled ? Palette::activeText
                                   : (isDanger ? Palette::oxideRed : Palette::textPrimary);
    if (!enabled)
        textCol = Palette::textMuted.withAlpha(0.42f);
    g.setColour(textCol);
    g.drawText(button.getButtonText(), button.getLocalBounds(), juce::Justification::centred, true);
}

void BrutalistLookAndFeel::drawToggleButton(juce::Graphics& g, juce::ToggleButton& button,
                                            bool shouldDrawButtonAsHighlighted,
                                            bool /*shouldDrawButtonAsDown*/) {
    auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
    const bool on = button.getToggleState();

    if (button.getName() == "POWER_TOGGLE") {
        g.setColour(on ? Palette::activeFill : Palette::bayDark);
        g.fillRect(bounds);
        g.setColour(on ? Palette::accent : (shouldDrawButtonAsHighlighted ? Palette::textPrimary : Palette::panelBorderDim));
        g.drawRect(bounds, 1.0f);

        g.setFont(uiFont(10.0f, true));
        g.setColour(on ? Palette::activeText : Palette::textMuted);
        g.drawText(on ? "ON" : "OFF", bounds, juce::Justification::centred, false);
        return;
    }

    const bool isDanger = button.getName() == "DANGER_TOGGLE";
    const juce::Colour activeCol = isDanger ? Palette::oxideRed : Palette::accent;

    g.setColour(on ? Palette::steelRaised : Palette::bayDark);
    g.fillRect(bounds);
    g.setColour(on ? activeCol : (shouldDrawButtonAsHighlighted ? Palette::textPrimary : Palette::panelBorder));
    g.drawRect(bounds, 1.0f);

    if (isDanger && on) {
        g.setColour(activeCol.withAlpha(0.65f));
        g.drawRect(bounds.reduced(2.0f), 0.75f);
    }

    auto led = bounds.reduced(5.0f).removeFromLeft(7.0f).withSizeKeepingCentre(7.0f, 7.0f);
    if (on) {
        g.setColour(activeCol);
        g.fillRect(led);
    } else {
        g.setColour(Palette::panelBorder);
        g.drawRect(led, 1.0f);
    }

    g.setColour(on ? Palette::textPrimary : Palette::textMuted);
    g.setFont(uiFont(11.0f, true));
    g.drawText(button.getButtonText(), bounds.withTrimmedLeft(17.0f),
               juce::Justification::centredLeft, true);
}

void BrutalistLookAndFeel::drawPopupMenuBackground(juce::Graphics& g, int width, int height) {
    g.fillAll(Palette::steel);
    g.setColour(Palette::panelHighlight);
    g.drawRect(0, 0, width, height, 1);
}

void BrutalistLookAndFeel::drawPopupMenuItem(juce::Graphics& g, const juce::Rectangle<int>& area,
                                             bool isSeparator, bool isActive, bool isHighlighted,
                                             bool isTicked, bool /*hasSubMenu*/,
                                             const juce::String& text, const juce::String& /*shortcutKeyText*/,
                                             const juce::Drawable*, const juce::Colour*) {
    if (isSeparator) {
        g.setColour(Palette::gridDim);
        g.drawLine(static_cast<float>(area.getX() + 6), static_cast<float>(area.getCentreY()),
                   static_cast<float>(area.getRight() - 6), static_cast<float>(area.getCentreY()), 1.0f);
        return;
    }

    if (isHighlighted && isActive) {
        g.setColour(Palette::steelRaised);
        g.fillRect(area.reduced(1));
        g.setColour(Palette::panelBorder);
        g.drawRect(area.reduced(1), 1);
    }

    g.setFont(uiFont(11.5f, isTicked || isHighlighted));
    g.setColour(!isActive ? Palette::textMuted.withAlpha(0.45f)
                          : (isHighlighted || isTicked ? Palette::textPrimary : Palette::textMuted));
    auto r = area.reduced(8, 0);
    if (isTicked) {
        g.setColour(Palette::accent);
        g.fillRect(r.getX(), r.getCentreY() - 2, 4, 4);
    }
    g.drawText(text, r.withTrimmedLeft(10), juce::Justification::centredLeft, true);
}

} // namespace monolith::ui
