#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "AcceptanceChecks.h"
#include "DarkAgeGame.h"
#include "WorldMap.h"
#include "WorldAtlas.h"
#include <filesystem>
#include <sstream>

namespace Ashen
{
    void AcceptanceChecks::MapAndWaypoints(Game& game, const std::function<void(bool, const char*)>& require)
    {
        Waypoints state;
        require(!state.Active(0) && state.Activate(0) && !state.Activate(0) &&
                    !state.Activate(TownWorld::Count),
                "waypoint_activation_is_bounded_and_idempotent");
        std::ostringstream encoded;
        state.Write(encoded);
        Waypoints decoded;
        std::istringstream input(encoded.str());
        require(decoded.Read(input) && decoded.Active(0), "waypoint_state_roundtrip");
        std::istringstream corrupt("WAYPOINTS_V1 4096");
        require(!decoded.Read(corrupt) && decoded.Active(0), "invalid_waypoint_mask_preserves_old_state");
        require(
            state.Revealed(Waypoints::Position(0).chunk) && !state.Revealed(Waypoints::Position(1).chunk) &&
                state.Revealed(Waypoints::Position(0).chunk) &&
                !state.Revealed(Waypoints::Position(4).chunk) && !state.Revealed({1000000000, -1000000000}),
            "activated_portal_reveals_its_complete_atlas_region");
        require(state.ActiveMask() == 1 && decoded.Revealed(Waypoints::Position(0).chunk),
                "discovery_is_derived_from_the_existing_persisted_waypoint_mask");
        WorldMap::Overview();
        const auto originalWaypoints = game.waypoints;
        game.waypoints = {};
        const auto silhouette = WorldMap::BuildImage(game);
        for (unsigned town = 0; town < TownWorld::Count; ++town)
        {
            const auto point = WorldMap::Marker(town);
            require(WorldMap::Hit(game, point.x, point.y) < 0,
                    "undiscovered_portals_are_not_clickable_on_the_map");
        }
        game.waypoints.Activate(0);
        const auto revealed = WorldMap::BuildImage(game);
        require(revealed != silhouette && !game.waypoints.Revealed(Waypoints::Position(1).chunk),
                "one_portal_changes_the_map_without_unlocking_other_regions");
        const auto first = WorldMap::Marker(0), second = WorldMap::Marker(1);
        require(WorldMap::Hit(game, first.x, first.y) == 0 && WorldMap::Hit(game, second.x, second.y) < 0,
                "revealed_and_hidden_portal_hit_testing_matches_the_active_mask");
        for (unsigned town = 0; town < TownWorld::Count; ++town)
        {
            game.waypoints.Activate(town);
            const auto point = WorldMap::Marker(town);
            require(WorldMap::Hit(game, point.x, point.y) == static_cast<int>(town),
                    "active_map_portal_markers_share_their_click_coordinates");
        }
        game.waypoints = originalWaypoints;
        require(WorldMap::Hit(game, WorldMap::Left - 1, WorldMap::Top) < 0 &&
                    WorldMap::TravelButton(WorldMap::TravelLeft + 20, WorldMap::TravelTop + 10) &&
                    !WorldMap::TravelButton(WorldMap::TravelLeft - 1, WorldMap::TravelTop),
                "map_background_and_travel_button_are_distinct");
        const auto pixels = WorldMap::BuildImage(game);
        require(pixels.size() == WorldMap::Width * WorldMap::Height * 4 &&
                    pixels == WorldMap::BuildImage(game),
                "map_image_is_deterministic_and_sized");
        require(!WorldMap::Contains(WorldMap::TravelLeft + 20, WorldMap::TravelTop + 10),
                "travel_button_stays_outside_map_drag_area");
        const auto densePixels = WorldMap::BuildImage(game, 1812, 822);
        require(densePixels.size() == 1812u * 822u * 4u, "map_raster_supports_physical_display_density");
        bool opaque = true;
        for (std::size_t index = 3; index < pixels.size(); index += 4)
        {
            opaque &= pixels[index] == 255;
        }
        require(opaque, "map_rgba_image_is_opaque");

        const Location previous = game.Absolute(game.hero->position);
        const Vec2 oldCamera = game.camera;
        const float previousHealth = game.health;
        const auto relocate = [&](const Location& location)
        {
            game.origin = location.chunk;
            game.hero->position = location.local;
            game.camera = location.local;
            game.Stream();
        };
        require(!game.TravelToWaypoint(1) && game.Absolute(game.hero->position).chunk == previous.chunk &&
                    !game.ActivateWaypoint(1),
                "locked_or_remote_portals_cannot_be_used");
        relocate(Waypoints::Position(0));
        require(game.ActivateWaypoint(0) && game.waypoints.Active(0), "nearby_portal_activates_and_saves");
        relocate(Waypoints::Position(1));
        require(game.ActivateWaypoint(1), "another_portal_requires_a_physical_visit");
        require(game.TravelToWaypoint(0) && game.PlayerLocation().chunk == Waypoints::Position(0).chunk &&
                    DistanceSquared(game.PlayerLocation().local, Waypoints::Position(0).local) <= 105 * 105 &&
                    game.Walkable(game.hero->position, 16),
                "activated_portal_travel_uses_a_walkable_arrival");
        relocate({{1000000000, -1000000000}, {384, 400}});
        require(game.TravelToWaypoint(0) && game.PlayerLocation().chunk == Waypoints::Position(0).chunk,
                "portal_travel_preserves_large_world_chunk_precision");
        game.health = 0;
        require(!game.TravelToWaypoint(0), "dead_player_cannot_use_portal");
        game.health = previousHealth;
        relocate(previous);
        game.camera = oldCamera;
        game.requestedMap = -1;
        require(game.Save(), "waypoints_saved_before_legacy_inventory_migration_check");

        MapExploration trail;
        const Location start = {TownWorld::Towns()[TownWorld::StartingTown].center, {384, 656}};
        require(trail.Visit(start) && trail.Visible(start) && !trail.Visible(Waypoints::Position(0)),
                "starting_sight_reveals_only_the_sanctuary_surroundings");
        const auto firstRevision = trail.Revision();
        trail.Visit(start);
        require(trail.Revision() == firstRevision, "stationary_discovery_does_not_invalidate_map_texture");
        for (int x = 384; x < 1500; x += 24)
        {
            trail.Visit(WorldSociety::Locate(start.chunk, {static_cast<float>(x), 656}));
        }
        require(trail.Visible(WorldSociety::Locate(start.chunk, {1000, 656})) &&
                    !trail.Visible(WorldSociety::Locate(start.chunk, {1000, 200})),
                "walked_route_stays_visible_without_revealing_the_whole_chunk");
        trail.Visit({{-2, -3}, {2, 2}});
        require(trail.Visible({{-3, -4}, {760, 760}}), "exploration_crosses_negative_chunk_seams");
        std::ostringstream explorationSave;
        trail.Write(explorationSave);
        MapExploration restored;
        std::istringstream explorationInput(explorationSave.str());
        require(restored.Read(explorationInput) && restored.Visible(start) &&
                    restored.Visible(WorldSociety::Locate(start.chunk, {1000, 656})),
                "exploration_survives_a_save_roundtrip");
        std::istringstream invalidExploration("MAP_EXPLORATION_V1 2 0 0 1 0 0 1");
        require(!restored.Read(invalidExploration) && restored.Visible(start),
                "corrupt_exploration_cannot_replace_valid_discovery");
        for (unsigned from = 0; from < TownWorld::Count; ++from)
        {
            for (unsigned to = 0; to < TownWorld::Count; ++to)
            {
                if (from == to)
                {
                    continue;
                }
                ChunkKey next;
                require(WorldAtlas::NextStep(TownWorld::Towns()[from].center, TownWorld::Towns()[to].center,
                                             next) &&
                            WorldAtlas::Traversable(next),
                        "every_town_has_a_land_route_to_every_other_town");
            }
        }
        require(game.Save(), "v10_world_and_exploration_committed_together");
    }
} // namespace Ashen
