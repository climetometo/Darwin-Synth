#pragma once

#include "Session.h"

#include <juce_core/juce_core.h>

#include <cmath>

namespace darwin {

struct ProjectState {
    Genome active;
    int factory = 0;
    EvolutionSession lab;
};

namespace project {

constexpr int magic = 0x4E575244; // DRWN in little-endian order.
constexpr int version = 2;
constexpr int maxBytes = 256 * 1024;

inline void writeGenome(juce::MemoryOutputStream& out, const Genome& genome)
{
    for (float allele : genome.values) out.writeFloat(allele);
}

inline bool readGenome(juce::MemoryInputStream& in, Genome& genome)
{
    if (in.getNumBytesRemaining() < geneCount * sizeof(float)) return false;
    for (std::size_t i = 0; i < geneCount; ++i) {
        auto& allele = genome.values[i];
        allele = in.readFloat();
        if (!std::isfinite(allele) || geneSpecs()[i].clamp(allele) != allele) return false;
    }
    return true;
}

inline void writeFingerprint(juce::MemoryOutputStream& out, const Fingerprint& audio)
{
    for (const auto item : audio.shape) out.writeFloat(item);
    out.writeFloat(audio.rms);
    out.writeFloat(audio.peak);
    out.writeFloat(audio.nearCeiling);
    out.writeFloat(audio.correlation);
}

inline bool readFingerprint(juce::MemoryInputStream& in, Fingerprint& audio)
{
    if (in.getNumBytesRemaining() < (audio.shape.size() + 4) * sizeof(float)) return false;
    for (auto& item : audio.shape) {
        item = in.readFloat();
        if (!std::isfinite(item) || item < 0.0f || item > 4.0f) return false;
    }
    audio.rms = in.readFloat();
    audio.peak = in.readFloat();
    audio.nearCeiling = in.readFloat();
    audio.correlation = in.readFloat();
    return audio.playable() && audio.nearCeiling >= 0 && audio.correlation <= 1.001f;
}

inline void encode(const ProjectState& state, juce::MemoryBlock& data)
{
    juce::MemoryOutputStream out(data, false);
    out.writeInt(magic);
    out.writeInt(version);
    out.writeInt(state.factory);
    writeGenome(out, state.active);
    out.writeInt(state.lab.cursor());
    const auto& history = state.lab.history();
    out.writeInt(static_cast<int>(history.size()));
    for (const auto& generation : history) {
        out.writeInt(generation.parent);
        out.writeInt64(static_cast<juce::int64>(generation.seed));
        out.writeByte(static_cast<char>(generation.selectedParents));
        out.writeFloat(generation.settings.rate);
        out.writeFloat(generation.settings.strength);
        out.writeInt64(static_cast<juce::int64>(generation.settings.locks.genes.to_ullong()));
        out.writeInt(generation.population.attempts);
        for (const auto& candidate : generation.population.candidates) {
            writeGenome(out, candidate.genome);
            writeFingerprint(out, candidate.audio);
            out.writeByte(static_cast<char>(candidate.parents));
            out.writeBool(candidate.elite);
        }
    }
    const auto& favourites = state.lab.favourites();
    out.writeInt(static_cast<int>(favourites.size()));
    for (const auto& favourite : favourites) {
        out.writeInt(static_cast<int>(favourite.label.size()));
        out.write(favourite.label.data(), favourite.label.size());
        out.writeInt(favourite.generation);
        out.writeInt(favourite.slot);
        writeGenome(out, favourite.genome);
    }
}

inline std::optional<ProjectState> decode(const void* data, int size)
{
    if (data == nullptr || size < 8 || size > maxBytes) return std::nullopt;
    juce::MemoryInputStream in(data, static_cast<std::size_t>(size), false);
    const int format = in.readInt();
    const int revision = in.readInt();
    if (format == 1 && size == 8 && revision >= 0 && revision < factoryPatchCount)
        return ProjectState{Genome::fromPatch(factoryPatches()[revision].patch), revision, {}};
    if (format != magic || revision != version) return std::nullopt;

    ProjectState state;
    state.factory = in.readInt();
    if (state.factory < 0 || state.factory >= factoryPatchCount || !readGenome(in, state.active)
        || in.getNumBytesRemaining() < 8) return std::nullopt;
    const int cursor = in.readInt();
    const int count = in.readInt();
    if (count < 0 || count > int(EvolutionSession::maxGenerations)) return std::nullopt;
    if ((count == 0 && cursor != Generation::root) || (count != 0 && (cursor < 0 || cursor >= count)))
        return std::nullopt;
    for (int i = 0; i < count; ++i) {
        if (in.getNumBytesRemaining() < 33) return std::nullopt;
        Generation generation;
        generation.parent = in.readInt();
        generation.seed = static_cast<std::uint64_t>(in.readInt64());
        generation.selectedParents = static_cast<std::uint8_t>(in.readByte());
        generation.settings.rate = in.readFloat();
        generation.settings.strength = in.readFloat();
        const auto locks = static_cast<std::uint64_t>(in.readInt64());
        generation.population.attempts = in.readInt();
        if (!(generation.settings.rate >= 0 && generation.settings.rate <= 1)
            || !(generation.settings.strength >= 0 && generation.settings.strength <= 1)
            || (locks >> geneCount) != 0 || generation.population.attempts < 0 || generation.population.attempts > 2048)
            return std::nullopt;
        generation.settings.locks.genes = std::bitset<geneCount>(locks);
        for (auto& candidate : generation.population.candidates) {
            if (!readGenome(in, candidate.genome) || !readFingerprint(in, candidate.audio)
                || in.getNumBytesRemaining() < 2) return std::nullopt;
            candidate.parents = static_cast<std::uint8_t>(in.readByte());
            candidate.elite = in.readBool();
        }
        if (!state.lab.append(std::move(generation))) return std::nullopt;
    }
    if (count > 0) state.lab.visit(cursor);
    if (in.getNumBytesRemaining() < 4) return std::nullopt;
    const int favourites = in.readInt();
    if (favourites < 0 || favourites > int(EvolutionSession::maxFavourites)) return std::nullopt;
    for (int i = 0; i < favourites; ++i) {
        if (in.getNumBytesRemaining() < 4) return std::nullopt;
        const auto length = in.readInt();
        if (length <= 0 || length > 100 || in.getNumBytesRemaining() < length + 8) return std::nullopt;
        Favourite favourite;
        favourite.label.resize(static_cast<std::size_t>(length));
        if (in.read(favourite.label.data(), length) != length) return std::nullopt;
        favourite.generation = in.readInt();
        favourite.slot = in.readInt();
        if (!readGenome(in, favourite.genome) || !state.lab.saveFavourite(std::move(favourite))) return std::nullopt;
    }
    if (!in.isExhausted()) return std::nullopt;
    return state;
}

} // namespace project
} // namespace darwin
