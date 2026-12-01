#include "DarkAgeGame.h"
#include <algorithm>
#include <cmath>

namespace Ashen
{
    WorldActor* Game::Nearest() const
    {
        WorldActor* result = nullptr;
        float best = 86 * 86;

        const auto actorQuery = scene.QueryActors();

        for (Actor* base : *actorQuery)
        {
            auto* actor = dynamic_cast<WorldActor*>(base);

            if (!actor || !actor->IsActive() || !actor->visible || !actor->CanInteract())
            {
                continue;
            }

            Vec2 contact = actor->WorldPosition();
            if (actor->kind == Kind::Residence)
            {
                contact.y += 52;
            }
            const float distance = DistanceSquared(contact, hero->position);

            if (distance < best && ClearPath(hero->position, contact))
            {
                result = actor;
                best = distance;
            }
        }

        return result;
    }

    std::wstring Game::NatureName(Nature nature) const
    {
        switch (nature)
        {
        case Nature::Guardian:
            return L"지키는 사람";
        case Nature::Giver:
            return L"나누는 사람";
        case Nature::Cautious:
            return L"신중하게 살피는 사람";
        default:
            return L"길을 걷는 사람";
        }
    }

    std::wstring Game::Description(const WorldActor& actor) const
    {
        return actor.InteractionPrompt();
    }

    std::wstring Game::VillageDirection(int targetTown) const
    {
        const int index = targetTown >= 0 && targetTown < static_cast<int>(TownWorld::Count)
                              ? targetTown
                              : TownWorld::Nearest(origin);
        const auto& town = TownWorld::Towns()[index];
        const ChunkKey nearest = town.center;
        const double dx = static_cast<double>(nearest.x - origin.x) * ChunkSize + 384 - hero->position.x;
        const double dy = static_cast<double>(nearest.y - origin.y) * ChunkSize + 410 - hero->position.y;
        const double x = CameraCos * dx - CameraSin * dy;
        const double y = CameraDepth * (CameraSin * dx + CameraCos * dy);
        const wchar_t* directions[] = {L"→", L"↘", L"↓", L"↙", L"←", L"↖", L"↑", L"↗"};
        const int sector = static_cast<int>(std::floor(std::atan2(y, x) / .785398163 + .5));
        const auto seconds = static_cast<unsigned long long>(
            (std::min)(1000000000.0, std::hypot(dx, dy) / TownWorld::PlayerSpeed));
        return std::wstring(town.name) + L" " + directions[(sector + 8) % 8] + L" · 중심까지 직선 약 " +
               std::to_wstring((seconds / 5) * 5) + L"초 · 좌표 (" + std::to_wstring(nearest.x) + L"," +
               std::to_wstring(nearest.y) + L") · M 마을 지도 / Q 원정";
    }

    void Game::Interact()
    {
        if (Dead())
        {
            return;
        }

        if (!dialogue.empty())
        {
            CloseDialogue();
            return;
        }

        WorldActor* actor = Nearest();

        if (actor && actor->Interact())
        {
            if (!requestedShop && actor->kind != Kind::Waypoint && actor->kind != Kind::Exploration &&
                actor->kind != Kind::TownBossGate)
            {
                dirty = true;
                Save();
            }
        }
    }

    bool Game::BeginConversation(WorldActor& actor)
    {
        conversation = actor.Id();
        if (actor.kind == Kind::Heir || actor.kind == Kind::Grave)
        {
            return false;
        }
        dialogue = L"“길을 따라가면 다른 마을과 여행자를 만날 수 있어요.”\n“마법 포탈은 직접 방문해 활성화할 "
                   L"수 있어요.”";
        ClearInput();
        return true;
    }

    void Game::Trade(bool buy)
    {
        if (Dead() || inputBlocked)
        {
            return;
        }
        const auto shop = tradingMerchant;
        if (buy)
        {
            BuyItem(shop, ItemId::Supplies);
        }
        else
        {
            SellSupplies(shop);
        }
    }

    void Game::Give()
    {
        if (Dead() || !dialogue.empty())
        {
            return;
        }

        WorldActor* actor = Nearest();

        if (actor && actor->kind == Kind::Citizen)
        {
            if (society.Give(*this, actor->memory))
            {
                Save();
            }
            return;
        }

        if (!actor || actor->kind != Kind::Settler)
        {
            return;
        }

        std::uint64_t& last = regions[actor->chunk].lastGiftLife;

        if (last == life.id)
        {
            Notify(L"이번 여정에서 이미 물자를 나누었습니다.");
            return;
        }

        if (supplies < 1)
        {
            Notify(L"나눌 물자가 없습니다. 길 주변의 물자를 찾아보세요.");
            return;
        }

        --supplies;
        ++life.gifts;
        last = life.id;

        ++regions[actor->chunk].aid;

        Notify(L"물자를 나누었습니다. 주민의 생활과 모험 기록에 반영됩니다.");
        dirty = true;
        Save();
    }

} // namespace Ashen
