#include "Genome.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace darwin {
namespace {

class Random {
public:
    explicit Random(std::uint64_t seed) : state_(seed) {}

    std::uint64_t next() noexcept
    {
        auto value = (state_ += 0x9e3779b97f4a7c15ULL);
        value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
        value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
        return value ^ (value >> 31);
    }
    float unit() noexcept { return static_cast<float>(next() >> 40) * (1.0f / 16777216.0f); }
    int pick(int count) noexcept { return static_cast<int>(next() % static_cast<unsigned>(count)); }
    float centred() noexcept { return (unit() + unit() + unit() + unit() - 2.0f) * .5f; }

private:
    std::uint64_t state_;
};

constexpr int analysisRate = 24000;
constexpr int maxAttempts = 18;
constexpr float preferredDistance = .095f;
constexpr float minimumDistance = .038f;

Fingerprint fingerprint(const Genome& genome)
{
    return analyseAudition(renderAudition(genome, analysisRate), analysisRate);
}

bool isNoise(float wave) { return wave == static_cast<float>(Wave::noise); }
bool isRatio(Gene gene) { return gene == Gene::ratioA || gene == Gene::ratioB; }

float unit(float value, float fallback)
{
    return std::isfinite(value) ? std::clamp(value, 0.0f, 1.0f) : fallback;
}

void constrain(Genome& g, const Locks& locks)
{
    const auto set = [&](Gene gene, float value) {
        if (!locks.has(gene)) g.set(gene, value);
    };
    if (isNoise(g.get(Gene::waveA)) && isNoise(g.get(Gene::waveB))) {
        if (!locks.has(Gene::waveB)) set(Gene::waveB, static_cast<float>(Wave::triangle));
        else set(Gene::waveA, static_cast<float>(Wave::triangle));
    }
    if (isNoise(g.get(Gene::waveA))) set(Gene::mix, std::max(.62f, g.get(Gene::mix)));
    if (isNoise(g.get(Gene::waveB))) set(Gene::mix, std::min(.36f, g.get(Gene::mix)));
    const auto mode = static_cast<FilterMode>(static_cast<int>(g.get(Gene::filterMode)));
    if (mode == FilterMode::highPass) set(Gene::cutoff, std::min(2700.0f, g.get(Gene::cutoff)));
    if (mode == FilterMode::lowPass) set(Gene::cutoff, std::max(145.0f, g.get(Gene::cutoff)));
    if (g.get(Gene::drive) > .52f) set(Gene::resonance, std::min(2.8f, g.get(Gene::resonance)));
    if (g.get(Gene::delay) > .35f) set(Gene::feedback, std::min(.55f, g.get(Gene::feedback)));
    if (g.get(Gene::attack) > .44f && g.get(Gene::sustain) < .18f) set(Gene::sustain, .18f);
}

bool tonal(const Genome& g)
{
    const float mix = g.get(Gene::mix);
    const float noise = (isNoise(g.get(Gene::waveA)) ? 1.0f - mix : 0.0f)
                      + (isNoise(g.get(Gene::waveB)) ? mix : 0.0f);
    return noise <= .62f;
}

float changed(const GeneSpec& spec, Gene gene, float current, float strength, Random& random)
{
    if (spec.scale == Scale::choice) {
        if (random.unit() > .28f + .57f * strength) return current;
        const int count = static_cast<int>(spec.maximum - spec.minimum) + 1;
        const auto old = static_cast<int>(spec.clamp(current));
        const int choice = random.pick(count - 1);
        return static_cast<float>(choice >= old ? choice + 1 : choice);
    }
    if (isRatio(gene)) {
        constexpr std::array ratios {.5f, .75f, 1.0f, 1.0f, 1.0f, 1.5f, 2.0f, 2.0f, 3.0f, 4.0f};
        if (random.unit() < strength * .63f) return ratios[random.pick(static_cast<int>(ratios.size()))];
        return current;
    }
    const float amount = gene == Gene::gain ? .16f : .43f;
    float moved = spec.normalise(current) + amount * strength * random.centred();
    if (moved < 0) moved = -moved;
    if (moved > 1) moved = 2.0f - moved;
    return spec.denormalise(moved);
}

Genome fromPrior(int profile, Random& random, int attempt)
{
    auto genome = Genome::fromPatch(factoryPatches()[profile].patch);
    const auto& specs = geneSpecs();
    for (std::size_t i = 0; i < specs.size(); ++i) {
        const auto gene = static_cast<Gene>(i);
        const auto& spec = specs[i];
        if (spec.scale == Scale::choice || isRatio(gene)) continue;
        if (genome.values[i] == 0.0f && spec.minimum == 0.0f && random.unit() < .77f) continue;
        const float width = spec.group == Linkage::effects ? .31f : .23f;
        const float sigma = width + .009f * static_cast<float>(attempt);
        genome.values[i] = spec.denormalise(spec.normalise(genome.values[i]) + sigma * random.centred());
    }
    if (attempt > 0 && random.unit() < .46f)
        genome.set(Gene::waveB, static_cast<float>(random.pick(5)));
    if (attempt > 2 && random.unit() < .55f)
        genome.set(Gene::ratioB, changed(specs[3], Gene::ratioB, genome.get(Gene::ratioB), .95f, random));
    constrain(genome, {});
    return genome;
}

float distanceToOthers(const Population& population, int index, const Fingerprint& audio)
{
    float nearest = std::numeric_limits<float>::infinity();
    for (int i = 0; i < index; ++i)
        nearest = std::min(nearest, audio.distance(population.candidates[i].audio));
    return nearest;
}

Candidate child(const Population& previous, const std::vector<int>& parentIds, int slot,
                const EvolutionSettings& settings, Random& random)
{
    constexpr auto groupCount = static_cast<int>(Linkage::count);
    const int count = static_cast<int>(parentIds.size());
    const int primary = parentIds.front();
    const int first = parentIds[(slot - 1) % count];
    const int second = parentIds[(slot - 1 + 1 + random.pick(std::max(1, count - 1))) % count];
    std::array<int, groupCount> groups {};
    for (auto& p : groups) p = parentIds[random.pick(count)];
    const int split = random.pick(groupCount);
    groups[split] = first;
    groups[(split + 1) % groupCount] = second;
    Candidate result;
    const auto& specs = geneSpecs();
    for (std::size_t i = 0; i < geneCount; ++i) {
        const auto gene = static_cast<Gene>(i);
        const auto& spec = specs[i];
        const int source = settings.locks.has(gene) ? primary : groups[static_cast<std::size_t>(spec.group)];
        result.parents |= static_cast<std::uint8_t>(1U << source);
        float value = previous.candidates[source].genome.values[i];
        if (!settings.locks.has(gene) && settings.strength > 0 && random.unit() < settings.rate)
            value = changed(spec, gene, value, settings.strength, random);
        result.genome.values[i] = spec.clamp(value);
    }
    if (settings.strength > 0 && settings.rate > 0) constrain(result.genome, settings.locks);
    return result;
}

} // namespace

Population initialise(std::uint64_t seed)
{
    Random random(seed);
    Population result;
    std::array<int, factoryPatchCount> profiles {};
    for (int i = 0; i < factoryPatchCount; ++i) profiles[i] = i;
    for (int i = factoryPatchCount - 1; i > 0; --i) std::swap(profiles[i], profiles[random.pick(i + 1)]);
    for (int slot = 0; slot < Population::size; ++slot) {
        float bestDistance = -1.0f;
        for (int attempt = 0; attempt < maxAttempts; ++attempt) {
            const int profile = attempt < 9 ? profiles[slot % factoryPatchCount] : profiles[random.pick(factoryPatchCount)];
            const auto genome = fromPrior(profile, random, attempt);
            const auto audio = fingerprint(genome);
            ++result.attempts;
            if (!audio.playable()) continue;
            const float distance = distanceToOthers(result, slot, audio);
            if (distance <= bestDistance) continue;
            result.candidates[slot] = {genome, audio, 0, false};
            bestDistance = distance;
            if (distance >= preferredDistance) break;
        }
        // The factory bank is measured too and can fill a slot if every random draw was rejected.
        if (bestDistance < minimumDistance) {
            for (const auto& patch : factoryPatches()) {
                const auto genome = Genome::fromPatch(patch.patch);
                const auto audio = fingerprint(genome);
                ++result.attempts;
                const float distance = distanceToOthers(result, slot, audio);
                if (!audio.playable() || distance <= bestDistance) continue;
                result.candidates[slot] = {genome, audio, 0, false};
                bestDistance = distance;
            }
        }
    }
    return result;
}

std::optional<Population> breed(const Population& previous, std::uint8_t parents,
                                std::uint64_t seed, const EvolutionSettings& requested)
{
    std::vector<int> ids;
    for (int i = 0; i < Population::size; ++i)
        if ((parents & (1U << i)) != 0) ids.push_back(i);
    if (ids.empty()) return std::nullopt;

    auto settings = requested;
    settings.rate = unit(settings.rate, .32f);
    settings.strength = unit(settings.strength, .44f);
    const bool mutation = settings.rate > 0 && settings.strength > 0 && !settings.locks.genes.all();
    Random random(seed);
    Population result;
    const auto elite = previous.candidates[ids.front()].genome;
    result.candidates[0] = {elite, fingerprint(elite), static_cast<std::uint8_t>(1U << ids.front()), true};
    for (int slot = 1; slot < Population::size; ++slot) {
        float bestDistance = -1.0f;
        for (int attempt = 0; attempt < maxAttempts; ++attempt) {
            auto candidate = child(previous, ids, slot, settings, random);
            if (!tonal(candidate.genome)) continue;
            candidate.audio = fingerprint(candidate.genome);
            ++result.attempts;
            if (!candidate.audio.playable()) continue;
            const float distance = distanceToOthers(result, slot, candidate.audio);
            if (distance <= bestDistance) continue;
            bestDistance = distance;
            result.candidates[slot] = candidate;
            if (distance >= preferredDistance || (!mutation && ids.size() == 1)) break;
        }
        // Narrow locks or low mutation may legitimately produce similar siblings.
        if (bestDistance < 0.0f) return std::nullopt;
    }
    return result;
}

} // namespace darwin
