#include "WorldActors.h"
#include "DarkAgeGame.h"

namespace Ashen
{
    FixedMerchantActor::FixedMerchantActor(Game& game) : InteractiveActor(game, Kind::FixedMerchant)
    {
    }

    bool FixedMerchantActor::Interact()
    {
        auto& game = Owner();
        if (!game.Shopkeeper(Id()))
        {
            return false;
        }
        game.requestedShop = Id();
        game.ClearInput();
        return true;
    }

    std::wstring FixedMerchantActor::InteractionPrompt() const
    {
        return L"E 가판대 상인 · 마법봉·방어구·음식 거래";
    }
} // namespace Ashen
