#include "Parameters.h"
#include "PluginEditor.h"
#include "PluginProcessor.h"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("EqualizerProcessor parameter locking preserves locked bands and persists across state")
{
    EqualizerProcessor processor;

    for (auto* raw : processor.getParameters()) {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(raw);
        REQUIRE(ranged != nullptr);
        CHECK_FALSE(processor.isParamLocked(ranged->getParameterID()));
    }

    auto custom = wce::kWinampDefaults;
    custom.preamp = 10;
    custom.bands[0] = 5;
    custom.bands[9] = 55;
    params::applySettings(processor.parameters, custom);

    processor.setParamLocked(params::kPreamp, true);
    processor.setParamLocked(params::kBands[0], true);
    processor.setParamLocked(params::kEnabled, true);
    CHECK(processor.isParamLocked(params::kPreamp));
    CHECK(processor.isParamLocked(params::kBands[0]));
    CHECK(processor.isParamLocked(params::kEnabled));

    const wce::EqPreset factory = wce::builtInPresets().at(1);
    processor.applyPreset(factory);

    const auto after = params::readSettings(processor.parameters);
    CHECK(after.preamp == 10);
    CHECK(after.bands[0] == 5);
    CHECK(after.bands[9] == factory.bands[9]);

    juce::MemoryBlock state;
    processor.getStateInformation(state);

    EqualizerProcessor restored;
    restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    CHECK(restored.isParamLocked(params::kPreamp));
    CHECK(restored.isParamLocked(params::kBands[0]));
    CHECK(restored.isParamLocked(params::kEnabled));
    CHECK_FALSE(restored.isParamLocked(params::kBands[9]));
}

TEST_CASE("Band parameter names do not name a frequency")
{
    EqualizerProcessor processor;
    for (int i = 0; i < wce::kBandCount; ++i)
        CHECK(processor.parameters.getParameter(params::kBands[static_cast<size_t>(i)])->getName(64) == "Band " + juce::String(i + 1));
}

TEST_CASE("State restore snaps a raw host value on a bool parameter")
{
    EqualizerProcessor saved, restored;
    juce::MemoryBlock state;
    saved.getStateInformation(state);
    restored.parameters.getParameter(params::kEnabled)->setValueNotifyingHost(0.6f);
    restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    CHECK(restored.parameters.getParameter(params::kEnabled)->getValue() == 1.0f);
}

TEST_CASE("Slider dB text formatting round-trips steps and parses typed dB values")
{
    EqualizerProcessor processor;
    auto* preamp = processor.parameters.getParameter(params::kPreamp);
    REQUIRE(preamp != nullptr);

    const auto checkStepRoundTrip = [&](int step) {
        const float norm = preamp->convertTo0to1(static_cast<float>(step));
        const auto text = preamp->getText(norm, 32);
        const float parsed = preamp->getValueForText(text);
        CHECK(juce::roundToInt(preamp->convertFrom0to1(parsed)) == step);
    };
    checkStepRoundTrip(0);
    checkStepRoundTrip(1);
    checkStepRoundTrip(16);
    checkStepRoundTrip(31);
    checkStepRoundTrip(32);
    checkStepRoundTrip(33);
    checkStepRoundTrip(47);
    checkStepRoundTrip(62);
    checkStepRoundTrip(63);

    CHECK(juce::roundToInt(preamp->convertFrom0to1(preamp->getValueForText("0"))) == params::posToParamValue(wce::kSliderCenter));
    CHECK(juce::roundToInt(preamp->convertFrom0to1(preamp->getValueForText("0.0 dB"))) == params::posToParamValue(wce::kSliderCenter));
    CHECK(juce::roundToInt(preamp->convertFrom0to1(preamp->getValueForText("+12 dB"))) == params::posToParamValue(wce::kSliderMin));
    CHECK(juce::roundToInt(preamp->convertFrom0to1(preamp->getValueForText("-12 dB"))) == params::posToParamValue(wce::kSliderMax));
    CHECK(juce::roundToInt(preamp->convertFrom0to1(preamp->getValueForText("-6 dB"))) == params::posToParamValue(47));
}

TEST_CASE("EqualizerEditor scales 1x..5x, resizes in Windowshade, and guards bottom-bar double-clicks")
{
    juce::ScopedJuceInitialiser_GUI gui;
    EqualizerProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> baseEditor(processor.createEditor());
    auto* editor = dynamic_cast<EqualizerEditor*>(baseEditor.get());
    REQUIRE(editor != nullptr);
    CHECK(editor->getWidth() == wce::kWindowWidth * 2);
    CHECK(editor->getHeight() == wce::kWindowHeight * 2 + 24);

    const auto source = juce::Desktop::getInstance().getMainMouseSource();
    const auto now = juce::Time::getCurrentTime();
    const auto makeMouse = [&](juce::Point<float> pt, int clicks) {
        return juce::MouseEvent(source, pt, juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier),
                                1.0f, 0.0f, 0.0f, 0.0f, 0.0f, editor, editor, now, pt, now, clicks, false);
    };

    // Double-click titlebar at 2x enters Windowshade (275*2 x (14*2 + 24) = 550 x 52).
    editor->mouseDoubleClick(makeMouse({ 100.0f, 10.0f }, 2));
    CHECK(processor.windowshade.load());
    CHECK(editor->getHeight() == wce::kShadeHeight * 2 + 24);

    // Double-clicking in the bottom 24px bar while shaded must NOT toggle Windowshade off.
    editor->mouseDoubleClick(makeMouse({ 520.0f, static_cast<float>(wce::kShadeHeight * 2 + 12) }, 2));
    CHECK(processor.windowshade.load());
    CHECK(editor->getHeight() == wce::kShadeHeight * 2 + 24);

    // Double-click titlebar again restores full 116px height.
    editor->mouseDoubleClick(makeMouse({ 100.0f, 10.0f }, 2));
    CHECK_FALSE(processor.windowshade.load());
    CHECK(editor->getHeight() == wce::kWindowHeight * 2 + 24);
}
