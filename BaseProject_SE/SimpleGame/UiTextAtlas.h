#pragma once
#include "Dependencies/glew.h"
#include <cstddef>
#include <cstdint>

namespace UiTextAtlas
{
    struct Region
    {
        GLuint texture = 0;
        int x = 0, y = 0, width = 0, height = 0, edge = 1;
        std::uint64_t generation = 0;
        bool standalone = false;
    };

    struct Statistics
    {
        std::size_t pages = 0, bytes = 0;
    };

    Region Upload(int width, int height, const unsigned char* coverage);
    bool Valid(const Region& region);
    void Touch(const Region& region);
    void Release(const Region& region);
    Statistics GetStatistics();
    void Shutdown();
} // namespace UiTextAtlas
