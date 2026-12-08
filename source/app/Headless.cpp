#include "app/Headless.h"

#include "mealkit/core/Log.h"
#include "mealkit/data/Tables.h"
#include "mealkit/game/Loadout.h"

#include <cstring>

using namespace mealkit;

namespace fusetag {

void Headless::startWorld(World& world, const game::MatchInfo& match, const Tuning& tuning, const scene::Scene& flatScene,
                          asset::ModelCache& models, u32 physicsThreads) {
    // Tables are read from files every match (per-match loading, engine docs/CODING_MODEL.md "Asset references and loading")
    GameTables tables;
    data::loadTable(tables.sets);
    data::loadTable(tables.herbs);
    data::loadTable(tables.perks);
    data::loadTable(tables.statues);
    data::loadTable(tables.flow);
    // Row references (sets → herbs): ids to row indices; a missing id is an error in the table, the herb stays unset
    std::vector<std::string> missing;
    for (u32 i = 0; i < tables.sets.size(); ++i)
        data::resolveRows(tables.sets.rows[i], {data::tableIndex(tables.herbs)}, &missing, "sets." + tables.sets.ids[i] + ".");
    for (const std::string& m : missing) MEALKIT_ERROR("tables/sets.table: unknown herb %s", m.c_str());
    std::vector<Loadout> loadouts(match.playerCount); // match start data (players who didn't send one get the first set)
    for (u32 p = 0; p < match.playerCount; ++p) game::readLoadout(match, p, loadouts[p]);
    systems::Composition composition;
    std::vector<std::string> errors;
    systems::loadComposition(composition, errors);
    for (const std::string& error : errors) MEALKIT_ERROR("%s", error.c_str());
    world.reset(match.seed, match.playerCount, tuning, tables, loadouts, composition, flatScene, models, reflect::tickRate(),
                physicsThreads);
}

// The bot AI in the simulation drives this player (sim/Bots.cpp), so --bot plays like the bots in empty seats
session::PlayerInput Headless::botInput(u32 tick, u8 player) {
    (void)tick;
    (void)player;
    GameInput g;
    g.buttons = kButtonAuto;
    session::PlayerInput pi;
    std::memcpy(pi.bytes, &g, sizeof(g));
    return pi;
}

void Headless::defaults(game::MatchOptions& options, const ProjectSettings& project) {
    if (options.port == 0) options.port = project.defaultPort;
    if (options.maxPlayers == 0) options.maxPlayers = project.defaultMaxPlayers;
}

} // namespace fusetag

MEALKIT_HEADLESS_GAME(fusetag::Headless)
