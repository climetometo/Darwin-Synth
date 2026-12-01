#pragma once

#include "Genome.h"

#include <string>

namespace darwin {

struct Generation {
    static constexpr int root = -1;
    int parent = root;
    std::uint64_t seed = 0;
    std::uint8_t selectedParents = 0;
    EvolutionSettings settings;
    Population population;
};

struct Favourite {
    std::string label;
    Genome genome;
    int generation = Generation::root;
    int slot = -1;
};

class EvolutionSession {
public:
    static constexpr std::size_t maxGenerations = 128;
    static constexpr std::size_t maxFavourites = 128;

    bool append(Generation generation);
    bool visit(int generation) noexcept;
    bool saveFavourite(Favourite favourite);
    bool removeFavourite(int index);
    const Generation* current() const noexcept;
    const std::vector<Generation>& history() const noexcept { return history_; }
    const std::vector<Favourite>& favourites() const noexcept { return favourites_; }
    int cursor() const noexcept { return cursor_; }

private:
    std::vector<Generation> history_;
    std::vector<Favourite> favourites_;
    int cursor_ = Generation::root;
};

} // namespace darwin
