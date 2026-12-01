#include "Genome.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string_view>

namespace {
using namespace darwin;

void require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

void schema()
{
    const auto& specs = geneSpecs();
    for (std::size_t i = 0; i < geneCount; ++i) {
        const auto& spec = specs[i];
        for (std::size_t j = 0; j < i; ++j)
            require(std::string_view(spec.id) != specs[j].id, "duplicate parameter identifier");
        require(spec.normalise(spec.minimum) == 0 && spec.normalise(spec.maximum) == 1, "endpoints");
        const auto gene = static_cast<Gene>(i);
        auto genome = Genome::fromPatch({});
        for (const float unit : {0.0f, .25f, .5f, .75f, 1.0f}) {
            const auto value = spec.denormalise(unit);
            genome.set(gene, value);
            require(Genome::fromPatch(genome.toPatch()) == genome, "Patch and Genome bounds differ");
            if (spec.scale != Scale::choice)
                require(std::abs(spec.normalise(value) - unit) < .000002f, "normalisation round trip");
        }
    }
    for (const auto& factory : factoryPatches()) {
        const auto g = Genome::fromPatch(factory.patch);
        require(Genome::fromPatch(g.toPatch()) == g, "factory genome round trip");
    }
    auto g = Genome::fromPatch({});
    g.set(Gene::cutoff, std::numeric_limits<float>::infinity());
    g.set(Gene::detune, -999.0f);
    require(g.get(Gene::cutoff) == 25 && g.get(Gene::detune) == -60, "extreme physical values");
}

void evolution()
{
    const auto a = initialise(0xDA471A21);
    const auto b = initialise(0xDA471A21);
    require(a.attempts == b.attempts, "deterministic retry count");
    for (int i = 0; i < Population::size; ++i)
        require(a.candidates[i].genome == b.candidates[i].genome, "deterministic initial population");
    require(!breed(a, 0, 42, {}), "empty parents must fail");
    EvolutionSettings settings;
    for (const Gene g : {Gene::waveA, Gene::cutoff, Gene::ratioB})
        settings.locks.genes.set(static_cast<std::size_t>(g));
    const auto first = breed(a, 0b00110100, 44100, settings);
    const auto again = breed(a, 0b00110100, 44100, settings);
    require(first && again, "expected feasible offspring");
    require(first->candidates[0].elite && first->candidates[0].genome == a.candidates[2].genome, "elite preservation");
    int multi = 0;
    unsigned ancestry = 0;
    for (int i = 0; i < Population::size; ++i) {
        const auto& candidate = first->candidates[i];
        require(candidate.genome == again->candidates[i].genome, "deterministic crossover and mutation");
        require(candidate.parents == again->candidates[i].parents, "deterministic ancestry");
        require((candidate.parents & ~0b00110100) == 0, "unselected parent");
        require(candidate.audio.playable(), "unplayable child");
        for (const Gene g : {Gene::waveA, Gene::cutoff, Gene::ratioB})
            require(candidate.genome.get(g) == a.candidates[2].genome.get(g), "locked gene changed");
        ancestry |= candidate.parents;
        if ((candidate.parents & (candidate.parents - 1u)) != 0) ++multi;
    }
    require(multi >= 5 && ancestry == 0b00110100, "selected parents did not contribute");
    settings.rate = 0;
    const auto exact = breed(a, 1, 42, settings);
    require(exact.has_value(), "zero mutation with one parent should clone");
    for (const auto& candidate : exact->candidates)
        require(candidate.genome == a.candidates[0].genome, "zero mutation edited genes");
    settings.rate = 1;
    settings.strength = 1;
    settings.locks.genes.set();
    const auto locked = breed(a, 3, 42, settings);
    require(locked.has_value(), "fully locked viable parent should clone");
    for (const auto& candidate : locked->candidates)
        require(candidate.genome == a.candidates[0].genome, "full locks edited genes");
}

void diversity()
{
    int screened = 0;
    float weakest = 1.0f;
    for (std::uint64_t seed = 910; seed < 922; ++seed) {
        auto population = initialise(seed);
        for (int generation = 0; generation < 3; ++generation) {
            EvolutionSettings edits;
            edits.strength = generation == 0 ? .22f : .72f;
            edits.rate = generation == 0 ? .34f : .58f;
            edits.locks.genes[static_cast<std::size_t>(Gene::gain)] = true;
            const auto mask = static_cast<std::uint8_t>(generation == 0 ? 0x08 : 0x89);
            auto children = breed(population, mask, seed + static_cast<std::uint64_t>(generation), edits);
            require(children.has_value(), "stress lineage could not produce a viable population");
            float mean = 0;
            for (int i = 0; i < Population::size; ++i) {
                const auto& voice = children->candidates[i];
                require(voice.audio.playable(), "unplayable stress candidate");
                require(voice.audio.rms * voice.audio.auditionGain() >= .064f, "quiet stress candidate");
                for (int j = 0; j < i; ++j)
                    mean += voice.audio.distance(children->candidates[j].audio);
            }
            weakest = std::min(weakest, mean / 28.0f);
            require(mean / 28.0f > .043f, "stress population collapsed to near duplicates");
            screened += Population::size;
            population = *children;
        }
    }
    std::cout << screened << " screened stress offspring, weakest mean audio distance " << weakest << '\n';
}

void quality()
{
    float closest = 1.0f, worstChildAverage = 1.0f;
    int audible = 0, evaluations = 0;
    for (const auto seed : {0ULL, 1ULL, 166ULL, 1441ULL, 0x123456789abcdef0ULL, 0xffffffffffffffffULL}) {
        const auto root = initialise(seed);
        evaluations += root.attempts;
        for (int i = 0; i < Population::size; ++i) {
            const auto& c = root.candidates[i];
            require(c.audio.playable(), "random population has unusable sound");
            require(c.audio.peak * c.audio.auditionGain() <= .851f, "matched audition can clip");
            ++audible;
            for (int j = 0; j < i; ++j)
                closest = std::min(closest, c.audio.distance(root.candidates[j].audio));
        }
        auto parent = root;
        for (int generation = 1; generation <= 2; ++generation) {
            auto result = breed(parent, 0x45, seed + generation, {});
            require(result.has_value(), "musical shortlist failed to breed");
            evaluations += result->attempts;
            float sum = 0;
            for (int i = 0; i < Population::size; ++i) {
                const auto& c = result->candidates[i];
                require(c.audio.playable(), "offspring failed signal screen");
                ++audible;
                for (int j = 0; j < i; ++j)
                    sum += c.audio.distance(result->candidates[j].audio);
            }
            worstChildAverage = std::min(worstChildAverage, sum / 28.0f);
            parent = *result;
        }
    }
    require(closest >= .045f, "initial candidates are too close in audio space");
    require(worstChildAverage >= .09f, "breeding generation collapsed to similar sounds");
    const auto silence = analyseAudition(renderAudition(Genome::fromPatch(Patch{}), 48000), 48000);
    require(silence.playable(), "analysis changed unexpectedly at full audition rate");
    auto muted = Genome::fromPatch({});
    muted.set(Gene::gain, 0);
    require(!analyseAudition(renderAudition(muted, 24000), 24000).playable(), "silence accepted");
    std::cout << audible << " viable candidates, " << evaluations << " rendered evaluations, closest root "
              << closest << ", weakest filial mean " << worstChildAverage << '\n';
}
}

#include "LabTests.h"

int main(int argc, char** argv)
{
    try {
        const std::string_view test = argc == 2 ? argv[1] : "";
        if (test == "schema") schema();
        else if (test == "evolution") evolution();
        else if (test == "quality") quality();
        else if (test == "diversity") diversity();
        else if (test == "session") sessionTest();
        else if (test == "preview") previewTest();
        else return 2;
        std::cout << test << " passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
