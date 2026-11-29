#include "WandPose.h"
#include <cctype>
#include "GltfModel.h"
#include "GltfMath.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace GltfModel
{
    namespace
    {
        Rotation Sample(const Channel& channel, float time)
        {
            const size_t multiplier = channel.interpolation == Interpolation::Cubic ? 3 : 1;
            const size_t valueOffset = multiplier == 3 ? 1 : 0;
            if (time <= channel.times.front())
            {
                return channel.values[valueOffset];
            }
            if (time >= channel.times.back())
            {
                return channel.values[(channel.times.size() - 1) * multiplier + valueOffset];
            }
            const size_t end = static_cast<size_t>(
                std::upper_bound(channel.times.begin(), channel.times.end(), time) - channel.times.begin());
            const size_t start = end - 1;
            const auto a = channel.values[start * multiplier + valueOffset];
            const auto b = channel.values[end * multiplier + valueOffset];
            if (channel.interpolation == Interpolation::Step)
            {
                return a;
            }
            const float span = channel.times[end] - channel.times[start];
            const float t = (time - channel.times[start]) / span;
            if (channel.interpolation == Interpolation::Linear && channel.path == Path::Rotation)
            {
                return Slerp(a, b, t);
            }
            Rotation result = {};
            for (unsigned i = 0; i < 4; ++i)
            {
                if (multiplier == 3)
                {
                    const float t2 = t * t, t3 = t2 * t;
                    result[i] = (2 * t3 - 3 * t2 + 1) * a[i] +
                                (t3 - 2 * t2 + t) * span * channel.values[start * 3 + 2][i] +
                                (-2 * t3 + 3 * t2) * b[i] + (t3 - t2) * span * channel.values[end * 3][i];
                }
                else
                {
                    result[i] = a[i] + (b[i] - a[i]) * t;
                }
            }
            return channel.path == Path::Rotation ? Normalize(result) : result;
        }

        void Apply(const Model& model, int index, float seconds, bool loop, std::vector<Transform>& pose,
                   const std::vector<bool>* mask = nullptr)
        {
            if (index < 0 || static_cast<size_t>(index) >= model.clips.size())
            {
                return;
            }
            const auto& clip = model.clips[index];
            float time = (std::max)(0.0f, seconds);
            time =
                loop && clip.duration > 0 ? std::fmod(time, clip.duration) : (std::min)(time, clip.duration);
            for (const auto& channel : clip.channels)
            {
                if (mask && !(*mask)[channel.node])
                {
                    continue;
                }
                const auto sampled = Sample(channel, time);
                auto& target = pose[channel.node];
                if (channel.path == Path::Rotation)
                {
                    target.rotation = Normalize(sampled);
                }
                else
                {
                    auto& value = channel.path == Path::Translation ? target.translation : target.scale;
                    std::copy_n(sampled.begin(), 3, value.begin());
                }
            }
        }

        struct WandRig
        {
            int upper = -1, forearm = -1, hand = -1;
        };

        WandRig FindWandRig(const Model& model)
        {
            WandRig rig;
            for (unsigned i = 0; i < model.nodes.size(); ++i)
            {
                std::string name;
                for (unsigned char c : model.nodes[i].name)
                {
                    if (std::isalnum(c))
                    {
                        name += static_cast<char>(std::tolower(c));
                    }
                }
                if (name == "upperarml" || name == "leftarm" || name == "mixamorigleftarm")
                {
                    rig.upper = static_cast<int>(i);
                }
                if (name == "forearml" || name == "leftforearm" || name == "mixamorigleftforearm")
                {
                    rig.forearm = static_cast<int>(i);
                }
                if (name == "handl" || name == "lefthand" || name == "mixamoriglefthand")
                {
                    rig.hand = static_cast<int>(i);
                }
            }
            return rig;
        }

        Rotation TwistX(Rotation rotation, float angle)
        {
            const float sine = std::sin(angle * .5f), cosine = std::cos(angle * .5f);
            return Normalize(
                {rotation[0] * cosine + rotation[3] * sine, rotation[1] * cosine + rotation[2] * sine,
                 rotation[2] * cosine - rotation[1] * sine, rotation[3] * cosine - rotation[0] * sine});
        }

        bool InverseAffine(const Matrix& m, Matrix& out)
        {
            const float a = m[0], b = m[4], c = m[8], d = m[1], e = m[5], f = m[9], g = m[2], h = m[6],
                        i = m[10];
            const float det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
            if (!std::isfinite(det) || std::fabs(det) < .0000001f)
            {
                return false;
            }
            out = Identity();
            out[0] = (e * i - f * h) / det;
            out[4] = (c * h - b * i) / det;
            out[8] = (b * f - c * e) / det;
            out[1] = (f * g - d * i) / det;
            out[5] = (a * i - c * g) / det;
            out[9] = (c * d - a * f) / det;
            out[2] = (d * h - e * g) / det;
            out[6] = (b * g - a * h) / det;
            out[10] = (a * e - b * d) / det;
            for (unsigned row = 0; row < 3; ++row)
            {
                out[12 + row] = -(out[row] * m[12] + out[4 + row] * m[13] + out[8 + row] * m[14]);
            }
            return true;
        }

        std::vector<Matrix> Globals(const Model& model, const Pose& request)
        {
            std::vector<Transform> pose;
            pose.reserve(model.nodes.size());
            for (const auto& node : model.nodes)
            {
                pose.push_back(node.bind);
            }
            Apply(model, request.clip, request.seconds, request.loop, pose);
            if (request.previousClip >= 0 && request.blend < 1)
            {
                std::vector<Transform> previous;
                for (const auto& node : model.nodes)
                {
                    previous.push_back(node.bind);
                }
                Apply(model, request.previousClip, request.previousSeconds, request.previousLoop, previous);
                const float blend = (std::clamp)(request.blend, 0.0f, 1.0f);
                for (unsigned node = 0; node < pose.size(); ++node)
                {
                    pose[node].rotation = Slerp(previous[node].rotation, pose[node].rotation, blend);
                    for (unsigned i = 0; i < 3; ++i)
                    {
                        pose[node].translation[i] =
                            previous[node].translation[i] +
                            (pose[node].translation[i] - previous[node].translation[i]) * blend;
                        pose[node].scale[i] =
                            previous[node].scale[i] + (pose[node].scale[i] - previous[node].scale[i]) * blend;
                    }
                }
            }
            if (request.suppressRootRotation)
            {
                for (size_t i = 0; i < model.nodes.size(); ++i)
                {
                    if (model.nodes[i].name == request.rootBone)
                    {
                        pose[i].rotation = model.nodes[i].bind.rotation;
                    }
                }
            }
            if (request.upperClip >= 0)
            {
                // Apply authored upper-body channels after the locomotion blend. Root/legs remain untouched.
                std::vector<bool> upper(model.nodes.size(), false);
                for (unsigned index : model.hierarchy)
                {
                    const auto& node = model.nodes[index];
                    upper[index] = node.name == request.upperRoot ||
                                   (node.parent >= 0 && upper[static_cast<unsigned>(node.parent)]);
                }
                Apply(model, request.upperClip, request.upperSeconds, request.upperLoop, pose, &upper);
            }
            if (request.wandCarry && request.wandCastFrame > 0)
            {
                const auto rig = FindWandRig(model);
                if (rig.upper >= 0 && rig.forearm >= 0)
                {
                    pose[rig.upper].rotation = TwistX(
                        pose[rig.upper].rotation, Ashen::WandAnimation::UpperAngle(request.wandCastFrame));
                    pose[rig.forearm].rotation =
                        TwistX(pose[rig.forearm].rotation,
                               Ashen::WandAnimation::ForearmAngle(request.wandCastFrame));
                }
            }
            std::vector<Matrix> global(model.nodes.size());
            for (unsigned index : model.hierarchy)
            {
                const auto& node = model.nodes[index];
                const Matrix local = node.matrixOnly ? node.matrix : Compose(pose[index]);
                global[index] = node.parent < 0 ? local : Multiply(global[node.parent], local);
            }
            return global;
        }

        std::vector<std::vector<Matrix>> SkinMatrices(const Model& model, const std::vector<Matrix>& global)
        {
            std::vector<std::vector<Matrix>> result;
            for (const auto& skin : model.skins)
            {
                std::vector<Matrix> joints;
                for (unsigned i = 0; i < skin.joints.size(); ++i)
                {
                    joints.push_back(Multiply(global[skin.joints[i]], skin.inverseBind[i]));
                }
                result.push_back(std::move(joints));
            }
            return result;
        }

        Vector Deform(const Vertex& vertex, const Primitive& primitive, const std::vector<Matrix>& global,
                      const std::vector<std::vector<Matrix>>& skins)
        {
            if (primitive.skin < 0)
            {
                return Point(global[primitive.node], vertex.position);
            }
            Vector result = {};
            for (unsigned joint = 0; joint < 4; ++joint)
            {
                if (vertex.weights[joint] <= 0)
                {
                    continue;
                }
                const auto point = Point(skins[primitive.skin][vertex.joints[joint]], vertex.position);
                for (unsigned i = 0; i < 3; ++i)
                {
                    result[i] += point[i] * vertex.weights[joint];
                }
            }
            return result;
        }

        bool Selected(const Primitive& primitive, const Projection& projection)
        {
            const auto found = projection.meshSelection.find(primitive.meshName);
            return projection.meshSelection.empty() ||
                   (found != projection.meshSelection.end() && found->second);
        }

        float Srgb(float value)
        {
            value = (std::clamp)(value, 0.0f, 1.0f);
            return value <= .0031308f ? 12.92f * value : 1.055f * std::pow(value, 1 / 2.4f) - .055f;
        }
    } // namespace

    void ComputeRestBounds(Model& model)
    {
        const auto global = Globals(model, {});
        const auto skins = SkinMatrices(model, global);
        for (auto& primitive : model.primitives)
        {
            primitive.restLow = {1e30f, 1e30f, 1e30f};
            primitive.restHigh = {-1e30f, -1e30f, -1e30f};
            for (const auto& vertex : primitive.vertices)
            {
                const auto point = Deform(vertex, primitive, global, skins);
                for (unsigned i = 0; i < 3; ++i)
                {
                    primitive.restLow[i] = (std::min)(primitive.restLow[i], point[i]);
                    primitive.restHigh[i] = (std::max)(primitive.restHigh[i], point[i]);
                }
            }
            primitive.restBoundsValid = !primitive.vertices.empty();
        }
    }

    bool SupportsWandRig(const Model& model)
    {
        const auto rig = FindWandRig(model);
        return rig.upper >= 0 && rig.forearm >= 0 && !model.nodes[rig.upper].matrixOnly &&
               !model.nodes[rig.forearm].matrixOnly;
    }

    bool Project(const Model& model, const Pose& pose, const Projection& projection,
                 std::vector<MeshCache::Vertex>& vertices)
    {
        if (!std::isfinite(projection.unitsPerMeter) || projection.unitsPerMeter <= 0 ||
            !std::isfinite(projection.yawRadians) || !std::isfinite(projection.maximumFootprint) ||
            projection.maximumFootprint < 0 || !std::isfinite(pose.seconds) ||
            !std::isfinite(pose.previousSeconds) || !std::isfinite(pose.blend) ||
            !std::isfinite(pose.upperSeconds))
        {
            return false;
        }
        Vector low = {1e30f, 1e30f, 1e30f}, high = {-1e30f, -1e30f, -1e30f};
        size_t selected = 0;
        bool fallback = false;
        for (const auto& primitive : model.primitives)
        {
            if (Selected(primitive, projection) && !primitive.restBoundsValid)
            {
                fallback = true;
            }
        }
        const auto rest = fallback ? Globals(model, {}) : std::vector<Matrix>{};
        const auto restSkins = fallback ? SkinMatrices(model, rest) : std::vector<std::vector<Matrix>>{};
        for (const auto& primitive : model.primitives)
        {
            if (!Selected(primitive, projection))
            {
                continue;
            }
            if (primitive.restBoundsValid)
            {
                for (unsigned i = 0; i < 3; ++i)
                {
                    low[i] = (std::min)(low[i], primitive.restLow[i]);
                    high[i] = (std::max)(high[i], primitive.restHigh[i]);
                }
                selected += primitive.vertices.size();
            }
            else
            {
                for (const auto& vertex : primitive.vertices)
                {
                    const auto point = Deform(vertex, primitive, rest, restSkins);
                    for (unsigned i = 0; i < 3; ++i)
                    {
                        low[i] = (std::min)(low[i], point[i]);
                        high[i] = (std::max)(high[i], point[i]);
                    }
                    ++selected;
                }
            }
        }
        if (selected == 0)
        {
            return false;
        }
        float scale = projection.unitsPerMeter;
        if (projection.maximumFootprint > 0)
        {
            const float footprint = (std::max)(high[0] - low[0], high[2] - low[2]);
            if (footprint > .00001f)
            {
                scale = (std::min)(scale, projection.maximumFootprint / footprint);
            }
        }
        const auto global = Globals(model, pose);
        const auto skins = SkinMatrices(model, global);
        const float cosine = std::cos(projection.yawRadians), sine = std::sin(projection.yawRadians);
        const float centerX = projection.preserveOrigin ? 0 : (low[0] + high[0]) * .5f;
        const float centerZ = projection.preserveOrigin ? 0 : (low[2] + high[2]) * .5f;
        if (projection.preserveOrigin)
        {
            low[1] = 0;
        }

        struct Triangle
        {
            std::array<Vector, 3> points;
            std::array<float, 4> color;
            Vector emission;
            bool twoSided;
            float depth;
        };

        std::vector<Triangle> triangles;
        for (const auto& primitive : model.primitives)
        {
            if (!Selected(primitive, projection))
            {
                continue;
            }
            std::vector<Vector> points;
            points.reserve(primitive.vertices.size());
            for (const auto& vertex : primitive.vertices)
            {
                const auto value = Deform(vertex, primitive, global, skins);
                const float x = (value[0] - centerX) * scale, y = -(value[2] - centerZ) * scale;
                points.push_back({cosine * x - sine * y, sine * x + cosine * y, (value[1] - low[1]) * scale});
            }
            for (size_t i = 0; i < primitive.indices.size(); i += 3)
            {
                Triangle triangle;
                triangle.depth = 0;
                for (unsigned corner = 0; corner < 3; ++corner)
                {
                    triangle.points[corner] = points[primitive.indices[i + corner]];
                    const auto& point = triangle.points[corner];
                    if (!std::isfinite(point[0]) || !std::isfinite(point[1]) || !std::isfinite(point[2]))
                    {
                        return false;
                    }
                    triangle.depth += .707106781f * (point[0] + point[1]) + .5f * point[2];
                }
                triangle.color = primitive.color;
                triangle.emission = primitive.emission;
                triangle.twoSided = primitive.doubleSided;
                triangles.push_back(triangle);
            }
        }
        if (pose.wandCarry && projection.heldWand >= 0 && SupportsWandRig(model))
        {
            const auto rig = FindWandRig(model);
            const unsigned joint = static_cast<unsigned>(rig.hand >= 0 ? rig.hand : rig.forearm);
            const auto bind = Globals(model, {});
            Matrix inverse;
            if (InverseAffine(bind[joint], inverse))
            {
                float length = 0;
                for (float value : model.nodes[rig.forearm].bind.translation)
                {
                    length += value * value;
                }
                length = std::sqrt(length) * .78f;
                const Vector grip = Point(bind[joint], {0, rig.hand >= 0 ? 0.f : length * .94f, 0});
                const Ashen::WandAnimation::Pose canonical = {{}, {}, {0, 0, 0}, {0, 0, 1}};
                const auto faces = Ashen::WandAnimation::Geometry(
                    static_cast<Ashen::ItemId>(projection.heldWand), canonical, projection.wandGlove);
                for (const auto& face : faces)
                {
                    std::array<Vector, 4> corners;
                    for (unsigned corner = 0; corner < 4; ++corner)
                    {
                        const auto& v = face.points[corner];
                        const Vector offset = {grip[0] + v.x / scale, grip[1] + v.z / scale,
                                               grip[2] - v.y / scale};
                        const auto value = Point(global[joint], Point(inverse, offset));
                        const float x = (value[0] - centerX) * scale, y = -(value[2] - centerZ) * scale;
                        corners[corner] = {cosine * x - sine * y, sine * x + cosine * y,
                                           (value[1] - low[1]) * scale};
                    }
                    for (unsigned triangleIndex = 0; triangleIndex < 2; ++triangleIndex)
                    {
                        Triangle triangle;
                        triangle.points = {corners[0], corners[triangleIndex ? 2 : 1],
                                           corners[triangleIndex ? 3 : 2]};
                        triangle.color = face.color;
                        triangle.twoSided = true;
                        triangle.depth = 0;
                        for (unsigned c = 0; c < 3; ++c)
                        {
                            triangle.emission[c] = face.color[c] * (face.emission - 1);
                        }
                        for (const auto& point : triangle.points)
                        {
                            triangle.depth += .707106781f * (point[0] + point[1]) + .5f * point[2];
                        }
                        triangles.push_back(triangle);
                    }
                }
            }
        }
        std::stable_sort(triangles.begin(), triangles.end(),
                         [](const Triangle& a, const Triangle& b) { return a.depth < b.depth; });
        const auto initial = vertices.size();
        using Tone = std::array<int, 5>;
        struct Surface
        {
            std::array<Vector, 3> screen;
            Tone tone;
        };
        std::vector<Surface> surfaces;
        for (const auto& triangle : triangles)
        {
            Vector a, b, n;
            for (unsigned i = 0; i < 3; ++i)
            {
                a[i] = triangle.points[1][i] - triangle.points[0][i];
                b[i] = triangle.points[2][i] - triangle.points[0][i];
            }
            n = {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
            const float length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            if (length < .00000001f)
            {
                continue;
            }
            for (float& value : n)
            {
                value /= length;
            }
            if (!triangle.twoSided && .707106781f * (n[0] + n[1]) + .5f * n[2] <= 0)
            {
                continue;
            }
            // A restrained sky fill keeps dark faces readable while preserving
            // enough directional contrast to distinguish the original facets.
            const float sky = .5f + .5f * n[2];
            const float diffuse = (std::max)(0.0f, -.324f * n[0] + .487f * n[1] + .811f * n[2]);
            const float shade = .30f + .12f * sky + .58f * diffuse;
            float emission = 0;
            for (float value : triangle.emission)
            {
                emission = (std::max)(emission, value);
            }
            const float radiance = 1 + (std::min)(15.0f, emission);
            std::array<float, 3> color;
            for (unsigned i = 0; i < 3; ++i)
            {
                color[i] = Srgb(emission > 0 ? (triangle.color[i] * shade + triangle.emission[i]) / radiance
                                             : triangle.color[i] * shade);
            }
            if (projection.resolveDepth)
            {
                Surface surface;
                surface.tone = {static_cast<int>(std::lround(color[0] * 255)),
                                static_cast<int>(std::lround(color[1] * 255)),
                                static_cast<int>(std::lround(color[2] * 255)),
                                static_cast<int>(std::lround(triangle.color[3] * 255)),
                                static_cast<int>(std::lround(radiance * 256))};
                for (unsigned corner = 0; corner < 3; ++corner)
                {
                    const auto& p = triangle.points[corner];
                    surface.screen[corner] = {.707106781f * (p[0] - p[1]),
                                               .3535533905f * (p[0] + p[1]) - p[2],
                                               .707106781f * (p[0] + p[1]) + .5f * p[2]};
                }
                surfaces.push_back(surface);
                continue;
            }
            for (const auto& point : triangle.points)
            {
                vertices.push_back({.707106781f * (point[0] - point[1]),
                                    .3535533905f * (point[0] + point[1]) - point[2], color[0], color[1],
                                    color[2], triangle.color[3], 0, 0, radiance});
            }
        }
        if (projection.resolveDepth && !surfaces.empty())
        {
            // Painter order by triangle centre is insufficient for nested body,
            // costume and face boxes. Resolve their visibility at the pixel-art
            // mesh's unit grid, then merge equal spans into disjoint rectangles.
            // This happens only when building a cached pose, not every draw.
            float minX = 1e30f, minY = 1e30f, maxX = -1e30f, maxY = -1e30f;
            for (const auto& s : surfaces)
                for (const auto& p : s.screen)
                {
                    minX = (std::min)(minX, p[0]); minY = (std::min)(minY, p[1]);
                    maxX = (std::max)(maxX, p[0]); maxY = (std::max)(maxY, p[1]);
                }
            if (maxX - minX > 1024 || maxY - minY > 1024 ||
                std::fabs(minX) > 1000000 || std::fabs(minY) > 1000000 ||
                std::fabs(maxX) > 1000000 || std::fabs(maxY) > 1000000)
                return false;
            const int left = static_cast<int>(std::floor(minX)), top = static_cast<int>(std::floor(minY));
            const int width = static_cast<int>(std::ceil(maxX)) - left;
            const int height = static_cast<int>(std::ceil(maxY)) - top;
            if (width <= 0 || height <= 0 || width > 1024 || height > 1024)
                return false;
            std::vector<float> depth(static_cast<size_t>(width) * height, -1e30f);
            std::vector<int> owner(depth.size(), -1);
            for (size_t index = 0; index < surfaces.size(); ++index)
            {
                const auto& s = surfaces[index]; const auto& a = s.screen[0];
                const auto& b = s.screen[1]; const auto& c = s.screen[2];
                const float area = (b[1]-c[1])*(a[0]-c[0]) + (c[0]-b[0])*(a[1]-c[1]);
                if (std::fabs(area) < 1e-8f) continue;
                const int x0 = (std::max)(0, static_cast<int>(std::floor((std::min)({a[0],b[0],c[0]}))) - left);
                const int x1 = (std::min)(width, static_cast<int>(std::ceil((std::max)({a[0],b[0],c[0]}))) - left);
                const int y0 = (std::max)(0, static_cast<int>(std::floor((std::min)({a[1],b[1],c[1]}))) - top);
                const int y1 = (std::min)(height, static_cast<int>(std::ceil((std::max)({a[1],b[1],c[1]}))) - top);
                for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x)
                {
                    const float px = left+x+.5f, py = top+y+.5f;
                    const float u = ((b[1]-c[1])*(px-c[0]) + (c[0]-b[0])*(py-c[1])) / area;
                    const float v = ((c[1]-a[1])*(px-c[0]) + (a[0]-c[0])*(py-c[1])) / area;
                    const float w = 1-u-v;
                    if (u < -1e-5f || v < -1e-5f || w < -1e-5f) continue;
                    const float z = u*a[2] + v*b[2] + w*c[2];
                    const size_t offset = static_cast<size_t>(y)*width+x;
                    if (z > depth[offset]) { depth[offset] = z; owner[offset] = static_cast<int>(index); }
                }
            }
            struct Rect { int x0,x1,y0,y1; Tone tone; };
            std::vector<Rect> active, complete;
            for (int y = 0; y < height; ++y)
            {
                std::vector<Rect> next;
                for (int x = 0; x < width;)
                {
                    const int id = owner[static_cast<size_t>(y)*width+x];
                    if (id < 0) { ++x; continue; }
                    const int start = x++; const Tone tone = surfaces[id].tone;
                    while (x < width)
                    {
                        const int n = owner[static_cast<size_t>(y)*width+x];
                        if (n < 0 || surfaces[n].tone != tone) break;
                        ++x;
                    }
                    Rect r = {start,x,y,y+1,tone};
                    auto prior = std::find_if(active.begin(), active.end(), [&](const Rect& p)
                        { return p.x0 == start && p.x1 == x && p.tone == tone; });
                    if (prior != active.end()) { r.y0 = prior->y0; active.erase(prior); }
                    next.push_back(r);
                }
                complete.insert(complete.end(), active.begin(), active.end()); active = std::move(next);
            }
            complete.insert(complete.end(), active.begin(), active.end());
            for (const auto& r : complete)
            {
                const auto vertex = [&](int x, int y)
                {
                    return MeshCache::Vertex{static_cast<float>(left+x),static_cast<float>(top+y),
                        r.tone[0]/255.f,r.tone[1]/255.f,r.tone[2]/255.f,r.tone[3]/255.f,0,0,r.tone[4]/256.f};
                };
                const auto a = vertex(r.x0,r.y0), b = vertex(r.x1,r.y0);
                const auto c = vertex(r.x1,r.y1), d = vertex(r.x0,r.y1);
                vertices.insert(vertices.end(), {a,b,c,a,c,d});
            }
        }
        return vertices.size() > initial;
    }
} // namespace GltfModel
