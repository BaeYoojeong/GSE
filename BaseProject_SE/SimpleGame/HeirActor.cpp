#include "WorldActors.h"

namespace Ashen
{
    // Reserved class for source compatibility. The factory never activates these actors.
    HeirActor::HeirActor(Game& owner) : InteractiveActor(owner, Kind::Heir)
    {
        active = visible = false;
    }

    void HeirActor::OnUpdate(float)
    {
    }

    bool HeirActor::Interact()
    {
        return false;
    }

    std::wstring HeirActor::InteractionPrompt() const
    {
        return L"";
    }
} // namespace Ashen
