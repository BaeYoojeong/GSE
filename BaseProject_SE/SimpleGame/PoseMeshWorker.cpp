#include "PoseMeshWorker.h"
#include "DiskMeshCache.h"
#include "RenderProfiler.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <deque>
#include <exception>
#include <iterator>
#include <map>
#include <mutex>
#include <set>
#include <thread>

namespace PoseMeshWorker
{
    namespace
    {
        using Clock = std::chrono::steady_clock;
        constexpr std::size_t MaximumPending = 64, MaximumReady = 16, MaximumFamilies = 128;
        constexpr std::size_t MaximumReadyBytes = 16 * 1024 * 1024;

        bool CompatibleMetadata(const AssetCatalog::Prepared& a, const AssetCatalog::Prepared& b)
        {
            // Animation time and transition progress may lag; direction, action and equipment may not.
            for (unsigned i : {0u, 1u, 2u, 3u, 4u, 5u, 7u, 8u})
            {
                if (a.key[i] != b.key[i])
                {
                    return false;
                }
            }
            const auto& x = a.projection;
            const auto& y = b.projection;
            return a.pose.upperClip == b.pose.upperClip &&
                   (b.pose.upperClip < 0 ||
                    (a.pose.upperLoop == b.pose.upperLoop && a.pose.upperRoot == b.pose.upperRoot &&
                     (b.pose.upperLoop || a.pose.upperSeconds <= b.pose.upperSeconds + .00001f))) &&
                   a.pose.clip == b.pose.clip && a.pose.loop == b.pose.loop &&
                   (b.pose.loop || a.pose.seconds <= b.pose.seconds + .00001f) &&
                   a.pose.rootBone == b.pose.rootBone &&
                   a.pose.suppressRootRotation == b.pose.suppressRootRotation &&
                   a.pose.wandCarry == b.pose.wandCarry && x.yawRadians == y.yawRadians &&
                   x.unitsPerMeter == y.unitsPerMeter && x.maximumFootprint == y.maximumFootprint &&
                   x.preserveOrigin == y.preserveOrigin && x.resolveDepth == y.resolveDepth &&
                   x.meshSelection == y.meshSelection && x.heldWand == y.heldWand &&
                   x.wandGlove == y.wandGlove;
        }

        MeshCache::Key Family(const AssetCatalog::Prepared& source)
        {
            auto key = source.key;
            key[6] = 0;
            // Keep non-casting and upper-body casting completion streams separate.
            key[9] = static_cast<std::uint32_t>(source.pose.upperClip + 1);
            return key;
        }

        struct Job
        {
            AssetCatalog::Prepared source;
            std::uint64_t sequence = 0;
        };

        struct Result
        {
            Job job;
            std::vector<MeshCache::Vertex> vertices;
            double milliseconds = 0;
            bool success = false;
        };

        struct Wanted
        {
            MeshCache::Key key;
            std::uint64_t frame;
        };

        // Render-thread index only. Neither model nor atlas leases are pinned by this index.
        struct Completed
        {
            AssetCatalog::Prepared metadata;
            std::weak_ptr<const GltfModel::Model> model;
            std::weak_ptr<const MeshCache::Mesh> mesh;
            std::uint64_t sequence = 0, lastUse = 0;
        };

        std::map<MeshCache::Key, Completed> latest;
        std::uint64_t completedClock = 0, compatibleHits = 0;

        struct State
        {
            std::mutex mutex;
            std::condition_variable wake;
            std::deque<Job> queued;
            std::deque<Result> ready;
            std::set<MeshCache::Key> pending, failed, urgent;
            std::map<std::uint64_t, Wanted> wanted;
            std::thread thread;
            std::size_t readyBytes = 0;
            std::uint64_t sequence = 0, frame = 0, superseded = 0;
            bool stopping = false, unavailable = false;

            ~State()
            {
                Stop();
            }

            bool IsWanted(const MeshCache::Key& key) const
            {
                return std::any_of(wanted.begin(), wanted.end(),
                                   [&](const auto& item) { return item.second.key == key; });
            }

            void CancelQueued(const MeshCache::Key& key)
            {
                const auto job = std::find_if(queued.begin(), queued.end(),
                                              [&](const Job& item) { return item.source.key == key; });
                if (job != queued.end())
                {
                    pending.erase(key);
                    urgent.erase(key);
                    queued.erase(job);
                    ++superseded;
                }
            }

            void Stop()
            {
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    stopping = true;
                    queued.clear();
                }
                wake.notify_all();
                if (thread.joinable())
                {
                    thread.join();
                }
                ready.clear();
                pending.clear();
                failed.clear();
                urgent.clear();
                wanted.clear();
                readyBytes = 0;
            }

            void Run()
            {
                for (;;)
                {
                    Result result;
                    {
                        std::unique_lock<std::mutex> lock(mutex);
                        wake.wait(lock,
                                  [&]
                                  {
                                      return stopping || (!queued.empty() && ready.size() < MaximumReady &&
                                                          readyBytes < MaximumReadyBytes);
                                  });
                        if (stopping)
                        {
                            return;
                        }
                        result.job = std::move(queued.front());
                        queued.pop_front();
                    }
                    const auto& source = result.job.source;
                    const auto start = Clock::now();
                    try
                    {
                        result.success = GltfModel::Project(*source.model, source.pose, source.projection,
                                                            result.vertices);
                    }
                    catch (const std::exception&)
                    {
                        result.success = false;
                    }
                    result.milliseconds =
                        std::chrono::duration<double, std::milli>(Clock::now() - start).count();
                    if (!result.success ||
                        result.vertices.size() * sizeof(MeshCache::Vertex) > MaximumReadyBytes)
                    {
                        result.success = false;
                        std::vector<MeshCache::Vertex>().swap(result.vertices);
                    }
                    {
                        std::unique_lock<std::mutex> lock(mutex);
                        wake.wait(lock,
                                  [&]
                                  {
                                      return stopping || (ready.size() < MaximumReady &&
                                                          readyBytes + result.vertices.size() *
                                                                           sizeof(MeshCache::Vertex) <=
                                                              MaximumReadyBytes);
                                  });
                        if (stopping)
                        {
                            return;
                        }
                        readyBytes += result.vertices.size() * sizeof(MeshCache::Vertex);
                        ready.push_back(std::move(result));
                    }
                }
            }
        };

        State state;
    } // namespace

    bool CanReuse(const AssetCatalog::Prepared& cached, const AssetCatalog::Prepared& requested)
    {
        return cached && requested && cached.model == requested.model &&
               CompatibleMetadata(cached, requested);
    }

    bool PreferFor(const AssetCatalog::Prepared& candidate, const AssetCatalog::Prepared& previous,
                   const AssetCatalog::Prepared& requested)
    {
        if (!CanReuse(candidate, requested))
        {
            return false;
        }
        if (!CanReuse(previous, requested))
        {
            return true;
        }
        const auto lag = [&](const AssetCatalog::Prepared& source)
        {
            float age = requested.pose.seconds - source.pose.seconds;
            const int clip = requested.pose.clip;
            if (requested.pose.loop && clip >= 0 &&
                static_cast<std::size_t>(clip) < requested.model->clips.size())
            {
                const float duration = requested.model->clips[clip].duration;
                if (duration > 0)
                {
                    age = std::fmod(age, duration);
                    if (age < 0)
                    {
                        age += duration;
                    }
                }
            }
            return std::fabs(age);
        };
        const float candidateLag = lag(candidate), previousLag = lag(previous);
        if (std::fabs(candidateLag - previousLag) > .00001f)
        {
            // A fresher arm pose must not rewind the walking phase.
            return candidateLag < previousLag;
        }
        if (requested.pose.upperClip >= 0)
        {
            const auto upperLag = [&](const AssetCatalog::Prepared& source)
            {
                float age = requested.pose.upperSeconds - source.pose.upperSeconds;
                const int clip = requested.pose.upperClip;
                if (requested.pose.upperLoop &&
                    static_cast<std::size_t>(clip) < requested.model->clips.size())
                {
                    const float length = requested.model->clips[clip].duration;
                    if (length > 0)
                    {
                        age = std::fmod(age, length);
                        if (age < 0)
                        {
                            age += length;
                        }
                    }
                }
                return std::fabs(age);
            };
            return upperLag(candidate) <= upperLag(previous);
        }
        return candidateLag <= previousLag;
    }

    MeshCache::Handle LatestCompatible(const AssetCatalog::Prepared& requested,
                                       AssetCatalog::Prepared* completedSource)
    {
        const auto found = latest.find(Family(requested));
        if (found == latest.end())
        {
            return {};
        }
        auto& entry = found->second;
        if (entry.model.lock() != requested.model || !CompatibleMetadata(entry.metadata, requested))
        {
            return {};
        }
        if (entry.mesh.expired())
        {
            latest.erase(found);
            return {};
        }
        entry.lastUse = ++completedClock;
        ++compatibleHits;
        if (completedSource)
        {
            *completedSource = entry.metadata;
            completedSource->model = requested.model;
        }
        return MeshCache::Find(entry.metadata.key, false);
    }

    void Observe(std::uint64_t owner, const AssetCatalog::Prepared& requested)
    {
        std::lock_guard<std::mutex> lock(state.mutex);
        const auto previous = state.wanted.find(owner);
        if (previous == state.wanted.end())
        {
            state.wanted.emplace(owner, Wanted{requested.key, state.frame});
            return;
        }
        const auto old = previous->second.key;
        previous->second = {requested.key, state.frame};
        if (old != requested.key && !state.IsWanted(old))
        {
            state.CancelQueued(old);
        }
    }

    bool Request(const AssetCatalog::Prepared& model, bool priority)
    {
        static const bool enabled = RenderProfiler::Environment("ASHEN_POSE_WORKER") != "0";
        if (!enabled)
        {
            return false;
        }
        std::lock_guard<std::mutex> lock(state.mutex);
        if (state.unavailable || state.stopping || !model)
        {
            return false;
        }
        if (state.failed.count(model.key))
        {
            return true;
        }
        if (!state.thread.joinable())
        {
            try
            {
                state.thread = std::thread([] { state.Run(); });
            }
            catch (const std::exception&)
            {
                state.unavailable = true;
                RenderProfiler::Event("pose_worker_unavailable", "using synchronous projection fallback");
                return false;
            }
            RenderProfiler::Event(
                "pose_worker_started",
                "threads=1 pending_limit=64 ready_limit=16 ready_bytes=16777216 coalescing=on");
        }
        if (state.pending.count(model.key))
        {
            if (priority)
            {
                state.urgent.insert(model.key);
                const auto waiting =
                    std::find_if(state.queued.begin(), state.queued.end(),
                                 [&](const Job& job) { return job.source.key == model.key; });
                if (waiting != state.queued.end())
                {
                    Job promoted = std::move(*waiting);
                    state.queued.erase(waiting);
                    state.queued.push_front(std::move(promoted));
                }
            }
            return true;
        }
        if (priority && state.pending.size() >= MaximumPending && !state.queued.empty())
        {
            state.pending.erase(state.queued.back().source.key);
            state.urgent.erase(state.queued.back().source.key);
            state.queued.pop_back();
        }
        if (state.pending.size() >= MaximumPending)
        {
            return true;
        }
        state.pending.insert(model.key);
        Job job = {model, ++state.sequence};
        if (priority)
        {
            state.urgent.insert(model.key);
            state.queued.push_front(std::move(job));
        }
        else
        {
            state.queued.push_back(std::move(job));
        }
        state.wake.notify_one();
        return true;
    }

    void Poll()
    {
        {
            std::lock_guard<std::mutex> lock(state.mutex);
            ++state.frame;
        }
        const auto start = Clock::now();
        unsigned admitted = 0;
        for (;;)
        {
            Result result;
            {
                std::lock_guard<std::mutex> lock(state.mutex);
                if (state.ready.empty())
                {
                    break;
                }
                const auto priority =
                    std::find_if(state.ready.rbegin(), state.ready.rend(), [&](const Result& item)
                                 { return state.urgent.count(item.job.source.key) != 0; });
                const auto chosen =
                    priority == state.ready.rend() ? state.ready.begin() : std::prev(priority.base());
                result = std::move(*chosen);
                state.ready.erase(chosen);
                state.readyBytes -= result.vertices.size() * sizeof(MeshCache::Vertex);
                const auto& key = result.job.source.key;
                state.pending.erase(key);
                state.urgent.erase(key);
                if (!result.success)
                {
                    if (state.failed.size() >= 128)
                    {
                        state.failed.erase(state.failed.begin());
                    }
                    state.failed.insert(key);
                }
            }
            state.wake.notify_one();
            const auto& source = result.job.source;
            if (result.success)
            {
                const auto mesh =
                    MeshCache::Store(source.key, result.vertices, !source.animated, !source.animated);
                if (mesh)
                {
                    const auto family = Family(source);
                    auto entry = latest.find(family);
                    if (entry == latest.end() && latest.size() >= MaximumFamilies)
                    {
                        const auto oldest =
                            std::min_element(latest.begin(), latest.end(), [](const auto& a, const auto& b)
                                             { return a.second.lastUse < b.second.lastUse; });
                        latest.erase(oldest);
                    }
                    entry = latest.find(family);
                    if (entry == latest.end() || entry->second.sequence < result.job.sequence)
                    {
                        auto metadata = source;
                        metadata.model.reset();
                        latest[family] = {std::move(metadata), source.model, mesh, result.job.sequence,
                                          ++completedClock};
                    }
                }
                RenderProfiler::PoseBuilt(result.vertices.size(), result.milliseconds);
                RenderProfiler::Event(mesh ? "pose_mesh_ready" : "pose_mesh_admission_deferred",
                                      DiskMeshCache::KeyName(source.key),
                                      result.vertices.size() * sizeof(MeshCache::Vertex),
                                      result.milliseconds);
            }
            else
            {
                RenderProfiler::Event("pose_mesh_failed", DiskMeshCache::KeyName(source.key), 0,
                                      result.milliseconds);
            }
            ++admitted;
            if (admitted >= 2 || std::chrono::duration<double, std::milli>(Clock::now() - start).count() >= 1)
            {
                break;
            }
        }
        std::lock_guard<std::mutex> lock(state.mutex);
        RenderProfiler::PoseQueue(state.pending.size());
    }

    void FinishFrame()
    {
        std::lock_guard<std::mutex> lock(state.mutex);
        for (auto it = state.wanted.begin(); it != state.wanted.end();)
        {
            it = it->second.frame == state.frame ? std::next(it) : state.wanted.erase(it);
        }
        for (auto it = state.queued.begin(); it != state.queued.end();)
        {
            const auto& key = it->source.key;
            if (!state.IsWanted(key))
            {
                state.pending.erase(key);
                state.urgent.erase(key);
                it = state.queued.erase(it);
                ++state.superseded;
            }
            else
            {
                ++it;
            }
        }
        if (state.frame % 120 == 0)
        {
            RenderProfiler::Event("pose_queue_coalesced",
                                  "superseded=" + std::to_string(state.superseded) +
                                      " compatible_hits=" + std::to_string(compatibleHits) +
                                      " latest_families=" + std::to_string(latest.size()));
        }
    }

    void Shutdown()
    {
        state.Stop();
        latest.clear();
        completedClock = compatibleHits = 0;
        state.sequence = state.frame = state.superseded = 0;
        state.stopping = state.unavailable = false;
    }
} // namespace PoseMeshWorker
