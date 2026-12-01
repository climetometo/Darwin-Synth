#pragma once

#include "../Source/Plugin/ProjectState.h"

inline bool verifyProjectState()
{
    using namespace darwin;
    ProjectState state;
    state.active = Genome::fromPatch(factoryPatches()[4].patch);
    state.factory = 4;
    const auto root = initialise(8347);
    if (!state.lab.append({Generation::root, 8347, 0, {}, root})) return false;
    const auto children = breed(root, 0x21, 0xf123456789abcdefULL, {});
    if (!children || !state.lab.append({0, 0xf123456789abcdefULL, 0x21, {}, *children})
        || !state.lab.visit(0) || !state.lab.saveFavourite({"Saved Phase 4 preset", children->candidates[1].genome, 1, 1}))
        return false;
    juce::MemoryBlock data;
    project::encode(state, data);
    const auto restored = project::decode(data.getData(), static_cast<int>(data.getSize()));
    if (!restored || !(restored->active == state.active) || restored->factory != 4 || restored->lab.cursor() != 0
        || restored->lab.history().size() != 2 || restored->lab.history()[1].seed != 0xf123456789abcdefULL
        || restored->lab.history()[1].parent != 0 || restored->lab.favourites().size() != 1
        || !(restored->lab.favourites()[0].genome == state.lab.favourites()[0].genome)) return false;
    juce::MemoryBlock rebuilt;
    project::encode(*restored, rebuilt);
    if (rebuilt != data) return false;
    return !project::decode(data.getData(), static_cast<int>(data.getSize()) - 1);
}
