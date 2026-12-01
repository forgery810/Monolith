#pragma once

#include <JuceHeader.h>

namespace monolith::ui {

enum class ThemeId : int {
    StudioGreyscale = 0,
    HighContrastMono,
    ArcticSonar,
    SovietLabAmber,
    LightDrafting,
    Count
};

inline juce::StringArray getThemeNames() {
    return {
        "Studio Greyscale",
        "High-Contrast Mono",
        "Arctic Sonar",
        "Soviet Lab Amber",
        "Light Drafting"
    };
}

namespace Palette {
    // Dynamic palette tokens (default = Studio Greyscale, updated via applyTheme)
    inline juce::Colour obsidian       { 0xff1c1d20 };
    inline juce::Colour steel          { 0xff24262a };
    inline juce::Colour steelRaised    { 0xff343840 };
    inline juce::Colour bayDark        { 0xff151619 };
    inline juce::Colour headerBg       { 0xff2c2f35 };
    inline juce::Colour panelBorder    { 0xff5c616b };
    inline juce::Colour panelHighlight { 0xffaeb4bf };
    inline juce::Colour panelBorderDim { 0xff35383f };
    inline juce::Colour gridLine       { 0xff8d93a0 };
    inline juce::Colour gridDim        { 0xff383c44 };
    inline juce::Colour tickMark       { 0xff6d7380 };
    inline juce::Colour knobOutline    { 0xff9ca3b0 };
    inline juce::Colour textPrimary    { 0xffd8dce3 };
    inline juce::Colour textMuted      { 0xff9aa1ae };
    inline juce::Colour accent         { 0xffc8cdd6 };
    inline juce::Colour amber          { 0xffc8cdd6 };
    inline juce::Colour amberDim       { 0x44c8cdd6 };
    inline juce::Colour oxideRed       { 0xff7f8694 };
    inline juce::Colour oxideRedDim    { 0x447f8694 };
    inline juce::Colour activeFill     { 0xffc8cdd6 };
    inline juce::Colour activeText     { 0xff181a1e };
    inline juce::Colour wfStop0        { 0xff151619 };
    inline juce::Colour wfStop1        { 0xff3d414a };
    inline juce::Colour wfStop2        { 0xff858b98 };
    inline juce::Colour wfStop3        { 0xffd8dce3 };
    inline juce::Colour scopeGlow      { 0xff858b98 };
    inline juce::Colour scopeCore      { 0xffd8dce3 };
}

enum class TechGlyph {
    MonolithLogo = 0,
    LayerA,
    LayerB,
    MorphCore,
    Spectral,
    Tape,
    Filter,
    Reverb
};

class BrutalistLookAndFeel : public juce::LookAndFeel_V4 {
public:
    BrutalistLookAndFeel();

    void applyTheme(int themeIndex);
    int  getCurrentTheme() const noexcept { return currentThemeIndex; }

    static juce::Font uiFont(float size, bool bold = false);
    static juce::Font monoFont(float size, bool bold = false);

    static void drawPanelFrame(juce::Graphics& g, juce::Rectangle<float> bounds,
                               const juce::String& title, TechGlyph glyph,
                               bool highlight = false, bool sectionEnabled = true,
                               int chainSlotNumber = 0, bool isDragHovered = false);

    static void drawTechGlyph(juce::Graphics& g, juce::Rectangle<float> area,
                              TechGlyph glyph, juce::Colour colour);

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPosProportional, float rotaryStartAngle,
                          float rotaryEndAngle, juce::Slider& slider) override;

    void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float minSliderPos, float maxSliderPos,
                          juce::Slider::SliderStyle style, juce::Slider& slider) override;

    void drawComboBox(juce::Graphics& g, int width, int height, bool isButtonDown,
                      int buttonX, int buttonY, int buttonW, int buttonH,
                      juce::ComboBox& box) override;

    juce::Font getComboBoxFont(juce::ComboBox& box) override;
    void positionComboBoxText(juce::ComboBox& box, juce::Label& label) override;

    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override;

    void drawButtonText(juce::Graphics& g, juce::TextButton& button,
                        bool shouldDrawButtonAsHighlighted,
                        bool shouldDrawButtonAsDown) override;

    void drawToggleButton(juce::Graphics& g, juce::ToggleButton& button,
                          bool shouldDrawButtonAsHighlighted,
                          bool shouldDrawButtonAsDown) override;

    void drawPopupMenuBackground(juce::Graphics& g, int width, int height) override;
    void drawPopupMenuItem(juce::Graphics& g, const juce::Rectangle<int>& area,
                           bool isSeparator, bool isActive, bool isHighlighted,
                           bool isTicked, bool hasSubMenu,
                           const juce::String& text, const juce::String& shortcutKeyText,
                           const juce::Drawable* icon, const juce::Colour* textColour) override;

private:
    int currentThemeIndex = 0;
};

} // namespace monolith::ui
