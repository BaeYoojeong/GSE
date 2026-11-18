#include "AcceptanceChecks.h"
#include "DarkAgeGame.h"
#include "WorldActors.h"
#include "DarkAgeGeometry.h"
#include "WandPose.h"
#include "Facing.h"
#include "GltfModel.h"
#include <cmath>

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
