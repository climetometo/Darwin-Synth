#pragma once

#include "Genome.h"
#include <cmath>

#include <juce_core/juce_core.h>

namespace darwin {

inline juce::var genomeValue(const Genome& genome)
{
    auto genes = std::make_unique<juce::DynamicObject>();
    const auto& specs = geneSpecs();
    for (std::size_t i = 0; i < specs.size(); ++i) {
        const auto number = genome.values[i];
        const auto value = specs[i].scale == Scale::choice ? juce::var(static_cast<int>(number))
                                                          : juce::var(static_cast<double>(number));
        genes->setProperty(specs[i].id, value);
    }
    auto root = std::make_unique<juce::DynamicObject>();
    root->setProperty("format", "darwin-synth-dna");
    root->setProperty("version", Genome::schema);
    root->setProperty("genes", juce::var(genes.release()));
    return juce::var(root.release());
}

inline std::optional<Genome> readGenomeValue(const juce::var& value)
{
    const auto* root = value.getDynamicObject();
    if (root == nullptr || root->getProperty("format").toString() != "darwin-synth-dna") return std::nullopt;
    const auto version = root->getProperty("version");
    if (!version.isInt() || int(version) != Genome::schema) return std::nullopt;
    const auto* genes = root->getProperty("genes").getDynamicObject();
    if (genes == nullptr) return std::nullopt;
    Genome genome;
    const auto& specs = geneSpecs();
    for (std::size_t i = 0; i < specs.size(); ++i) {
        const auto& spec = specs[i];
        const auto allele = genes->getProperty(spec.id);
        if (!allele.isDouble() && !allele.isInt() && !allele.isInt64()) return std::nullopt;
        const double number = static_cast<double>(allele);
        const float physical = static_cast<float>(number);
        if (!std::isfinite(number) || !std::isfinite(physical) || spec.clamp(physical) != physical
            || (spec.scale == Scale::choice && number != physical)) return std::nullopt;
        genome.values[i] = physical;
    }
    return genome;
}

inline juce::String genomeJson(const Genome& genome)
{
    return juce::JSON::toString(genomeValue(genome));
}

inline std::optional<Genome> readGenomeJson(const juce::String& json)
{
    if (json.length() > 32768) return std::nullopt;
    juce::var root;
    if (juce::JSON::parse(json, root).failed()) return std::nullopt;
    return readGenomeValue(root);
}

} // namespace darwin
