#pragma once

#include <array>
#include <string_view>

namespace darwin {

enum class Wave { sine, triangle, saw, square, pulse, noise };
enum class FilterMode { lowPass, highPass, bandPass };

struct EnvelopeSettings {
    float attack = 0.012f, decay = 0.25f, sustain = 0.7f, release = 0.24f;
};

struct Patch {
    Wave waveA = Wave::saw, waveB = Wave::triangle;
    float ratioA = 1.0f, ratioB = 1.0f, detuneCents = 7.0f;
    float mix = 0.36f, pulseWidth = 0.35f, fm = 0.0f;
    EnvelopeSettings amp;
    EnvelopeSettings filterEnvelope {0.018f, 0.32f, 0.22f, 0.23f};
    FilterMode filterMode = FilterMode::lowPass;
    float cutoff = 1500.0f, resonance = 0.75f, filterOctaves = 1.4f;
    float lfoHz = 4.5f, vibratoCents = 0.0f, lfoFilterOctaves = 0.0f;
    float drive = 0.12f, chorus = 0.0f, delay = 0.0f, delaySeconds = 0.29f;
    float feedback = 0.33f, reverb = 0.0f, gain = 0.72f;
};

Patch validated(Patch patch) noexcept;

struct FactoryPatch {
    std::string_view id;
    std::string_view name;
    Patch patch;
};

constexpr int factoryPatchCount = 6;
const std::array<FactoryPatch, factoryPatchCount>& factoryPatches() noexcept;

} // namespace darwin
