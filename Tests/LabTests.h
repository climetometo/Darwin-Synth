#pragma once

#include "../Source/Core/Session.h"
#include "../Source/Plugin/AudioBridge.h"
#include "../Source/Plugin/Waveform.h"


void sessionTest()
{
    const auto root = initialise(1497);
    EvolutionSession session;
    require(session.append({Generation::root, 1497, 0, {}, root}), "root append");
    const auto original = root.candidates[1].genome;
    require(session.saveFavourite({"Lead", original, 0, 1}), "save favourite");
    require(!session.saveFavourite({"Duplicate", original, 0, 1}), "duplicate favourite accepted");
    const auto first = breed(root, 0x2a, 7801, {});
    const auto second = breed(root, 0x42, 7802, {});
    require(first && second, "branch generation failed");
    require(session.append({0, 7801, 0x2a, {}, *first}), "first branch append");
    require(session.visit(0), "visit root");
    require(session.append({0, 7802, 0x42, {}, *second}), "second branch append");
    require(session.cursor() == 2 && session.history()[1].parent == 0 && session.history()[2].parent == 0,
            "branch ancestry lost");
    require(session.history()[0].population.candidates[1].genome == original
        && session.favourites()[0].genome == original, "history or favourite was modified");
    require(!session.visit(99) && session.cursor() == 2, "invalid cursor altered state");
    require(!session.append({99, 7801, 0x2a, {}, *first}) && session.history().size() == 3, "invalid ancestry changed state");
    require(session.removeFavourite(0) && session.favourites().empty(), "remove favourite");
}

void previewTest()
{
    PreviewPlayer player;
    player.prepare(96000.0);
    const auto g = Genome::fromPatch(factoryPatches()[2].patch);
    const auto traced = summariseWaveform(renderAudition(g, PreviewPlayer::rate));
    const auto flat = summariseWaveform(StereoRender{});
    require(traced != flat, "real audition produced a flat trace");
    require(std::any_of(traced.begin(), traced.end(), [](auto bin) { return bin[0] < -.2f && bin[1] > .2f; }),
            "waveform extrema are missing");
    require(std::all_of(flat.begin(), flat.end(), [](auto bin) { return bin[0] == 0 && bin[1] == 0; }),
            "silent waveform drew synthetic activity");
    const auto ticket = player.begin();
    player.publish(ticket, renderAudition(g, PreviewPlayer::rate));
    std::array<float, 2048> a {}, b {};
    player.mix(a.data(), b.data(), static_cast<int>(a.size()));
    require(std::any_of(a.begin(), a.end(), [](float v) { return std::abs(v) > .01f; }), "preview is silent");
    player.begin();
    a.fill(0);
    b.fill(0);
    player.mix(a.data(), b.data(), static_cast<int>(a.size()));
    require(std::all_of(a.begin() + 64, a.end(), [](float v) { return v == 0; }), "preview didn't stop");
    const auto stale = player.begin();
    player.begin();
    a.fill(0);
    player.publish(stale, renderAudition(g, PreviewPlayer::rate));
    player.mix(a.data(), nullptr, static_cast<int>(a.size()));
    require(std::all_of(a.begin(), a.end(), [](float v) { return v == 0; }), "stale preview interrupted the active request");
}
