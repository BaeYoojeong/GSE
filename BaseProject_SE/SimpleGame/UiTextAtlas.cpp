#include "UiTextAtlas.h"
#include "RenderBatch.h"
#include "RenderProfiler.h"
#include <algorithm>
#include <iterator>
#include <map>
#include <vector>

namespace UiTextAtlas
{
    namespace
    {
        struct Page
        {
            GLuint texture = 0;
            int x = 0, y = 0, rowHeight = 0;
            std::uint64_t generation = 0, lastUse = 0;
        };

        constexpr std::size_t MaximumPages = 4;
        std::vector<Page> pages;
        std::map<GLuint, std::size_t> standalone;
        std::uint64_t generation = 0, clock = 0;
        int edge = 0, maximumSize = 0;

        void Parameters()
        {
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        }

        bool Fits(const Page& page, int width, int height)
        {
            const int y = page.x + width > edge ? page.y + page.rowHeight : page.y;
            return y + height <= edge;
        }
    } // namespace

    Region Upload(int width, int height, const unsigned char* coverage)
    {
        if (width <= 0 || height <= 0 || !coverage)
        {
            return {};
        }
        if (!edge)
        {
            glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maximumSize);
            edge = (std::min)(2048, maximumSize);
            pages.reserve(MaximumPages);
        }
        if (edge <= 2 || width > maximumSize || height > maximumSize)
        {
            return {};
        }
        GLint alignment = 4;
        glGetIntegerv(GL_UNPACK_ALIGNMENT, &alignment);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        Region region;
        region.width = width;
        region.height = height;
        static const bool enabled = RenderProfiler::Environment("ASHEN_TEXT_ATLAS") != "0";
        if (!enabled || width + 2 > edge || height + 2 > edge)
        {
            glGenTextures(1, &region.texture);
            glBindTexture(GL_TEXTURE_2D, region.texture);
            Parameters();
            glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, width, height, 0, GL_RED, GL_UNSIGNED_BYTE, coverage);
            region.standalone = true;
            region.generation = ++generation;
            standalone[region.texture] = static_cast<std::size_t>(width) * height;
            RenderProfiler::Uploaded(static_cast<std::size_t>(width) * height);
        }
        else
        {
            auto page = std::find_if(pages.begin(), pages.end(),
                                     [&](const Page& item) { return Fits(item, width + 2, height + 2); });
            if (page == pages.end())
            {
                if (pages.size() < MaximumPages)
                {
                    pages.emplace_back();
                    page = std::prev(pages.end());
                    glGenTextures(1, &page->texture);
                }
                else
                {
                    page = std::min_element(pages.begin(), pages.end(), [](const Page& a, const Page& b)
                                            { return a.lastUse < b.lastUse; });
                    // Queued quads must sample the old generation before its pixels are reused.
                    RenderBatch::Flush("text_atlas_recycle");
                    RenderProfiler::Event("text_atlas_recycle", "bounded R8 atlas page reused");
                }
                page->x = page->y = page->rowHeight = 0;
                page->generation = ++generation;
                glBindTexture(GL_TEXTURE_2D, page->texture);
                Parameters();
                glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, edge, edge, 0, GL_RED, GL_UNSIGNED_BYTE, nullptr);
                RenderProfiler::Event("text_atlas_page",
                                      "edge=" + std::to_string(edge) +
                                          " pages=" + std::to_string(pages.size()),
                                      static_cast<std::size_t>(edge) * edge);
            }
            if (page->x + width + 2 > edge)
            {
                page->y += page->rowHeight;
                page->x = page->rowHeight = 0;
            }
            region.texture = page->texture;
            region.x = page->x + 1;
            region.y = page->y + 1;
            region.edge = edge;
            region.generation = page->generation;
            page->x += width + 2;
            page->rowHeight = (std::max)(page->rowHeight, height + 2);
            page->lastUse = ++clock;
            // One blank texel around each label prevents filtering from sampling its neighbours.
            std::vector<unsigned char> padded(static_cast<std::size_t>(width + 2) * (height + 2), 0);
            for (int y = 0; y < height; ++y)
            {
                std::copy_n(coverage + static_cast<std::size_t>(y) * width, width,
                            padded.data() + static_cast<std::size_t>(y + 1) * (width + 2) + 1);
            }
            glBindTexture(GL_TEXTURE_2D, page->texture);
            glTexSubImage2D(GL_TEXTURE_2D, 0, region.x - 1, region.y - 1, width + 2, height + 2, GL_RED,
                            GL_UNSIGNED_BYTE, padded.data());
            RenderProfiler::Uploaded(padded.size());
        }
        glPixelStorei(GL_UNPACK_ALIGNMENT, alignment);
        return region;
    }

    bool Valid(const Region& region)
    {
        if (!region.texture)
        {
            return false;
        }
        if (region.standalone)
        {
            return standalone.count(region.texture) != 0;
        }
        return std::any_of(
            pages.begin(), pages.end(), [&](const Page& page)
            { return page.texture == region.texture && page.generation == region.generation; });
    }

    void Touch(const Region& region)
    {
        for (auto& page : pages)
        {
            if (page.texture == region.texture && page.generation == region.generation)
            {
                page.lastUse = ++clock;
                return;
            }
        }
    }

    void Release(const Region& region)
    {
        if (region.standalone && standalone.erase(region.texture))
        {
            RenderBatch::Flush("text_standalone_release");
            glDeleteTextures(1, &region.texture);
        }
    }

    Statistics GetStatistics()
    {
        Statistics result = {pages.size(), pages.size() * static_cast<std::size_t>(edge) * edge};
        for (const auto& texture : standalone)
        {
            result.bytes += texture.second;
        }
        return result;
    }

    void Shutdown()
    {
        RenderBatch::Flush("text_atlas_shutdown");
        for (const auto& page : pages)
        {
            glDeleteTextures(1, &page.texture);
        }
        for (const auto& texture : standalone)
        {
            glDeleteTextures(1, &texture.first);
        }
        pages.clear();
        standalone.clear();
        edge = maximumSize = 0;
    }
} // namespace UiTextAtlas
