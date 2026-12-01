#pragma once

#include "Patch.h"

#include <array>
#include <bitset>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <vector>

namespace darwin {

enum class Gene : std::size_t {
    waveA, waveB, ratioA, ratioB, detune, mix, pulse, fm,
    attack, decay, sustain, release, filterAttack, filterDecay, filterSustain, filterRelease,
    filterMode, cutoff, resonance, filterDepth, lfoRate, vibrato, lfoDepth,
    drive, chorus, delay, delayTime, feedback, reverb, gain, count
};

constexpr std::size_t geneCount = static_cast<std::size_t>(Gene::count);

enum class Scale { linear, log, choice };
enum class Linkage { oscillator, amplitude, filter, modulation, effects, output, count };

struct GeneSpec {
    const char* id;
    const char* name;
    float minimum, maximum;
    Scale scale;
    Linkage group;

    float clamp(float value) const noexcept;
    float normalise(float value) const noexcept;
    float denormalise(float unit) const noexcept;
};

const std::array<GeneSpec, geneCount>& geneSpecs() noexcept;

struct Genome {
    static constexpr int schema = 1;
    static Genome fromPatch(Patch patch) noexcept;
    Patch toPatch() const noexcept;
    float get(Gene gene) const noexcept { return values[static_cast<std::size_t>(gene)]; }
    void set(Gene gene, float value) noexcept;
    bool operator==(const Genome& other) const noexcept { return values == other.values; }
    std::array<float, geneCount> values {};
};

struct Locks {
    std::bitset<geneCount> genes;
    bool has(Gene gene) const noexcept { return genes[static_cast<std::size_t>(gene)]; }
};

struct EvolutionSettings {
    float rate = 0.32f;
    float strength = 0.44f;
    Locks locks;
};

struct Fingerprint {
    std::array<float, 15> shape {};
    float rms = 0.0f;
    float peak = 0.0f;
    float nearCeiling = 0.0f;
    float correlation = 0.0f;
    bool finite = true;

    bool playable() const noexcept;
    float auditionGain() const noexcept;
    float distance(const Fingerprint& other) const noexcept;
};

using StereoRender = std::array<std::vector<float>, 2>;
StereoRender renderAudition(const Genome& genome, int sampleRate);
Fingerprint analyseAudition(const StereoRender& render, int sampleRate) noexcept;

struct Candidate {
    Genome genome;
    Fingerprint audio;
    std::uint8_t parents = 0; // Bits refer to indices in the preceding population.
    bool elite = false;
};

struct Population {
    static constexpr int size = 8;
    std::array<Candidate, size> candidates;
    int attempts = 0;
};

Population initialise(std::uint64_t seed);
std::optional<Population> breed(const Population& previous, std::uint8_t parents,
                                std::uint64_t seed, const EvolutionSettings& settings);

} // namespace darwin
