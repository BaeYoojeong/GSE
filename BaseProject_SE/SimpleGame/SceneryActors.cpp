#include "WorldActors.h"
#include "DarkAgeGame.h"
#include <algorithm>

namespace Ashen
{
    InteractiveActor::InteractiveActor(Game& owner, Kind kind) : WorldActor(owner, kind)
    {
    }

    bool InteractiveActor::CanInteract() const
    {
        return true;
    }

    HerbActor::HerbActor(Game& owner) : InteractiveActor(owner, Kind::Herb)
    {
    }

    bool HerbActor::Interact()
    {
        Game& game = Owner();
        auto* actor = this;

        if (game.supplies >= 99)
        {
            game.Notify(L"물자 가방이 가득 찼습니다.");
            return false;
        }

        game.regions[actor->chunk].harvested |= 1u << actor->slot;
        ++game.supplies;
        game.growth.lessons |= 1u;
        game.AddExperience(8);
        game.SpawnLoot(actor->chunk, actor->slot);

        game.scene.Destroy(actor->Id());
        game.Notify(L"채집 완료 · 물자 +1, 경험치 +8. 떨어진 보석과 도구에 다가가세요.");

        return true;
    }

    std::wstring HerbActor::InteractionPrompt() const
    {
        return L"E 채집 · 물자와 경험치 획득 / 떨어진 아이템에 다가가세요";
    }

    GraveActor::GraveActor(Game& owner) : InteractiveActor(owner, Kind::Grave)
    {
        active = visible = false;
    }

    bool GraveActor::Interact()
    {
        return false;
    }

    std::wstring GraveActor::InteractionPrompt() const
    {
        return L"";
    }

    SettlerActor::SettlerActor(Game& owner) : InteractiveActor(owner, Kind::Settler)
    {
    }

    bool SettlerActor::Interact()
    {
        return Owner().BeginConversation(*this);
    }

    std::wstring SettlerActor::InteractionPrompt() const
    {
        return L"E 생존자와 대화  /  G 물자 나누기";
    }

} // namespace Ashen
