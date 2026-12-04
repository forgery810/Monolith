#include "SceneMorphBar.h"
#include "../Parameters.h"
#include <cmath>

namespace monolith::ui {

SceneMorphBar::SceneMorphBar(MonolithAudioProcessor& processor)
    : proc(processor)
{
    static constexpr std::array<const char*, 4> kRom { "I", "II", "III", "IV" };
    for (int i = 0; i < 4; ++i) {
        auto& btn = sceneButtons[static_cast<size_t>(i)];
        btn.setButtonText(juce::String(kRom[static_cast<size_t>(i)]) + " " + proc.getSceneManager().getSceneName(i));
        btn.setTooltip("Click to recall scene  |  Right-click to rename or store current state");
        btn.onClick = [this, i]() { onSceneClicked(i); };
        btn.addMouseListener(this, false);
        addAndMakeVisible(btn);
    }

    captureButton.setName("DANGER_TOGGLE");
    captureButton.setTooltip("Arm CAPTURE then click Scene I-IV to store current state");
    addAndMakeVisible(captureButton);

    morphSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    morphSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    morphSlider.setDoubleClickReturnValue(true, 0.0);
    addAndMakeVisible(morphSlider);

    morphAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        proc.getApvts(), ParamID::sceneMorph, morphSlider);

    statusLabel.setFont(BrutalistLookAndFeel::uiFont(11.0f, true));
    statusLabel.setColour(juce::Label::textColourId, Palette::accent);
    statusLabel.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(statusLabel);

    tick();
}

SceneMorphBar::~SceneMorphBar() {
    commitRenameScene(false);
    for (auto& btn : sceneButtons)
        btn.removeMouseListener(this);
}

void SceneMorphBar::mouseDown(const juce::MouseEvent& e) {
    if (!e.mods.isPopupMenu())
        return;

    for (int i = 0; i < 4; ++i) {
        if (e.eventComponent == &sceneButtons[static_cast<size_t>(i)]) {
            showSceneContextMenu(i);
            return;
        }
    }
}

void SceneMorphBar::showSceneContextMenu(int index) {
    static constexpr std::array<const char*, 4> kRom { "I", "II", "III", "IV" };
    const juce::String rom(kRom[static_cast<size_t>(index)]);
    const juce::String curName = proc.getSceneManager().getSceneName(index);

    juce::PopupMenu menu;
    menu.addSectionHeader("SCENE " + rom + " // " + curName);
    menu.addItem(1, "Store Current State to Scene " + rom);
    menu.addItem(2, "Rename Scene " + rom + "...");

    juce::Component::SafePointer<SceneMorphBar> safeThis(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&sceneButtons[static_cast<size_t>(index)]),
        [safeThis, index](int result) {
            if (safeThis == nullptr)
                return;
            if (result == 1) {
                safeThis->proc.captureSceneImmediate(index);
                safeThis->captureButton.setToggleState(false, juce::dontSendNotification);
                safeThis->tick();
            } else if (result == 2) {
                safeThis->beginRenameScene(index);
            }
        });
}

void SceneMorphBar::beginRenameScene(int index) {
    commitRenameScene(false);
    if (index < 0 || index >= 4)
        return;

    renamingSceneIndex = index;
    renameEditor = std::make_unique<juce::TextEditor>();
    renameEditor->setFont(BrutalistLookAndFeel::uiFont(11.0f, true));
    renameEditor->setJustification(juce::Justification::centred);
    renameEditor->setColour(juce::TextEditor::backgroundColourId, Palette::bayDark);
    renameEditor->setColour(juce::TextEditor::textColourId, Palette::textPrimary);
    renameEditor->setColour(juce::TextEditor::outlineColourId, Palette::panelBorder);
    renameEditor->setColour(juce::TextEditor::focusedOutlineColourId, Palette::accent);
    renameEditor->setColour(juce::TextEditor::highlightColourId, Palette::accent.withAlpha(0.35f));
    renameEditor->setColour(juce::CaretComponent::caretColourId, Palette::accent);
    renameEditor->setInputRestrictions(24);
    renameEditor->setText(proc.getSceneManager().getSceneName(index), false);
    renameEditor->selectAll();
    renameEditor->onReturnKey = [this]() { commitRenameScene(true); };
    renameEditor->onEscapeKey = [this]() { commitRenameScene(false); };
    renameEditor->onFocusLost = [this]() { commitRenameScene(true); };

    renameEditor->setBounds(sceneButtons[static_cast<size_t>(index)].getBounds());
    addAndMakeVisible(*renameEditor);
    renameEditor->grabKeyboardFocus();
}

void SceneMorphBar::commitRenameScene(bool apply) {
    if (!renameEditor || renamingSceneIndex < 0)
        return;

    auto ed = std::move(renameEditor);
    const int idx = renamingSceneIndex;
    renamingSceneIndex = -1;

    ed->onReturnKey = nullptr;
    ed->onEscapeKey = nullptr;
    ed->onFocusLost = nullptr;

    if (apply) {
        const auto newName = ed->getText().trim().toUpperCase();
        if (newName.isNotEmpty())
            proc.getSceneManager().setSceneName(idx, newName);
    }

    removeChildComponent(ed.get());
    refreshSceneButtonLabels();
    tick();
}

void SceneMorphBar::refreshSceneButtonLabels() {
    static constexpr std::array<const char*, 4> kRom { "I", "II", "III", "IV" };
    for (int i = 0; i < 4; ++i) {
        auto& btn = sceneButtons[static_cast<size_t>(i)];
        const juce::String desired = juce::String(kRom[static_cast<size_t>(i)]) + " "
                                   + proc.getSceneManager().getSceneName(i);
        if (btn.getButtonText() != desired)
            btn.setButtonText(desired);
    }
}

void SceneMorphBar::onSceneClicked(int index) {
    if (captureButton.getToggleState()) {
        proc.captureSceneImmediate(index);
        captureButton.setToggleState(false, juce::dontSendNotification);
        statusLabel.setText("STORED SCENE " + juce::String(index + 1), juce::dontSendNotification);
    } else {
        proc.recallSceneImmediate(index);
    }
    tick();
}

void SceneMorphBar::refreshTheme() {
    tick();
    repaint();
}

void SceneMorphBar::tick() {
    refreshSceneButtonLabels();
    const float pos = static_cast<float>(morphSlider.getValue());
    const int nearest = static_cast<int>(std::round(pos));

    for (int i = 0; i < 4; ++i) {
        auto& btn = sceneButtons[static_cast<size_t>(i)];
        const bool isActive = (std::abs(pos - static_cast<float>(i)) < 0.05f);
        btn.setToggleState(isActive, juce::dontSendNotification);
    }

    if (captureButton.getToggleState()) {
        statusLabel.setColour(juce::Label::textColourId, Palette::oxideRed);
        statusLabel.setText("ARMED: SELECT SCENE", juce::dontSendNotification);
    } else {
        statusLabel.setColour(juce::Label::textColourId, Palette::accent);
        static constexpr std::array<const char*, 4> kRom { "I", "II", "III", "IV" };
        const int idxA = std::min(2, static_cast<int>(std::floor(pos)));
        const float frac = pos - static_cast<float>(idxA);
        if (frac < 0.02f || frac > 0.98f) {
            const int sIdx = std::max(0, std::min(3, nearest));
            statusLabel.setText("SCENE " + juce::String(kRom[static_cast<size_t>(sIdx)])
                                + " // " + proc.getSceneManager().getSceneName(sIdx),
                                juce::dontSendNotification);
        } else {
            const int pct = static_cast<int>(std::round(frac * 100.0f));
            statusLabel.setText(juce::String(kRom[static_cast<size_t>(idxA)])
                                + " -> " + juce::String(kRom[static_cast<size_t>(idxA + 1)])
                                + " [" + juce::String(pct) + "%]",
                                juce::dontSendNotification);
        }
    }
}

void SceneMorphBar::paint(juce::Graphics& g) {
    auto b = getLocalBounds().toFloat();
    g.setColour(Palette::steel);
    g.fillRect(b);
    g.setColour(Palette::panelBorder);
    g.drawRect(b, 1.0f);

    // Draw I - II - III - IV ticks underneath the morph slider track
    auto sb = morphSlider.getBounds().toFloat().reduced(2.0f, 0.0f);
    g.setFont(BrutalistLookAndFeel::monoFont(9.5f, true));
    static constexpr std::array<const char*, 4> kRom { "I", "II", "III", "IV" };
    for (int i = 0; i < 4; ++i) {
        const float tx = sb.getX() + (static_cast<float>(i) / 3.0f) * sb.getWidth();
        g.setColour(Palette::gridLine.withAlpha(0.55f));
        g.drawLine(tx, sb.getY() + 1.0f, tx, sb.getBottom() - 1.0f, 1.0f);
        g.setColour(Palette::textMuted);
        g.drawText(kRom[static_cast<size_t>(i)],
                   juce::Rectangle<float>(tx - 10.0f, sb.getBottom() - 11.0f, 20.0f, 11.0f),
                   juce::Justification::centred, false);
    }
}

void SceneMorphBar::resized() {
    auto b = getLocalBounds().reduced(6, 4);
    captureButton.setBounds(b.removeFromLeft(82));
    b.removeFromLeft(6);

    for (int i = 0; i < 4; ++i) {
        sceneButtons[static_cast<size_t>(i)].setBounds(b.removeFromLeft(118));
        b.removeFromLeft(4);
    }

    b.removeFromLeft(6);
    statusLabel.setBounds(b.removeFromRight(180));
    b.removeFromRight(6);
    morphSlider.setBounds(b);
    if (renameEditor && renamingSceneIndex >= 0 && renamingSceneIndex < 4)
        renameEditor->setBounds(sceneButtons[static_cast<size_t>(renamingSceneIndex)].getBounds());
}

} // namespace monolith::ui
