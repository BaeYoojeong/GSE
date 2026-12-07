#include "TitleScreen.h"
#include "DarkAgeRenderer.h"
#include "MagicalTheme.h"
#include "UiImage.h"
#include "GameAudio.h"
#include <algorithm>
#include <cmath>

namespace TitleScreen
{
    namespace
    {
        unsigned background = 0;
        int selected = 1, pressed = -1;
        bool canContinue = false;
        float elapsed = 0;
        Action pending = Action::None;
        std::wstring error;

        struct Button
        {
            float x, y, w, h;
            const wchar_t* label;
        };

        // Normalized from the approved 1672 x 941 title image to the 1280 x 720 canvas.
        // The existing inventory/map coordinate space remains centered at (500, 350).
        constexpr Button buttons[] = {{-44, 370, 390, 79, L"계속하기"},
                                      {-44, 468, 390, 69, L"처음부터"},
                                      {-44, 560, 390, 69, L"종료하기"}};

        int Hit(float x, float y)
        {
            for (int i = 0; i < 3; ++i)
            {
                const auto& b = buttons[i];
                if ((i || canContinue) && x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h)
                {
                    return i;
                }
            }
            return -1;
        }

        void Choose(int index)
        {
            if (index < 0 || index > 2 || (!index && !canContinue))
            {
                return;
            }
            pending = index == 0 ? Action::Continue : index == 1 ? Action::NewGame : Action::Exit;
            GameAudio::Play(GameAudio::Cue::Confirm);
        }

        void Move(int direction)
        {
            do
            {
                selected = (selected + direction + 3) % 3;
            } while (!selected && !canContinue);
            GameAudio::Play(GameAudio::Cue::Click);
        }
    } // namespace

    void Initialize()
    {
        background = UiImage::Load(L"Assets/UI/TitlePixel.png");
    }

    void Open(bool savedGame)
    {
        canContinue = savedGame;
        selected = savedGame ? 0 : 1;
        pressed = -1;
        pending = Action::None;
        error.clear();
        elapsed = 0;
    }

    void Shutdown()
    {
        AshenRenderer::DeleteImage(background);
        background = 0;
    }

    void Update(float seconds)
    {
        elapsed = std::fmod(elapsed + (std::clamp)(seconds, 0.f, .1f), 60.f);
    }

    void Render(float revealOpacity)
    {
        using namespace AshenRenderer;
        using namespace MagicalTheme;
        BeginUiFrame();
        if (background)
        {
            Image(UiLeft, UiTop, Width, Height, background);
        }
        else
        {
            Panel(UiLeft, UiTop, Width, Height, Deep);
            Text(-10, 74, L"마법소녀", 38, Paper);
            Text(-10, 124, L"겜도카 겜기카", 54, Lavender);
            Text(-10, 198, L"겜소공과 함께하는 마법소녀 육성", 19, Paper);
        }
        for (int index = 0; index < 3; ++index)
        {
            const auto& button = buttons[index];
            const bool enabled = index != 0 || canContinue;
            const bool active = enabled && selected == index;
            // Opaque native panels cover the reference image's baked menu, including its selection star.
            // Labels, disabled states and selection are real UI, rather than decorative image hitboxes.
            Panel(button.x - 7, button.y - 5, button.w + 14, button.h + 10, Deep);
            Panel(button.x + 2, button.y + 4, button.w, button.h, {Deep.r, Deep.g, Deep.b, .8f});
            Panel(button.x, button.y, button.w, button.h, active ? Paper : enabled ? Border : Muted);
            Panel(button.x + 2, button.y + 2, button.w - 4, button.h - 4, Deep);
            Panel(button.x + 5, button.y + 5, button.w - 10, button.h - 10,
                  active ? Color{.29f, .17f, .48f, 1} : Night);
            Text(button.x + (button.w - 120) / 2, button.y + (button.h - 34) / 2, button.label, 28,
                 enabled ? Paper : Muted);
        }
        const auto& b = buttons[selected];
        const float alpha = .72f + .18f * std::sin(elapsed * 3);
        const Color edge = {1, .89f, .67f, alpha};
        // A single selection frame tracks both mouse and keyboard; the illustration itself stays unchanged.
        Panel(b.x + 9, b.y + 5, b.w - 18, 2, edge);
        Panel(b.x + 9, b.y + b.h - 7, b.w - 18, 2, edge);
        Panel(b.x + 5, b.y + 9, 2, b.h - 18, edge);
        Panel(b.x + b.w - 7, b.y + 9, 2, b.h - 18, edge);
        const float starY = b.y + b.h / 2;
        Panel(b.x - 15, starY - 7, 4, 14, Paper);
        Panel(b.x - 20, starY - 2, 14, 4, Paper);
        if (!error.empty())
        {
            Window(370, 585, 650, 74);
            Text(388, 600, error, 16, Rose);
            Text(388, 626, L"저장 폴더와 실행 중인 다른 게임을 확인해 주세요.", 14, Paper);
        }
        Panel(UiLeft, UiTop + Height - 32, Width, 32, Deep);
        Text(UiLeft + 18, UiTop + Height - 24, L"F11 소리 켜기/끄기 · -/+ 배경음 · ,/. 효과음", 13, Paper);
        Text(UiLeft + 650, UiTop + Height - 24, GameAudio::Status(), 13, Paper);
        if (revealOpacity > 0)
        {
            Panel(UiLeft, UiTop, Width, Height, {0, 0, 0, (std::clamp)(revealOpacity, 0.f, 1.f)});
        }
        EndFrame();
    }

    void Arrow(WorldScene::SpecialKey key, bool down)
    {
        if (!down)
        {
            return;
        }
        if (key == WorldScene::SpecialKey::Up || key == WorldScene::SpecialKey::Left)
        {
            Move(-1);
        }
        else if (key == WorldScene::SpecialKey::Down || key == WorldScene::SpecialKey::Right)
        {
            Move(1);
        }
    }

    void Key(unsigned char key, bool down)
    {
        if (!down)
        {
            return;
        }
        if (key == '\r' || key == ' ')
        {
            Choose(selected);
        }
        else if (key == 'w' || key == 'W')
        {
            Move(-1);
        }
        else if (key == 's' || key == 'S' || key == '\t')
        {
            Move(1);
        }
        else if (key == 27)
        {
            selected = 2;
        }
    }

    void PointerMove(float x, float y, bool valid)
    {
        const int hit = valid ? Hit(x, y) : -1;
        if (hit >= 0)
        {
            selected = hit;
        }
    }

    void PointerButton(float x, float y, bool down, bool valid)
    {
        const int hit = valid ? Hit(x, y) : -1;
        if (down)
        {
            pressed = hit;
        }
        else
        {
            if (hit >= 0 && pressed == hit)
            {
                Choose(hit);
            }
            pressed = -1;
        }
    }

    void ClearInput()
    {
        pressed = -1;
        pending = Action::None;
    }

    Action TakeAction()
    {
        const Action result = pending;
        pending = Action::None;
        return result;
    }

    void Error(const std::wstring& message)
    {
        error = message;
    }
} // namespace TitleScreen
