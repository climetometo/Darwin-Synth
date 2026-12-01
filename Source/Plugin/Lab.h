#pragma once

#include "AudioBridge.h"
#include "Session.h"

#include <juce_core/juce_core.h>

#include <chrono>
#include <future>

namespace darwin {

class Lab {
public:
    enum class Poll { waiting, added, rejected };

    EvolutionSession session;
    PreviewPlayer preview;

    bool busy() const noexcept { return work_.valid(); }

    bool start(bool makeRoot, std::uint64_t seed, std::uint8_t parents, EvolutionSettings settings)
    {
        if (busy() || session.history().size() >= EvolutionSession::maxGenerations) return false;
        const auto* source = session.current();
        if (!makeRoot && (source == nullptr || parents == 0)) return false;
        const int from = makeRoot ? Generation::root : session.cursor();
        const auto population = makeRoot ? Population{} : source->population;
        work_ = std::async(std::launch::async, [=]() -> std::optional<Generation> {
            if (makeRoot) return Generation {Generation::root, seed, 0, settings, initialise(seed)};
            const auto result = breed(population, parents, seed, settings);
            if (!result) return std::nullopt;
            return Generation {from, seed, parents, settings, *result};
        });
        return true;
    }

    Poll poll()
    {
        if (!busy() || work_.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            return Poll::waiting;
        try {
            auto result = work_.get();
            if (result && session.append(std::move(*result))) return Poll::added;
        } catch (const std::exception&) {
            return Poll::rejected;
        }
        return Poll::rejected;
    }

    void audition(Genome genome)
    {
        const auto ticket = preview.begin();
        previews_.addJob([this, ticket, genome] {
            if (preview.wanted(ticket)) preview.publish(ticket, renderAudition(genome, PreviewPlayer::rate));
        });
    }

    void stop() noexcept { preview.begin(); }

private:
    std::future<std::optional<Generation>> work_;
    juce::ThreadPool previews_ {1};
};

} // namespace darwin
