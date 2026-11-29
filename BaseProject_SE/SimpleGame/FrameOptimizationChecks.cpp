#include "AcceptanceChecks.h"
#include "SceneGraph.h"
#include "PoseMeshWorker.h"
#include <algorithm>

namespace Ashen
{
    namespace
    {
        class CountingActor : public Actor
        {
          public:
            unsigned ticks = 0;

            void Update(float) override
            {
                ++ticks;
            }
        };

        class SpawningActor : public Actor
        {
          public:
            explicit SpawningActor(SceneGraph& owner) : scene(owner)
            {
            }

            SceneGraph& scene;
            CountingActor* spawned = nullptr;

            void Update(float) override
            {
                if (!spawned)
                {
                    spawned = &scene.Create<CountingActor>(Id());
                }
            }
        };
    } // namespace

    void AcceptanceChecks::FrameOptimization(const std::function<void(bool, const char*)>& require)
    {
        AssetCatalog::Prepared pose;
        pose.model = std::make_shared<GltfModel::Model>();
        pose.key[0] = 0x474C5446;
        pose.pose.clip = 1;
        pose.key[5] = 2;
        auto requested = pose;
        requested.pose.seconds = 2;
        requested.pose.previousSeconds = 1;
        requested.pose.blend = .5f;
        requested.key[6] = 24;
        requested.key[9] = 99;
        require(PoseMeshWorker::CanReuse(pose, requested),
                "completed_pose_can_advance_animation_without_an_exact_clock_key_match");
        requested = pose;
        requested.projection.yawRadians = .785398163f;
        requested.key[7] = 1;
        require(!PoseMeshWorker::CanReuse(pose, requested),
                "previous_pose_must_never_override_the_current_facing");
        requested = pose;
        requested.pose.clip = 2;
        require(!PoseMeshWorker::CanReuse(pose, requested),
                "walking_idle_and_casting_poses_do_not_cross_action_boundaries");
        requested = pose;
        requested.model = std::make_shared<GltfModel::Model>();
        require(!PoseMeshWorker::CanReuse(pose, requested),
                "hot_reloaded_models_do_not_reuse_old_pose_geometry");
        requested = pose;
        requested.projection.meshSelection["new_outfit"] = true;
        require(!PoseMeshWorker::CanReuse(pose, requested),
                "changing_outfits_does_not_retain_the_previous_clothing_pose");
        requested = pose;
        requested.projection.heldWand = 1;
        require(!PoseMeshWorker::CanReuse(pose, requested),
                "changing_wands_does_not_retain_the_previous_weapon_pose");
        requested = pose;
        requested.pose.suppressRootRotation = true;
        require(!PoseMeshWorker::CanReuse(pose, requested),
                "root_rotation_rules_remain_part_of_pose_compatibility");

        auto timeline = std::make_shared<GltfModel::Model>();
        timeline->clips.resize(1);
        timeline->clips[0].duration = 1;
        AssetCatalog::Prepared earlier, previous, current;
        earlier.model = previous.model = current.model = timeline;
        earlier.pose.clip = previous.pose.clip = current.pose.clip = 0;
        earlier.pose.seconds = .2f;
        previous.pose.seconds = .8f;
        current.pose.seconds = .9f;
        require(!PoseMeshWorker::PreferFor(earlier, previous, current),
                "late_results_do_not_rewind_a_more_recently_displayed_animation_frame");
        current.pose.seconds = .05f;
        earlier.pose.seconds = .01f;
        require(PoseMeshWorker::PreferFor(earlier, previous, current),
                "loop_wrap_selects_the_closest_completed_frame_in_the_new_cycle");
        previous.pose.loop = current.pose.loop = false;
        require(!PoseMeshWorker::CanReuse(previous, current),
                "a_new_cast_cannot_reuse_the_end_pose_of_an_earlier_cast");

        SceneGraph scene;
        auto& first = scene.Create<CountingActor>(0);
        auto& root = scene.Create<Actor>(0);
        root.position = {40, 80};
        auto& child = scene.Create<CountingActor>(root.Id());
        child.position = {2, 3};
        const auto captured = scene.QueryActors();
        const auto same = scene.QueryActors();
        require(captured == same && captured->size() == 3 && (*captured)[0] == &first,
                "unchanged_scene_queries_reuse_a_stable_id_order");
        auto& newer = scene.Create<CountingActor>(0);
        require(captured->size() == 3 && scene.QueryActors()->size() == 4,
                "spawning_does_not_mutate_a_query_already_being_iterated");
        scene.Update(.02f);
        const auto world = child.WorldPosition();
        require(scene.Reparent(child.Id(), newer.Id()) && child.WorldPosition().x == world.x &&
                    child.WorldPosition().y == world.y,
                "cached_hierarchy_reparent_preserves_world_position");
        const auto hierarchy = scene.HierarchySnapshot();
        require(std::find(hierarchy.begin(), hierarchy.end(), &newer) <
                    std::find(hierarchy.begin(), hierarchy.end(), &child),
                "reparent_invalidates_parent_before_child_update_order");

        first.renderable = newer.renderable = child.renderable = true;
        first.position = {0, 200};
        newer.position = {0, 10};
        const auto all = scene.RenderSnapshot({0, 1});
        const auto filtered =
            scene.RenderSnapshot({0, 1}, [&](const Actor& actor) { return actor.Id() != child.Id(); });
        auto expected = all;
        expected.erase(std::remove(expected.begin(), expected.end(), &child), expected.end());
        require(filtered == expected, "culling_before_sort_keeps_the_same_visible_painter_order");
        newer.visible = false;
        require(scene.RenderSnapshot({0, 1}).size() == 1,
                "visibility_changes_are_not_hidden_by_topology_caching");
        newer.active = false;
        const auto ticks = child.ticks;
        scene.Update(.02f);
        require(child.ticks == ticks, "inactive_parent_still_suppresses_cached_child_updates");
        const auto childId = child.Id();
        scene.Destroy(newer.Id());
        scene.CollectDestroyed();
        require(!scene.Find(childId) && scene.QueryActors()->size() == 2,
                "destroy_and_collection_invalidate_cached_queries_without_dangling_entries");

        auto& spawner = scene.Create<SpawningActor>(0, scene);
        scene.Update(.02f);
        require(spawner.spawned && spawner.spawned->ticks == 0,
                "actors_spawned_during_update_wait_until_the_next_tick");
        scene.Update(.02f);
        require(spawner.spawned->ticks == 1,
                "next_tick_observes_newly_spawned_nodes_after_cache_invalidation");
        scene.Clear();
        require(scene.QueryActors()->empty() && scene.HierarchySnapshot().empty(),
                "clear_releases_all_cached_scene_orders");
    }
} // namespace Ashen
