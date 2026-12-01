#include "TownBosses.h"
#include "TownBossActors.h"
#include "DarkAgeGame.h"
#include "RenderProfiler.h"
#include "WorldScenery.h"
#include <algorithm>
#include <cmath>
#include <istream>
#include <ostream>

namespace Ashen
{
    namespace TownBossWorld
    {
        const std::array<TownBossDefinition, TownWorld::Count>& Regions()
        {
            static_assert(TownWorld::Count == 12, "Register a boss region when adding a town.");
            static const std::array<TownBossDefinition, TownWorld::Count> regions = {
                {{0,
                  {-7, -4},
                  L"밤별 봉인원",
                  L"밤하늘의 사자 아스테르",
                  true,
                  L"밤별 봉인원",
                  L"별갈기 각성",
                  BossForm::StarLion,
                  {BossPattern::LionRush, BossPattern::CometLine, BossPattern::Starfall},
                  {0.34f, 0.40f, 0.65f},
                  {0.94f, 0.78f, 0.43f},
                  {0.55f, 0.78f, 1.00f},
                  1.05f,
                  170,
                  160,
                  3,
                  1,
                  70.f},
                 {1,
                  {3, -6},
                  L"가시 왕좌",
                  L"장미가시 여왕 로잘린",
                  true,
                  L"가시 왕좌",
                  L"만개하는 가시 왕관",
                  BossForm::RoseQueen,
                  {BossPattern::ThornCarousel, BossPattern::PetalRing, BossPattern::RootLine},
                  {0.67f, 0.28f, 0.43f},
                  {0.91f, 0.72f, 0.45f},
                  {1.00f, 0.45f, 0.68f},
                  1.12f,
                  180,
                  170,
                  0,
                  7,
                  52.f},
                 {2,
                  {10, -6},
                  L"월류 수문",
                  L"달물결의 이무기 세이렌",
                  true,
                  L"월류 수문",
                  L"해일의 비늘",
                  BossForm::TideSerpent,
                  {BossPattern::TidalRush, BossPattern::ParallelWaves, BossPattern::MoonRing},
                  {0.23f, 0.61f, 0.66f},
                  {0.67f, 0.88f, 0.85f},
                  {0.44f, 0.91f, 1.00f},
                  1.18f,
                  200,
                  180,
                  5,
                  3,
                  80.f},
                 {3,
                  {-9, 2},
                  L"고목 회랑",
                  L"고목의 수호령 엘드란",
                  true,
                  L"고목 회랑",
                  L"깨어나는 녹색 뿔",
                  BossForm::ForestStag,
                  {BossPattern::AntlerCharge, BossPattern::RootLine, BossPattern::TailScythe},
                  {0.39f, 0.39f, 0.26f},
                  {0.62f, 0.73f, 0.40f},
                  {0.53f, 0.96f, 0.64f},
                  1.10f,
                  180,
                  170,
                  4,
                  0,
                  66.f},
                 {4,
                  {2, 2},
                  L"별빛 성소 · 달무리 정원",
                  L"성휘의 파수꾼 루미엘",
                  true,
                  L"달무리 정원",
                  L"왕관의 균열",
                  BossForm::SanctuaryGuardian,
                  {BossPattern::AstralWarp, BossPattern::Starfall, BossPattern::Cross},
                  {0.90f, 0.90f, 0.96f},
                  {0.88f, 0.67f, 0.32f},
                  {0.37f, 0.86f, 0.96f},
                  1.00f,
                  150,
                  150,
                  0,
                  3,
                  48.f},
                 {5,
                  {8, 2},
                  L"수정 심장",
                  L"자수정 거인 아메티스",
                  true,
                  L"수정 심장",
                  L"깨어진 수정 심장",
                  BossForm::AmethystGolem,
                  {BossPattern::SeismicMarch, BossPattern::CrystalGrid, BossPattern::Pulse},
                  {0.48f, 0.35f, 0.64f},
                  {0.75f, 0.63f, 0.88f},
                  {0.85f, 0.57f, 1.00f},
                  1.25f,
                  230,
                  210,
                  3,
                  1,
                  68.f},
                 {6,
                  {-3, 6},
                  L"천둥바람 언덕",
                  L"초원의 천둥날개 그리온",
                  true,
                  L"천둥바람 언덕",
                  L"번개 깃의 비상",
                  BossForm::MeadowGryphon,
                  {BossPattern::SkyDive, BossPattern::LightningFork, BossPattern::WindSpokes},
                  {0.67f, 0.57f, 0.31f},
                  {0.96f, 0.86f, 0.62f},
                  {1.00f, 0.90f, 0.38f},
                  1.12f,
                  190,
                  180,
                  0,
                  1,
                  74.f},
                 {7,
                  {-14, -6},
                  L"서리꽃 빙정",
                  L"서리꽃 여제 니베아",
                  true,
                  L"서리꽃 빙정",
                  L"눈보라의 날개",
                  BossForm::FrostMoth,
                  {BossPattern::BlizzardOrbit, BossPattern::FrostGarden, BossPattern::ParallelWaves},
                  {0.76f, 0.86f, 0.96f},
                  {0.58f, 0.72f, 0.91f},
                  {0.67f, 0.94f, 1.00f},
                  1.20f,
                  220,
                  200,
                  4,
                  3,
                  55.f},
                 {8,
                  {6, -7},
                  L"월경 수면",
                  L"호수의 달등껍질 셀레네",
                  true,
                  L"월경 수면",
                  L"보름달의 공명",
                  BossForm::LunarTurtle,
                  {BossPattern::MoonShellRoll, BossPattern::MoonRing, BossPattern::Starfall},
                  {0.35f, 0.57f, 0.69f},
                  {0.82f, 0.85f, 0.94f},
                  {0.63f, 0.85f, 1.00f},
                  1.18f,
                  210,
                  195,
                  5,
                  3,
                  78.f},
                 {9,
                  {15, 2},
                  L"태양의 모래제단",
                  L"모래왕 스카라",
                  true,
                  L"태양의 모래제단",
                  L"타오르는 꼬리 수정",
                  BossForm::SunScorpion,
                  {BossPattern::BurrowAmbush, BossPattern::TailScythe, BossPattern::SandBursts},
                  {0.66f, 0.39f, 0.23f},
                  {0.93f, 0.71f, 0.37f},
                  {1.00f, 0.55f, 0.28f},
                  1.30f,
                  260,
                  230,
                  6,
                  3,
                  78.f},
                 {10,
                  {-15, 2},
                  L"회오리 둥지",
                  L"회오리 현자 제피르",
                  true,
                  L"회오리 둥지",
                  L"폭풍 깃의 전개",
                  BossForm::WindOwl,
                  {BossPattern::GaleStrafe, BossPattern::WindSpokes, BossPattern::LightningFork},
                  {0.39f, 0.57f, 0.51f},
                  {0.78f, 0.83f, 0.62f},
                  {0.55f, 1.00f, 0.81f},
                  1.22f,
                  230,
                  210,
                  4,
                  7,
                  60.f},
                 {11,
                  {9, 7},
                  L"새벽 등대터",
                  L"해오름의 등대룡 아우렐",
                  true,
                  L"새벽 등대터",
                  L"금빛 해류의 해방",
                  BossForm::DawnDragon,
                  {BossPattern::DawnBreath, BossPattern::DawnFan, BossPattern::CometLine},
                  {0.46f, 0.62f, 0.71f},
                  {0.96f, 0.70f, 0.43f},
                  {1.00f, 0.77f, 0.51f},
                  1.35f,
                  300,
                  260,
                  5,
                  1,
                  88.f}}};
            return regions;
        }

        bool Available(unsigned town)
        {
            return town < TownWorld::Count && Regions()[town].available;
        }

        bool Reserved(ChunkKey chunk)
        {
            return At(chunk) != nullptr;
        }

        const TownBossDefinition* At(ChunkKey chunk)
        {
            for (const auto& region : Regions())
            {
                if (region.available && region.arena == chunk)
                {
                    return &region;
                }
            }
            return nullptr;
        }

        bool MonsterExclusion(ChunkKey chunk)
        {
            for (const auto& region : Regions())
            {
                if (region.available && chunk.x >= region.arena.x - 1 && chunk.x <= region.arena.x + 1 &&
                    chunk.y >= region.arena.y - 1 && chunk.y <= region.arena.y + 1)
                {
                    return true;
                }
            }
            return false;
        }

        Location Center(unsigned town)
        {
            return {Regions()[town % TownWorld::Count].arena, {384, 384}};
        }

        Location Entrance(unsigned town)
        {
            return {Regions()[town % TownWorld::Count].arena, {384, 96}};
        }
    } // namespace TownBossWorld

    bool TownBosses::Defeated(unsigned town) const
    {
        return town < TownWorld::Count && (defeated & (1u << town)) != 0;
    }

    const WorldActor* TownBosses::Boss(const Game& game) const
    {
        if (activeTown < 0)
        {
            return nullptr;
        }
        const auto actors = game.scene.QueryActors();
        for (const Actor* base : *actors)
        {
            const auto* actor = dynamic_cast<const WorldActor*>(base);
            if (actor && actor->kind == Kind::TownBoss && actor->slot == activeTown && actor->IsActive())
            {
                return actor;
            }
        }
        return nullptr;
    }

    std::wstring TownBosses::Direction(const Game& game) const
    {
        const auto town = static_cast<unsigned>(TownWorld::Nearest(game.PlayerLocation().chunk));
        const auto& definition = TownBossWorld::Regions()[town];
        const auto entry = game.ScenePosition(TownBossWorld::Entrance(town));
        const auto player = game.Hero().WorldPosition();
        const float x = CameraCos * (entry.x - player.x) - CameraSin * (entry.y - player.y);
        const float y = CameraDepth * (CameraSin * (entry.x - player.x) + CameraCos * (entry.y - player.y));
        const int sector = static_cast<int>(std::lround(std::atan2(y, x) / .785398163f));
        const wchar_t* arrows[] = {L"→", L"↘", L"↓", L"↙", L"←", L"↖", L"↑", L"↗"};
        return L"보스 " + std::wstring(arrows[(sector + 8) % 8]) + L" " + definition.mapName;
    }

    void TownBosses::Spawn(Game& game, ChunkKey chunk, ActorId parent)
    {
        for (const auto& region : TownBossWorld::Regions())
        {
            if (!region.available || !(region.arena == chunk))
            {
                continue;
            }
            auto& gate = game.Spawn(Kind::TownBossGate, chunk, parent,
                                    TownBossWorld::Entrance(region.town).local, region.town);
            gate.radius = 190;
            for (int i = 0; i < 8; ++i)
            {
                const float angle = i * .785398163f;
                Vec2 point = {384 + std::cos(angle) * 332, 384 + std::sin(angle) * 332};
                if (point.y < 115)
                {
                    continue; // A wide northern entrance stays open.
                }
                auto& prop =
                    game.Spawn(Kind::Scenery, chunk, parent, point, static_cast<int>(region.town % 4));
                prop.variant = i % 2 ? region.decorationB : region.decorationA;
                prop.solid = false;
            }
        }
    }

    bool TownBosses::Start(Game& game, unsigned town)
    {
        if (!TownBossWorld::Available(town) || !game.hero || game.Dead() || game.Paused() ||
            !game.StorageHealthy())
        {
            return false;
        }
        const auto& definition = TownBossWorld::Regions()[town];
        const auto entry = TownBossWorld::Entrance(town);
        if (DistanceSquared(game.hero->position, game.Relative(entry)) > 86 * 86)
        {
            return false;
        }
        if (Active(town))
        {
            ResetBattle(game, "gate_retreat");
            game.Notify(definition.bossName + L" 도전을 중단했습니다. E로 다시 도전할 수 있습니다.");
            return true;
        }
        const auto parent = game.chunks.find(entry.chunk);
        if (parent == game.chunks.end())
        {
            return false;
        }
        ResetBattle(game, "new_challenge");
        activeTown = static_cast<int>(town);
        maximumHealth =
            (std::clamp)(game.ShotDamage() / game.ShotCooldown() * 18, 900.f, 1800.f) * definition.strength;
        game.ClearProjectiles();
        game.ClearInput();
        game.hero->position = game.Relative({entry.chunk, {384, 160}});
        auto& boss =
            game.Spawn(Kind::TownBoss, entry.chunk, parent->second, TownBossWorld::Center(town).local, town);
        boss.health = maximumHealth;
        boss.radius = 240;
        boss.cooldown = 2.2f;
        game.immunity = (std::max)(game.immunity, 1.2f);
        game.Notify(definition.bossName + L" 도전 · 바닥 예고 회피 · C 달리기 · 1 포션");
        RenderProfiler::Event("town_boss_start",
                              "town=" + std::to_string(town) + " hp=" + std::to_string(maximumHealth));
        return true;
    }

    void TownBosses::Update(Game& game)
    {
        if (activeTown < 0)
        {
            return;
        }
        const auto& definition = TownBossWorld::Regions()[static_cast<unsigned>(activeTown)];
        const auto center = TownBossWorld::Center(definition.town);
        const auto player = game.PlayerLocation();
        if (game.Dead() || !(player.chunk == center.chunk) ||
            DistanceSquared(player.local, center.local) > 324 * 324)
        {
            ResetBattle(game, game.Dead() ? "death" : "left_arena");
            if (!game.Dead())
            {
                game.Notify(definition.mapName + L"을(를) 벗어나 도전이 초기화되었습니다.");
            }
        }
    }

    void TownBosses::ResetBattle(Game& game, const char* reason)
    {
        if (activeTown < 0)
        {
            return;
        }
        const int town = activeTown;
        const auto actors = game.scene.QueryActors();
        for (Actor* base : *actors)
        {
            const auto* actor = dynamic_cast<const WorldActor*>(base);
            if (actor && actor->kind == Kind::TownBoss)
            {
                game.scene.Destroy(actor->Id());
            }
        }
        activeTown = -1;
        RenderProfiler::Event("town_boss_reset", "town=" + std::to_string(town) + " reason=" + reason);
    }

    void TownBosses::Damage(Game& game, WorldActor& boss, float amount)
    {
        const unsigned town = static_cast<unsigned>(boss.slot);
        if (town >= TownWorld::Count || boss.kind != Kind::TownBoss || !Active(town) || !boss.IsActive() ||
            !std::isfinite(amount) || amount <= 0)
        {
            return;
        }
        if (const auto* moving = dynamic_cast<const TownBossActor*>(&boss); moving && !moving->Targetable())
        {
            return;
        }
        const auto& definition = TownBossWorld::Regions()[town];
        const bool wasEnraged = boss.health <= maximumHealth * .5f;
        boss.health = (std::max)(0.f, boss.health - amount);
        boss.flash = .18f;
        if (boss.health > 0)
        {
            if (!wasEnraged && boss.health <= maximumHealth * .5f)
            {
                game.Notify(definition.bossName + L" II · " + definition.phaseName);
                RenderProfiler::Event("town_boss_phase", "town=" + std::to_string(town) + " phase=2");
            }
            return;
        }
        const bool first = !Defeated(town);
        defeated |= 1u << town;
        activeTown = -1;
        if (auto* animated = dynamic_cast<TownBossActor*>(&boss))
        {
            animated->BeginDefeat();
        }
        else
        {
            game.scene.Destroy(boss.Id());
        }
        ++game.life.kills;
        game.growth.lessons |= 2u;
        if (first)
        {
            game.society.playerCoins = (std::min)(1000000, game.society.playerCoins + definition.coins);
            game.growth.weapon = (std::min)(Game::MaxWeapon, game.growth.weapon + 1);
            game.AddExperience(definition.experience);
        }
        game.dirty = true;
        const bool saved = game.Save();
        game.Notify(!saved  ? definition.bossName + L" 격파 · 저장 실패, F8로 재시도하세요."
                    : first ? definition.bossName + L" 첫 격파 · 동전 +" + std::to_wstring(definition.coins) +
                                  L" · 경험치 +" + std::to_wstring(definition.experience) + L" · 마법봉 +1"
                            : definition.bossName + L" 재도전 완료 · 첫 보상은 이미 받았습니다.");
        RenderProfiler::Event("town_boss_defeated", "town=" + std::to_string(town) +
                                                        " first=" + std::to_string(first) +
                                                        " saved=" + std::to_string(saved));
    }

    bool TownBosses::Read(std::istream& in)
    {
        std::string marker;
        std::uint32_t mask = 0;
        if (!(in >> marker >> mask) || marker != "TOWN_BOSSES_V1" || mask >= (1u << TownWorld::Count))
        {
            return false;
        }
        defeated = mask;
        activeTown = -1;
        return true;
    }

    void TownBosses::Write(std::ostream& out) const
    {
        out << "TOWN_BOSSES_V1 " << defeated << '\n';
    }
} // namespace Ashen
