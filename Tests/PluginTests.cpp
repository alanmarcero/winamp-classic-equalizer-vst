#include "Parameters.h"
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
