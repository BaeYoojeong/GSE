#pragma once
#include <vector>

namespace UiImage
{
    // Windows' bundled PNG decoder; paths are relative to the executable, never the launch directory.
    bool Decode(const wchar_t* relativePath, int& width, int& height, std::vector<unsigned char>& pixels);
    unsigned Load(const wchar_t* relativePath);
} // namespace UiImage
