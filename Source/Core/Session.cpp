#include "Session.h"

#include <algorithm>
#include <utility>

namespace darwin {

bool EvolutionSession::append(Generation generation)
{
    const int size = static_cast<int>(history_.size());
    if (history_.size() >= maxGenerations || generation.parent < Generation::root || generation.parent >= size)
        return false;
    if ((generation.parent == Generation::root) != (generation.selectedParents == 0)) return false;
    for (const auto& candidate : generation.population.candidates) {
        if (!candidate.audio.playable() || (candidate.parents & ~generation.selectedParents) != 0)
            return false;
    }
    history_.push_back(std::move(generation));
    cursor_ = size;
    return true;
}

bool EvolutionSession::visit(int generation) noexcept
{
    if (generation < 0 || static_cast<std::size_t>(generation) >= history_.size()) return false;
    cursor_ = generation;
    return true;
}

bool EvolutionSession::saveFavourite(Favourite favourite)
{
    if (favourites_.size() >= maxFavourites || favourite.label.empty() || favourite.label.size() > 100
        || favourite.generation < Generation::root || favourite.generation >= static_cast<int>(history_.size())
        || favourite.slot < -1 || favourite.slot >= Population::size
        || (favourite.generation == Generation::root) != (favourite.slot == -1))
        return false;
    if (std::any_of(favourites_.begin(), favourites_.end(), [&favourite](const Favourite& existing) {
            return existing.genome == favourite.genome;
        })) return false;
    favourites_.push_back(std::move(favourite));
    return true;
}

bool EvolutionSession::removeFavourite(int index)
{
    if (index < 0 || index >= static_cast<int>(favourites_.size())) return false;
    favourites_.erase(favourites_.begin() + index);
    return true;
}

const Generation* EvolutionSession::current() const noexcept
{
    return cursor_ == Generation::root ? nullptr : &history_[cursor_];
}

} // namespace darwin
