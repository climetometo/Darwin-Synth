#pragma once

#include "../Shared/GenomeJson.h"

inline bool verifyDnaFormat()
{
    for (const auto& preset : darwin::factoryPatches()) {
        const auto expected = darwin::Genome::fromPatch(preset.patch);
        const auto actual = darwin::readGenomeJson(darwin::genomeJson(expected));
        if (!actual || !(*actual == expected)) return false;
    }
    const auto reference = darwin::genomeJson(darwin::Genome::fromPatch({}));
    const auto version2 = reference.replace("\"version\": 1", "\"version\": 2");
    if (version2 == reference || darwin::readGenomeJson(version2)) return false;
    const auto missingGene = reference.replace("\"amp_attack\"", "\"unknown_gene\"");
    const auto invalid = reference.replace("\"osc_a_wave\": 2", "\"osc_a_wave\": 99");
    const auto decimal = reference.replace("\"osc_a_wave\": 2", "\"osc_a_wave\": 2.5");
    return missingGene != reference && invalid != reference && decimal != reference
        && !darwin::readGenomeJson(missingGene) && !darwin::readGenomeJson(invalid)
        && !darwin::readGenomeJson(decimal) && !darwin::readGenomeJson("[1,2]")
        && !darwin::readGenomeJson("{broken");
}
