#include "AcceptanceChecks.h"
#include "DarkAgeGame.h"
#include "WorldActors.h"
#include "DarkAgeGeometry.h"
#include "WandPose.h"
#include "Facing.h"
#include "GltfModel.h"
#include "PoseMeshWorker.h"
#include <cmath>
#include <utility>

namespace Ashen
{
    void AcceptanceChecks::WandCasting(const std::function<void(bool, const char*)>& require)
    {
        const auto idle = WandAnimation::Sample(0, 0);
        const auto walking = WandAnimation::Sample(1, 0);
        const auto cast = WandAnimation::Sample(0, 4);
        require(idle.hand.y != walking.hand.y && cast.hand.y > idle.hand.y && cast.hand.z > idle.hand.z,
                "wand_hand_follows_walking_and_swings_forward_during_casting");
        const auto tip = WandAnimation::Tip(cast);
        const float length = std::sqrt((tip.x - cast.hand.x) * (tip.x - cast.hand.x) +
                                       (tip.y - cast.hand.y) * (tip.y - cast.hand.y) +
                                       (tip.z - cast.hand.z) * (tip.z - cast.hand.z));
        require(std::fabs(length - 46) < .001f, "wand_length_is_preserved_while_rotating_in_the_hand");
        std::vector<MeshCache::Vertex> native;
        bool finite = true;
        for (unsigned frame = 0; frame < WandAnimation::FrameCount; ++frame)
        {
            for (unsigned direction = 0; direction < Facing::Count; ++direction)
            {
                native.clear();
                AshenGeometry::Player(native, 1, static_cast<int>(direction), false, frame,
                                      Inventory().VisualArmorCode(), ItemId::IronStaff);
                for (const auto& vertex : native)
                {
                    finite = finite && std::isfinite(vertex.x) && std::isfinite(vertex.y);
                }
            }
        }
        require(finite && !native.empty(), "all_native_cast_and_carry_frames_generate_finite_geometry");
        GltfModel::Model model;
        GltfModel::Node upper;
        upper.name = "upperarm.L";
        GltfModel::Node forearm;
        forearm.name = "forearm.L";
        forearm.parent = 0;
        forearm.bind.translation = {0, .4f, 0};
        model.nodes = {upper, forearm};
        model.hierarchy = {0, 1};
        GltfModel::Primitive primitive;
        primitive.node = 1;
        primitive.doubleSided = true;
        for (const GltfModel::Vector point :
             {GltfModel::Vector{0, 0, 0}, GltfModel::Vector{.1f, 0, 0}, GltfModel::Vector{0, .1f, .1f}})
        {
            GltfModel::Vertex vertex;
            vertex.position = point;
            primitive.vertices.push_back(vertex);
        }
        primitive.indices = {0, 1, 2};
        model.primitives.push_back(primitive);
        GltfModel::ComputeRestBounds(model);
        GltfModel::Pose pose;
        pose.wandCarry = true;
        GltfModel::Projection projection;
        projection.heldWand = static_cast<int>(ItemId::IronStaff);
        std::vector<MeshCache::Vertex> holding, swinging;
        require(GltfModel::SupportsWandRig(model) && GltfModel::Project(model, pose, projection, holding),
                "forearm_only_rigs_support_a_bone_attached_wand");
        pose.wandCastFrame = 4;
        require(GltfModel::Project(model, pose, projection, swinging) && holding.size() == swinging.size(),
                "procedural_cast_layer_preserves_skinned_mesh_topology");
        bool changed = false;
        for (std::size_t i = 0; i < holding.size(); ++i)
        {
            changed = changed || std::fabs(holding[i].x - swinging[i].x) > .01f ||
                      std::fabs(holding[i].y - swinging[i].y) > .01f;
        }
        require(changed, "imported_arm_and_attached_wand_move_together");

        // The authored Cast clip has root/leg keys too: only the body subtree may override locomotion.
        {
            GltfModel::Model layered;
            layered.nodes.resize(4);
            layered.nodes[0].name = "root";
            layered.nodes[1].name = "body";
            layered.nodes[1].parent = 0;
            layered.nodes[2].name = "arm.L";
            layered.nodes[2].parent = 1;
            layered.nodes[3].name = "leg.L";
            layered.nodes[3].parent = 0;
            layered.hierarchy = {0, 1, 2, 3};
            for (unsigned node : {2u, 3u})
            {
                GltfModel::Primitive part;
                part.node = node;
                part.meshName = node == 2 ? "arm" : "leg";
                part.doubleSided = true;
                for (const auto point :
                     {GltfModel::Vector{0, 0, 0}, GltfModel::Vector{.2f, 0, 0}, GltfModel::Vector{0, .3f, 0}})
                {
                    GltfModel::Vertex v;
                    v.position = point;
                    part.vertices.push_back(v);
                }
                part.indices = {0, 1, 2};
                layered.primitives.push_back(std::move(part));
            }
            const auto channel = [](unsigned node, GltfModel::Rotation start, GltfModel::Rotation end)
            {
                GltfModel::Channel c;
                c.node = node;
                c.path = GltfModel::Path::Translation;
                c.times = {0, 1};
                c.values = {start, end};
                return c;
            };
            GltfModel::Clip walk, cast;
            walk.name = "Walk";
            walk.duration = 1;
            walk.channels = {channel(3, {0, 0, 0, 0}, {1, 0, 0, 0}),
                             channel(2, {0, 0, 0, 0}, {0, .3f, 0, 0})};
            cast.name = "Cast";
            cast.duration = 1;
            cast.channels = {channel(0, {50, 0, 0, 0}, {50, 0, 0, 0}), channel(3, {0, 0, 0, 0}, {0, 0, 0, 0}),
                             channel(2, {0, 0, 0, 0}, {0, 2, 0, 0})};
            auto run = walk;
            run.name = "Run";
            run.duration = .8f;
            layered.clips = {walk, cast, run};
            GltfModel::ComputeRestBounds(layered);
            const auto same =
                [](const std::vector<MeshCache::Vertex>& a, const std::vector<MeshCache::Vertex>& b)
            {
                if (a.size() != b.size())
                {
                    return false;
                }
                for (std::size_t i = 0; i < a.size(); ++i)
                {
                    if (std::fabs(a[i].x - b[i].x) > .0001f || std::fabs(a[i].y - b[i].y) > .0001f)
                    {
                        return false;
                    }
                }
                return true;
            };
            for (int movement : {0, 2})
            {
                GltfModel::Pose first;
                first.clip = movement;
                first.seconds = .1f;
                first.upperClip = 1;
                first.upperSeconds = .25f;
                auto second = first;
                second.seconds = .6f;
                GltfModel::Projection filter;
                filter.preserveOrigin = true;
                filter.meshSelection = {{"leg", true}};
                std::vector<MeshCache::Vertex> legA, legB, baseLeg, armA, armB, armC;
                require(GltfModel::Project(layered, first, filter, legA) &&
                            GltfModel::Project(layered, second, filter, legB) && !same(legA, legB),
                        "walking_and_running_legs_keep_animating_during_the_same_cast_pose");
                auto base = second;
                base.upperClip = -1;
                require(GltfModel::Project(layered, base, filter, baseLeg) && same(legB, baseLeg),
                        "cast_root_and_leg_channels_do_not_overwrite_locomotion");
                filter.meshSelection = {{"arm", true}};
                require(GltfModel::Project(layered, first, filter, armA) &&
                            GltfModel::Project(layered, second, filter, armB) && same(armA, armB),
                        "upper_body_cast_uses_its_own_clock_independent_of_walking_phase");
                second.upperSeconds = .75f;
                require(GltfModel::Project(layered, second, filter, armC) && !same(armB, armC),
                        "the_upper_body_still_swings_while_the_legs_walk");
            }

            AssetCatalog::Prepared before;
            before.model = std::make_shared<GltfModel::Model>();
            before.pose.clip = 0;
            before.pose.upperClip = 1;
            before.pose.upperSeconds = .2f;
            auto requested = before;
            requested.pose.seconds = .6f;
            requested.pose.upperSeconds = .4f;
            require(PoseMeshWorker::CanReuse(before, requested),
                    "a_late_layered_pose_can_preserve_both_animation_clocks");
            requested.pose.upperClip = -1;
            require(!PoseMeshWorker::CanReuse(before, requested),
                    "finishing_cast_does_not_keep_a_cached_casting_upper_body");
            requested = before;
            requested.pose.upperSeconds = 0;
            require(!PoseMeshWorker::CanReuse(before, requested),
                    "repeated_cast_does_not_start_with_the_previous_cast_end_pose");
        }

        Game game;
        game.headless = true;
        game.hero = &game.scene.Create<PlayerActor>(0, game);
        game.hero->position = {100, 600};
        auto& root = game.scene.Create<Actor>(0);
        game.chunks.emplace(ChunkKey{}, root.Id());
        auto& enemy = game.Spawn(Kind::Enemy, {}, root.Id(), {260, 600}, 0);
        enemy.health = 72;
        const auto shots = [&]()
        {
            unsigned count = 0;
            for (Actor* actor : game.scene.Snapshot())
            {
                auto* world = dynamic_cast<WorldActor*>(actor);
                if (world && world->IsActive() && world->kind == Kind::Projectile)
                {
                    ++count;
                }
            }
            return count;
        };
        game.Attack();
        require(game.hero->castRemaining > 0 && shots() == 0, "casting_begins_with_a_visible_windup");
        game.AdvanceCasting(.05f);
        require(shots() == 0, "windup_does_not_release_magic_early");
        game.AdvanceCasting(.10f);
        require(shots() == 1, "magic_releases_at_the_forward_swing");
        game.AdvanceCasting(.3f);
        require(shots() == 1, "one_cast_releases_exactly_one_projectile");
        game.ClearProjectiles();
        game.Attack();
        game.ReceiveDamage(1);
        game.AdvanceCasting(.3f);
        require(shots() == 0 && game.hero->castRemaining == 0, "getting_hit_cancels_an_unreleased_cast");
    }
} // namespace Ashen
