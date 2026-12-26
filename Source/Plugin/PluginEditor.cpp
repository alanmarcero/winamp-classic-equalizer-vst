#include "PluginEditor.h"

#include "Parameters.h"

#include <algorithm>
#include <ranges>

namespace {

constexpr int kButtonHeight = 24;
constexpr int kUiRefreshHz = 30;

} // namespace

EqualizerEditor::EqualizerEditor(EqualizerProcessor& owner)
    : AudioProcessorEditor(owner)
    , processor_(owner)
{
    settingsButton_.onClick = [this] { showOptionsMenu(&settingsButton_); };
    settingsButton_.setButtonText("EQ Options & Presets");
    settingsButton_.setTitle("EQ Options and Presets");
    settingsButton_.setTooltip("Open equalizer mode, frequency band set, limiter, presets (.eqf), eqmain.bmp skin, Windowshade, and 1x-5x scale menu.");
    addAndMakeVisible(settingsButton_);

    versionLabel_.setText("v" JucePlugin_VersionString, juce::dontSendNotification);
    versionLabel_.setJustificationType(juce::Justification::centred);
    versionLabel_.setColour(juce::Label::textColourId, juce::Colours::lightgrey);
    versionLabel_.setFont(juce::FontOptions(11.0f));
    versionLabel_.setInterceptsMouseClicks(false, false);
    addAndMakeVisible(versionLabel_);

    eqWindow_.setCustomSkin(processor_.customSkin());
    eqWindow_.setWindowshade(processor_.windowshade.load());
    lastSettings_ = params::readSettings(processor_.parameters);
    eqWindow_.render(lastSettings_, true);
    renderImage();
    updateEditorSize();

    startTimerHz(kUiRefreshHz);
}

EqualizerEditor::~EqualizerEditor()
{
    stopTimer();
    endSliderGesture();
}

void EqualizerEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colours::black);
    g.setImageResamplingQuality(juce::Graphics::lowResamplingQuality);

    const int h = eqWindow_.currentHeight();
    const auto destBounds = getLocalBounds().withTrimmedBottom(kButtonHeight);
    g.drawImage(image_,
                0, 0, destBounds.getWidth(), destBounds.getHeight(),
                0, 0, wce::kWindowWidth, h);
}

void EqualizerEditor::resized()
{
    auto bottomBar = getLocalBounds().removeFromBottom(kButtonHeight);
    versionLabel_.setBounds(bottomBar.removeFromRight(60));
    settingsButton_.setBounds(bottomBar);
}

juce::Point<int> EqualizerEditor::toWinampCoords(juce::Point<int> localPos) const
{
    const int scale = std::max(1, processor_.editorScale.load());
    return {
        std::clamp(localPos.x / scale, 0, wce::kWindowWidth - 1),
        std::clamp(localPos.y / scale, 0, eqWindow_.currentHeight() - 1),
    };
}

juce::String EqualizerEditor::getTooltip()
{
    const auto local = getMouseXYRelative();
    const int scale = std::max(1, processor_.editorScale.load());
    const int canvasPixelHeight = eqWindow_.currentHeight() * scale;
    if (local.y < 0 || local.y >= canvasPixelHeight || local.x < 0 || local.x >= wce::kWindowWidth * scale)
        return {};

    const auto pt = toWinampCoords(local);
    if (pt.x >= 253 && pt.x < 264 && pt.y >= 3 && pt.y <= 12)
        return "Toggle Windowshade compact titlebar mode.";
    if (pt.y <= 14)
        return "Double-click titlebar to toggle Windowshade compact mode; right-click for EQ options and 1x-5x scale.";

    const auto hit = wce::ClassicEqWindow::hitTestControl(pt.x, pt.y, eqWindow_.windowshade());
    if (hit.type == wce::EqControlHit::Type::Slider) {
        const auto settings = params::readSettings(processor_.parameters);
        const int pos = hit.sliderIndex == 0
            ? settings.preamp
            : settings.bands[static_cast<std::size_t>(hit.sliderIndex - 1)];
        return juce::String(wce::ClassicEqWindow::formatSliderStatus(hit.sliderIndex, pos, settings.frequencies))
             + " (Shift-drag bypasses 0 dB detent; double-click resets to 0 dB; right-click to lock or enter value).";
    }
    if (hit.type == wce::EqControlHit::Type::On)
        return "Toggle Equalizer ON/OFF. Right-click to lock.";
    if (hit.type == wce::EqControlHit::Type::Auto)
        return "Toggle AUTO preset load state. Right-click to lock.";
    if (!eqWindow_.windowshade()) {
        if (pt.x >= 217 && pt.x <= 261 && pt.y >= 18 && pt.y <= 30)
            return "Open EQ presets menu (load/save presets and .eqf files).";
        if (pt.x >= 42 && pt.x <= 67 && pt.y >= 33 && pt.y <= 42)
            return "Set all 10 EQ bands to +12 dB.";
        if (pt.x >= 42 && pt.x <= 67 && pt.y >= 65 && pt.y <= 74)
            return "Reset all 10 EQ bands to 0 dB.";
        if (pt.x >= 42 && pt.x <= 67 && pt.y >= 92 && pt.y <= 101)
            return "Set all 10 EQ bands to -12 dB.";
        if (pt.x >= wce::kGraphLeft && pt.x < wce::kGraphLeft + wce::kGraphWidth
            && pt.y >= wce::kGraphTop && pt.y < wce::kGraphTop + wce::kGraphHeight)
            return "EQ spline curve and preamp reference line.";
    }
    return "Classic 10-band equalizer. Right-click for EQ mode, presets, skins, and 1x-5x scale.";
}

void EqualizerEditor::mouseDown(const juce::MouseEvent& event)
{
    const int canvasPixelHeight = eqWindow_.currentHeight() * std::max(1, processor_.editorScale.load());
    if (event.mods.isPopupMenu() || event.mods.isAltDown()) {
        if (event.position.y < static_cast<float>(canvasPixelHeight)) {
            const auto pt = toWinampCoords(event.getPosition());
            const auto hit = wce::ClassicEqWindow::hitTestControl(pt.x, pt.y, eqWindow_.windowshade());
            if (hit.type == wce::EqControlHit::Type::Slider) {
                const char* paramId = hit.sliderIndex == 0
                    ? params::kPreamp
                    : params::kBands[static_cast<std::size_t>(hit.sliderIndex - 1)];
                showParamLockMenu(paramId, true);
                return;
            }
            if (hit.type == wce::EqControlHit::Type::On) {
                showParamLockMenu(params::kEnabled, false);
                return;
            }
            if (hit.type == wce::EqControlHit::Type::Auto) {
                showParamLockMenu(params::kAutoLoad, false);
                return;
            }
        }
        showOptionsMenu();
        return;
    }

    if (event.position.y >= static_cast<float>(canvasPixelHeight))
        return;

    endSliderGesture();
    dragging_ = true;
    auto settings = params::readSettings(processor_.parameters);
    const auto pt = toWinampCoords(event.getPosition());
    const auto result = eqWindow_.mouseDown(pt.x, pt.y, event.mods.isShiftDown(), settings);

    if (result.settingsChanged)
        applySliderChange(result.activeSlider, settings);
    if (!result.statusText.empty())
        settingsButton_.setButtonText(result.statusText);

    lastSettings_ = settings;
    renderImage();
    repaint();
}

void EqualizerEditor::mouseDrag(const juce::MouseEvent& event)
{
    if (!dragging_ || event.mods.isPopupMenu() || event.mods.isAltDown())
        return;

    auto settings = params::readSettings(processor_.parameters);
    const auto pt = toWinampCoords(event.getPosition());
    const auto result = eqWindow_.mouseDrag(pt.x, pt.y, event.mods.isShiftDown(), settings);

    if (result.settingsChanged)
        applySliderChange(result.activeSlider, settings);
    if (!result.statusText.empty())
        settingsButton_.setButtonText(result.statusText);
    else
        settingsButton_.setButtonText("EQ Options & Presets");

    lastSettings_ = settings;
    renderImage();
    repaint();
}

void EqualizerEditor::mouseUp(const juce::MouseEvent& event)
{
    if (!dragging_)
        return;
    dragging_ = false;
    endSliderGesture();
    settingsButton_.setButtonText("EQ Options & Presets");

    auto settings = params::readSettings(processor_.parameters);
    const auto pt = toWinampCoords(event.getPosition());
    const auto result = eqWindow_.mouseUp(pt.x, pt.y, event.mods.isShiftDown(), settings);

    if (result.settingsChanged)
        params::applySettings(processor_.parameters, settings);

    if (result.windowshadeToggled) {
        processor_.windowshade = eqWindow_.windowshade();
        eqWindow_.render(settings, true);
        updateEditorSize();
    }

    lastSettings_ = settings;
    renderImage();
    repaint();

    if (result.openPresetsMenu)
        showPresetsMenu();
}

void EqualizerEditor::mouseDoubleClick(const juce::MouseEvent& event)
{
    if (event.mods.isPopupMenu() || event.mods.isAltDown())
        return;

    const int canvasPixelHeight = eqWindow_.currentHeight() * std::max(1, processor_.editorScale.load());
    if (event.position.y >= static_cast<float>(canvasPixelHeight))
        return;

    const auto pt = toWinampCoords(event.getPosition());
    const auto hit = wce::ClassicEqWindow::hitTestControl(pt.x, pt.y, eqWindow_.windowshade());
    if (hit.type == wce::EqControlHit::Type::Slider) {
        const char* paramId = hit.sliderIndex == 0
            ? params::kPreamp
            : params::kBands[static_cast<std::size_t>(hit.sliderIndex - 1)];
        setParameterIndex(paramId, params::posToParamValue(wce::kSliderCenter));
        syncFromProcessor(true);
        return;
    }

    const auto result = eqWindow_.doubleClick(pt.x, pt.y);
    if (result.windowshadeToggled) {
        processor_.windowshade = eqWindow_.windowshade();
        lastSettings_ = params::readSettings(processor_.parameters);
        eqWindow_.render(lastSettings_, true);
        renderImage();
        updateEditorSize();
        repaint();
    }
}

void EqualizerEditor::timerCallback()
{
    if (dragging_)
        return;
    syncFromProcessor(false);
}

void EqualizerEditor::syncFromProcessor(bool forceRender)
{
    const auto current = params::readSettings(processor_.parameters);
    if (!forceRender && current.enabled == lastSettings_.enabled
        && current.autoLoad == lastSettings_.autoLoad
        && current.preamp == lastSettings_.preamp
        && current.bands == lastSettings_.bands
        && current.type == lastSettings_.type
        && current.frequencies == lastSettings_.frequencies
        && current.limiter == lastSettings_.limiter) {
        return;
    }

    lastSettings_ = current;
    eqWindow_.render(lastSettings_, true);
    renderImage();
    repaint();
}

void EqualizerEditor::beginSliderGesture(const char* parameterId)
{
    if (activeGestureParamId_ == parameterId)
        return;
    endSliderGesture();
    if (parameterId == nullptr)
        return;
    if (auto* parameter = processor_.parameters.getParameter(parameterId)) {
        parameter->beginChangeGesture();
        activeGestureParamId_ = parameterId;
    }
}

void EqualizerEditor::endSliderGesture()
{
    if (activeGestureParamId_ == nullptr)
        return;
    if (auto* parameter = processor_.parameters.getParameter(activeGestureParamId_))
        parameter->endChangeGesture();
    activeGestureParamId_ = nullptr;
}

void EqualizerEditor::applySliderChange(int activeSlider, const wce::EqSettings& updated)
{
    if (activeSlider == 0) {
        beginSliderGesture(params::kPreamp);
        if (auto* parameter = processor_.parameters.getParameter(params::kPreamp))
            parameter->setValueNotifyingHost(parameter->convertTo0to1(static_cast<float>(params::posToParamValue(updated.preamp))));
        return;
    }
    if (activeSlider >= 1 && activeSlider <= wce::kBandCount) {
        const auto idx = static_cast<std::size_t>(activeSlider - 1);
        const char* paramId = params::kBands[idx];
        beginSliderGesture(paramId);
        if (auto* parameter = processor_.parameters.getParameter(paramId))
            parameter->setValueNotifyingHost(parameter->convertTo0to1(static_cast<float>(params::posToParamValue(updated.bands[idx]))));
        return;
    }
    endSliderGesture();
    params::applySettings(processor_.parameters, updated);
}

void EqualizerEditor::renderImage()
{
    const juce::Image::BitmapData pixels(image_, juce::Image::BitmapData::writeOnly);
    std::ranges::for_each(std::views::iota(0, wce::kWindowHeight), [&](int y) {
        std::ranges::for_each(std::views::iota(0, wce::kWindowWidth), [&](int x) {
            const auto rgb = eqWindow_.pixelAt(x, y);
            pixels.setPixelColour(x, y, juce::Colour(rgb[0], rgb[1], rgb[2]));
        });
    });
}

// Mirrors the Presets popup menu in Src/Winamp/Winamp.rc (EQpresets) and Src/Winamp/Eq.cpp.
void EqualizerEditor::showPresetsMenu()
{
    juce::PopupMenu menu;
    const juce::Component::SafePointer<EqualizerEditor> safe(this);

    juce::PopupMenu loadPresetMenu;
    for (const auto& preset : wce::builtInPresets()) {
        loadPresetMenu.addItem(preset.name, [safe, preset] {
            if (safe != nullptr)
                safe->applyPreset(preset);
        });
    }
    const auto userPresets = processor_.userPresets();
    if (!userPresets.empty()) {
        loadPresetMenu.addSeparator();
        for (const auto& preset : userPresets) {
            loadPresetMenu.addItem(preset.name, [safe, preset] {
                if (safe != nullptr)
                    safe->applyPreset(preset);
            });
        }
    }

    juce::PopupMenu loadMenu;
    loadMenu.addSubMenu("Preset", loadPresetMenu);
    loadMenu.addItem("Default", [safe] {
        if (safe != nullptr)
            safe->applyPreset(safe->processor_.defaultPreset());
    });
    loadMenu.addSeparator();
    loadMenu.addItem("From EQF...", [safe] {
        if (safe != nullptr)
            safe->loadEqfFile();
    });
    menu.addSubMenu("Load", loadMenu);

    juce::PopupMenu saveMenu;
    saveMenu.addItem("Preset...", [safe] {
        if (safe != nullptr)
            safe->saveEqfFile(true);
    });
    saveMenu.addItem("Default", [safe] {
        if (safe == nullptr)
            return;
        const auto current = params::readSettings(safe->processor_.parameters);
        safe->processor_.saveDefaultPreset(current.bands, current.preamp);
    });
    saveMenu.addSeparator();
    saveMenu.addItem("To EQF...", [safe] {
        if (safe != nullptr)
            safe->saveEqfFile(false);
    });
    menu.addSubMenu("Save", saveMenu);

    juce::PopupMenu deleteMenu;
    if (userPresets.empty()) {
        deleteMenu.addItem("No saved presets", false, false, nullptr);
    } else {
        for (const auto& preset : userPresets) {
            deleteMenu.addItem(preset.name, [safe, name = preset.name] {
                if (safe != nullptr)
                    safe->processor_.deleteUserPreset(name);
            });
        }
    }
    menu.addSubMenu("Delete", deleteMenu);

    const int scale = processor_.editorScale.load();
    const auto anchor = localPointToGlobal(juce::Point<int>(218 * scale, 19 * scale));
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withTargetScreenArea({ anchor.x, anchor.y, 1, 1 }));
}

void EqualizerEditor::showOptionsMenu(juce::Component* targetButton)
{
    const auto settings = params::readSettings(processor_.parameters);
    const juce::Component::SafePointer<EqualizerEditor> safe(this);
    juce::PopupMenu menu;

    menu.addItem("Equalizer enabled (ON)", true, settings.enabled, [safe, enabled = settings.enabled] {
        if (safe != nullptr)
            safe->setParameterIndex(params::kEnabled, enabled ? 0 : 1);
    });
    menu.addItem("Auto-load (AUTO)", true, settings.autoLoad, [safe, autoLoad = settings.autoLoad] {
        if (safe != nullptr)
            safe->setParameterIndex(params::kAutoLoad, autoLoad ? 0 : 1);
    });
    menu.addSeparator();

    addChoiceMenu(menu, params::kEqType, "EQ type");
    addChoiceMenu(menu, params::kFrequencyBands, "Frequency bands");
    menu.addItem("Use limiter", true, settings.limiter, [safe, limiter = settings.limiter] {
        if (safe != nullptr)
            safe->setParameterIndex(params::kLimiter, limiter ? 0 : 1);
    });
    menu.addItem("Windowshade mode", true, eqWindow_.windowshade(), [safe] {
        if (safe == nullptr)
            return;
        safe->eqWindow_.setWindowshade(!safe->eqWindow_.windowshade());
        safe->processor_.windowshade = safe->eqWindow_.windowshade();
        safe->syncFromProcessor(true);
        safe->updateEditorSize();
    });
    juce::PopupMenu lockMenu;
    const auto addLockEntry = [&](const char* paramId) {
        if (auto* param = processor_.parameters.getParameter(paramId)) {
            const bool locked = processor_.isParamLocked(paramId);
            lockMenu.addItem(param->getName(64), true, locked, [safe, paramId, locked] {
                if (safe != nullptr)
                    safe->processor_.setParamLocked(paramId, !locked);
            });
        }
    };
    addLockEntry(params::kEnabled);
    addLockEntry(params::kAutoLoad);
    addLockEntry(params::kEqType);
    addLockEntry(params::kFrequencyBands);
    addLockEntry(params::kLimiter);
    addLockEntry(params::kPreamp);
    for (const char* bandId : params::kBands)
        addLockEntry(bandId);
    menu.addSubMenu("Lock Param", lockMenu);
    menu.addSeparator();

    juce::PopupMenu presets;
    for (const auto& preset : wce::builtInPresets()) {
        presets.addItem(preset.name, [safe, preset] {
            if (safe != nullptr)
                safe->applyPreset(preset);
        });
    }
    const auto userPresets = processor_.userPresets();
    if (!userPresets.empty()) {
        presets.addSeparator();
        for (const auto& preset : userPresets) {
            presets.addItem(preset.name, [safe, preset] {
                if (safe != nullptr)
                    safe->applyPreset(preset);
            });
        }
    }
    presets.addSeparator();
    presets.addItem("Load from EQF...", [safe] {
        if (safe != nullptr)
            safe->loadEqfFile();
    });
    presets.addItem("Save to EQF...", [safe] {
        if (safe != nullptr)
            safe->saveEqfFile(true);
    });
    menu.addSubMenu("Presets", presets);

    juce::PopupMenu skin;
    skin.addItem("Load eqmain.bmp...", [safe] {
        if (safe != nullptr)
            safe->chooseSkinBmp();
    });
    skin.addItem("Default skin", [safe] {
        if (safe == nullptr)
            return;
        safe->processor_.clearCustomSkin();
        safe->eqWindow_.setCustomSkin(std::nullopt);
        safe->syncFromProcessor(true);
    });
    menu.addSubMenu("Skin", skin);

    juce::PopupMenu size;
    std::ranges::for_each(
        std::views::iota(EqualizerProcessor::kMinScale, EqualizerProcessor::kMaxScale + 1), [&](int scale) {
            size.addItem(juce::String(scale) + "x", true, processor_.editorScale == scale,
                         [safe, scale] {
                             if (safe != nullptr)
                                 safe->setScale(scale);
                         });
        });
    menu.addSubMenu("Size", size);

    const auto options = targetButton != nullptr
        ? juce::PopupMenu::Options().withTargetComponent(targetButton)
        : juce::PopupMenu::Options().withTargetComponent(this).withMousePosition();
    menu.showMenuAsync(options);
}

void EqualizerEditor::showValueEntryDialog(const char* parameterId)
{
    auto* param = processor_.parameters.getParameter(parameterId);
    if (param == nullptr)
        return;
    auto* dialog = new juce::AlertWindow("Enter Value (dB)", param->getName(128),
                                         juce::MessageBoxIconType::NoIcon, this);
    dialog->addTextEditor("value", param->getCurrentValueAsText(), "dB (-12.0 to +12.0)");
    dialog->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
    dialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    const juce::Component::SafePointer<EqualizerEditor> safe(this);
    const juce::Component::SafePointer<juce::AlertWindow> safeDialog(dialog);
    dialog->enterModalState(true, juce::ModalCallbackFunction::create(
        [safe, safeDialog, parameterId](int modalResult) {
            if (modalResult != 1 || safe == nullptr || safeDialog == nullptr)
                return;
            auto* p = safe->processor_.parameters.getParameter(parameterId);
            auto* editor = safeDialog->getTextEditor("value");
            if (p == nullptr || editor == nullptr)
                return;
            const auto typed = editor->getText().trim();
            if (typed.isEmpty())
                return;
            p->beginChangeGesture();
            p->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, p->getValueForText(typed)));
            p->endChangeGesture();
            safe->syncFromProcessor(true);
        }), true);
}

void EqualizerEditor::showParamLockMenu(const char* parameterId, bool isSliderParam)
{
    if (processor_.parameters.getParameter(parameterId) == nullptr)
        return;
    const juce::Component::SafePointer<EqualizerEditor> safe(this);
    const bool locked = processor_.isParamLocked(parameterId);
    juce::PopupMenu menu;
    menu.addItem("Lock Param", true, locked, [safe, parameterId, locked] {
        if (safe != nullptr)
            safe->processor_.setParamLocked(parameterId, !locked);
    });
    if (isSliderParam) {
        menu.addSeparator();
        menu.addItem("Reset to 0.0 dB", [safe, parameterId] {
            if (safe == nullptr)
                return;
            safe->setParameterIndex(parameterId, params::posToParamValue(wce::kSliderCenter));
            safe->syncFromProcessor(true);
        });
        menu.addItem("Enter Value...", [safe, parameterId] {
            if (safe != nullptr)
                safe->showValueEntryDialog(parameterId);
        });
    }
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMousePosition());
}

void EqualizerEditor::addChoiceMenu(juce::PopupMenu& menu, const char* parameterId, const juce::String& title)
{
    const auto* parameter = dynamic_cast<juce::AudioParameterChoice*>(processor_.parameters.getParameter(parameterId));
    const juce::Component::SafePointer<EqualizerEditor> safe(this);
    juce::PopupMenu submenu;
    const bool locked = processor_.isParamLocked(parameterId);
    submenu.addItem("Lock Param", true, locked, [safe, parameterId, locked] {
        if (safe != nullptr)
            safe->processor_.setParamLocked(parameterId, !locked);
    });
    submenu.addSeparator();
    std::ranges::for_each(std::views::iota(0, parameter->choices.size()), [&](int index) {
        submenu.addItem(parameter->choices[index], true, parameter->getIndex() == index,
                        [safe, parameterId, index] {
                            if (safe != nullptr)
                                safe->setParameterIndex(parameterId, index);
                        });
    });
    menu.addSubMenu(title, submenu);
}

void EqualizerEditor::setParameterIndex(const char* parameterId, int index)
{
    auto* parameter = processor_.parameters.getParameter(parameterId);
    parameter->beginChangeGesture();
    parameter->setValueNotifyingHost(parameter->convertTo0to1(static_cast<float>(index)));
    parameter->endChangeGesture();
}

void EqualizerEditor::applyPreset(const wce::EqPreset& preset)
{
    processor_.applyPreset(preset);
    syncFromProcessor(true);
}

void EqualizerEditor::loadEqfFile()
{
    chooser_ = std::make_unique<juce::FileChooser>("Load EQ Preset (.eqf, .q1)", juce::File {}, "*.eqf;*.q1");
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe = juce::Component::SafePointer<EqualizerEditor>(this)](const juce::FileChooser& chooser) {
                              if (safe == nullptr)
                                  return;
                              const auto file = chooser.getResult();
                              if (file == juce::File {})
                                  return;
                              juce::MemoryBlock block;
                              if (!file.loadFileAsData(block))
                                  return;
                              const auto presets = wce::parseEqfFile(
                                  { static_cast<const std::uint8_t*>(block.getData()), block.getSize() });
                              if (presets.empty())
                                  return;
                              safe->applyPreset(presets.front());
                              for (const auto& preset : presets) {
                                  const auto name = (presets.size() == 1 && preset.name == "Entry1")
                                                        ? file.getFileNameWithoutExtension().toStdString()
                                                        : preset.name;
                                  safe->processor_.addUserPreset({ name, preset.bands, preset.preamp });
                              }
                          });
}

void EqualizerEditor::saveEqfFile(bool addToLibrary)
{
    chooser_ = std::make_unique<juce::FileChooser>("Save EQ Preset (.eqf)", juce::File {}, "*.eqf");
    chooser_->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [safe = juce::Component::SafePointer<EqualizerEditor>(this), addToLibrary](const juce::FileChooser& chooser) {
                              if (safe == nullptr)
                                  return;
                              const auto file = chooser.getResult();
                              if (file == juce::File {})
                                  return;
                              const auto current = params::readSettings(safe->processor_.parameters);
                              const auto bytes = wce::serializeSingleEqf(current.bands, current.preamp, "Entry1");
                              file.replaceWithData(bytes.data(), bytes.size());
                              if (addToLibrary) {
                                  const auto name = file.getFileNameWithoutExtension().toStdString();
                                  if (!name.empty())
                                      safe->processor_.addUserPreset({ name, current.bands, current.preamp });
                              }
                          });
}

void EqualizerEditor::chooseSkinBmp()
{
    chooser_ = std::make_unique<juce::FileChooser>("Load eqmain.bmp", juce::File {}, "*.bmp");
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe = juce::Component::SafePointer<EqualizerEditor>(this)](const juce::FileChooser& chooser) {
                              if (safe == nullptr)
                                  return;
                              const auto file = chooser.getResult();
                              if (file == juce::File {})
                                  return;
                              juce::MemoryBlock block;
                              if (!file.loadFileAsData(block))
                                  return;
                              if (safe->processor_.setCustomSkinBmp(
                                      { static_cast<const std::uint8_t*>(block.getData()), block.getSize() })) {
                                  safe->eqWindow_.setCustomSkin(safe->processor_.customSkin());
                                  safe->syncFromProcessor(true);
                              }
                          });
}

void EqualizerEditor::setScale(int scale)
{
    processor_.editorScale = std::clamp(scale, EqualizerProcessor::kMinScale, EqualizerProcessor::kMaxScale);
    updateEditorSize();
}

void EqualizerEditor::updateEditorSize()
{
    const int scale = processor_.editorScale.load();
    setSize(wce::kWindowWidth * scale, eqWindow_.currentHeight() * scale + kButtonHeight);
}
