#pragma once
#include "AssetCatalog.h"

// CPU-only pose generation. OpenGL cache admission and diagnostics stay on the render thread.
namespace PoseMeshWorker
{
    bool Request(const AssetCatalog::Prepared& model, bool urgent = false);
    bool CanReuse(const AssetCatalog::Prepared& cached, const AssetCatalog::Prepared& requested);
    bool PreferFor(const AssetCatalog::Prepared& candidate, const AssetCatalog::Prepared& previous,
                   const AssetCatalog::Prepared& requested);
    MeshCache::Handle LatestCompatible(const AssetCatalog::Prepared& requested,
                                       AssetCatalog::Prepared* completedSource = nullptr);
    // Render thread: observe both cache hits and misses; finish after all visible actors are drawn.
    void Observe(std::uint64_t owner, const AssetCatalog::Prepared& requested);
    void FinishFrame();
    void Poll();
    void Shutdown();
} // namespace PoseMeshWorker
