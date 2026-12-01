#pragma once

#include "WorldTypes.h"
#include <array>
#include <iosfwd>
#include <map>

namespace Ashen
{
    class MapExploration
    {
      public:
        static constexpr int CellsPerChunk = 8;
        static constexpr float SightRadius = 210;
        bool Visit(const Location& location);
        bool Visible(const Location& location) const;

        std::uint64_t Mask(ChunkKey chunk) const
        {
            const auto found = discovered.find(chunk);
            return found == discovered.end() ? 0 : found->second;
        }

        std::uint64_t Revision() const
        {
            return revision;
        }

        std::size_t Chunks() const
        {
            return discovered.size();
        }

        bool Read(std::istream& in);
        void Write(std::ostream& out) const;

      private:
        std::map<ChunkKey, std::uint64_t> discovered;
        std::uint64_t revision = 0;
    };
} // namespace Ashen
