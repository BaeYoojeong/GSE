#pragma once

namespace UiImage
{
    // Windows' bundled PNG decoder; paths are relative to the executable, never the launch directory.
    unsigned Load(const wchar_t* relativePath);
} // namespace UiImage
