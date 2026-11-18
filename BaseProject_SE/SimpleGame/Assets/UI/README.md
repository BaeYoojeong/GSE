# Pixel title artwork

- File: `TitlePixel.png`.
- Use: full-screen title backdrop for **마법소녀 겜도카 겜기카**.
- Subtitle: **겜소공과 함께하는 마법소녀 육성**.
- Source: the pixel-art title concept approved in the current Codex chat.
- Generation: built-in `image_gen` through the `imagegen` skill; no API/CLI fallback.
- This is a byte-for-byte copy of that generated PNG, not a screenshot of the running game.
- The generated file includes reference menu artwork. `TitleScreen.cpp` covers those three regions
  with opaque native UI buttons, providing real labels, hover/keyboard selection and disabled states.
- Runtime resolves this directory relative to the executable. MSBuild copies the PNG into each
  build output. WIC decodes the PNG once and the renderer caches its GL texture until shutdown.

## Generation prompt

Style-transfer the original illustrated magical-girl title-screen into authentic low-resolution pixel
art for a playable 2.5D RPG title menu. Treat the screen as native 640×360 enlarged with nearest-neighbor
scaling. Use visible square pixel clusters, a controlled palette, stepped silhouettes and 2–3 shade bands.
No antialiasing, painterly rendering or blurry glow. Show a three-quarter tile-map medieval village,
lavender roofs, cobblestones, a fountain, warm windows, distant forest/mountains and a moon. Place a
small lavender-haired magical-girl player sprite at ground level, with an ivory/lavender dress, pink
ribbon, boots and a luminous star-tipped wand. Place readable pixel text and three compact indigo/lavender
UI buttons on the left. Exact text: “마법소녀”, “겜도카 겜기카”,
“겜소공과 함께하는 마법소녀 육성”, “계속하기”, “처음부터”, “종료하기”.
No extra buttons, English, HUD, watermark, browser or monitor frame.
