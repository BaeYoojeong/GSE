#version 330 core

// Locations 0-3 support the bounded-cache fallback. Batches fetch immutable geometry from a TBO.
layout(location = 0) in vec2 p;
layout(location = 1) in vec4 c;
layout(location = 2) in vec2 uv;
layout(location = 3) in float radiance;
layout(location = 4) in vec4 instanceTransform;
layout(location = 5) in vec4 instanceTint;
layout(location = 6) in vec4 instanceParameters;
layout(location = 7) in uvec2 instanceRange;
layout(location = 8) in vec2 instanceLocal;
layout(location = 9) in vec4 instanceBossMotion;
layout(location = 10) in vec4 instanceBossRig;

uniform bool useInstancing;
uniform samplerBuffer geometryAtlas;
uniform vec2 meshOffset;
uniform vec2 meshScale = vec2(1);
uniform vec4 meshTint = vec4(1);
uniform vec2 cameraOffset;
uniform vec2 canvasSize = vec2(1280, 720);
uniform float pixelSize;
uniform bool worldSpace;
uniform vec3 cameraBasis;
uniform int objectProjection;
uniform vec2 objectAnchor;
uniform float objectOpacity = 1;
uniform float emissionScale = 1;
uniform float meshRadiance = 1;
uniform vec2 meshLocalOffset = vec2(0);
uniform vec4 bossMotion = vec4(0);
uniform vec4 bossRig = vec4(0);

out vec4 color;
out vec2 texUV;
out float lightEnergy;

// Native boss vertices reuse otherwise-unused UVs for immutable rest-space and rigid-part IDs.
// Family 0 is the fast path for terrain, residents, imported assets, particles and UI.
vec2 rotatePair(vec2 value, float angle)
{
    float cs = cos(angle), sn = sin(angle);
    return vec2(value.x * cs - value.y * sn, value.x * sn + value.y * cs);
}

void animateBoss(inout vec2 local, vec2 rigData, inout vec4 pigment,
                 inout float energy, vec4 motion, vec4 rig)
{
    if (rig.w < .5) return;
    int family = int(rig.w + .5);
    int part = int(floor(rigData.x / 1024.0));
    vec2 rest = vec2(rigData.x - float(part) * 1024.0 - 512.0, rigData.y);
    vec2 forward = rig.xy, right = vec2(forward.y, -forward.x);
    vec3 point = vec3(dot(rest, right), dot(rest, forward),
                     cameraBasis.z * (cameraBasis.y * rest.x + cameraBasis.x * rest.y) - local.y);
    float clock = motion.x, charge = clamp(motion.y, 0, 1), strike = clamp(motion.z, 0, 1);
    float phase = clamp(motion.w, 0, 1), side = point.x < 0 ? -1.0 : 1.0;
    float running = clamp(-motion.y, 0, 1);
    point.z *= 1 + sin(clock * 2) * .009;

    if (part == 2 || part == 7)
    {
        float rate = family == 8 ? 5.0 : (family == 5 || family == 11 || family == 12 ? 2.0 : 3.0);
        rate += running * 2;
        float flap = sin(clock * rate) * (family == 8 ? .20 : .12);
        vec2 wing = rotatePair(vec2(abs(point.x) - 24, point.z - 80),
                               flap + charge * .32 - strike * .24 + phase * .12);
        point.x = side * (24 + wing.x * (1 + phase * .18 - charge * .08));
        point.z = 80 + wing.y;
        if (part == 7)
        {
            pigment.a *= smoothstep(0, .25, phase);
            point.x *= .35 + .65 * phase;
        }
    }
    else if (part == 4)
    {
        vec2 arm = rotatePair(vec2(point.x - side * 28, point.z - 80),
                              side * (-charge * .32 + strike * .42 + sin(clock * 2) * .025));
        point.x = side * 28 + arm.x;
        point.z = 80 + arm.y + charge * 7;
    }
    else if (part == 5)
    {
        float tail = clamp((65 - point.y) / 165, 0, 1);
        point.x += sin(clock * 2 + point.y * .038) * tail * (6 + phase * 5);
        point.z += (sin(clock * 2 + point.y * .025) * 2 + charge * 7 - strike * 4) * tail;
    }
    else if (part == 1)
    {
        vec2 head = rotatePair(vec2(point.y - 30, point.z - 92), -charge * .09 + strike * .07);
        point.y = 30 + head.x;
        point.z = 92 + head.y + sin(clock * 2) * .45;
    }
    else if (part == 3)
    {
        float stride = sin(clock * (2 + running * 10) + side * 1.5707963);
        point.y += stride * (.7 + running * 7);
        point.z += max(stride, 0) * running * 4;
    }
    else if (part == 6)
    {
        point.z = 80 + (point.z - 80) * (1 + phase * .14) + sin(clock * 3 + point.x * .035) * .8;
    }
    // Anticipation followed by a short release/recovery; the ground anchor never moves.
    vec2 torso = rotatePair(vec2(point.y, point.z - 45), charge * .035 - strike * .055);
    point.y = torso.x;
    point.z = 45 + torso.y;
    vec2 ground = right * point.x + forward * point.y;
    ground = rotatePair(ground, rig.z);
    local = vec2(cameraBasis.x * ground.x - cameraBasis.y * ground.y,
                 cameraBasis.z * (cameraBasis.y * ground.x + cameraBasis.x * ground.y) - point.z);
    if (part == 2 || part == 6 || part == 7)
    {
        if (family == 5) pigment.rgb = mix(pigment.rgb, pigment.rgb * vec3(1.25, .72, 1.08), phase * .65);
        energy += charge * .22 + strike * .35 + sin(phase * 3.14159265) * .3;
    }
}

void main()
{
    vec2 local = p, offset = meshOffset, scale = meshScale, anchor = objectAnchor;
    vec4 vertexColor = c, tint = meshTint;
    vec2 coordinates = uv;
    float energy = radiance * meshRadiance, opacity = objectOpacity, emission = emissionScale;
    vec2 localOffset = meshLocalOffset;
    int projection = objectProjection;
    vec4 motion = bossMotion, rig = bossRig;
    if (useInstancing)
    {
        // Counts are triangle-aligned: padded vertices form only clipped, degenerate triangles.
        if (uint(gl_VertexID) >= instanceRange.y)
        {
            gl_Position = vec4(2, 2, 2, 1);
            color = vec4(0);
            texUV = vec2(0);
            lightEnergy = 1;
            return;
        }
        int index = int(instanceRange.x + uint(gl_VertexID)) * 3;
        vec4 a = texelFetch(geometryAtlas, index);
        vec4 b = texelFetch(geometryAtlas, index + 1);
        vec4 d = texelFetch(geometryAtlas, index + 2);
        local = a.xy;
        vertexColor = vec4(a.zw, b.xy);
        coordinates = b.zw;
        offset = instanceTransform.xy;
        scale = instanceTransform.zw;
        anchor = offset;
        tint = instanceTint;
        projection = int(instanceParameters.x);
        opacity = instanceParameters.y;
        emission = instanceParameters.z;
        energy = d.x * instanceParameters.w;
        localOffset = instanceLocal;
        motion = instanceBossMotion; rig = instanceBossRig;
    }
    // Negative rig families rotate a scaled analytic ground marker without building angle-specific meshes.
    if (rig.w < -.5)
    {
        local = rotatePair(local * scale, rig.z);
        scale = vec2(1);
    }
    else
    {
        animateBoss(local, coordinates, vertexColor, energy, motion, rig);
    }
    vec2 position = local * scale + localOffset + offset;
    if (worldSpace)
    {
        mat2 ground =
            mat2(cameraBasis.x, cameraBasis.z * cameraBasis.y, -cameraBasis.y, cameraBasis.z * cameraBasis.x);
        if (projection == 0)
        {
            position = ground * (position - cameraOffset);
        }
        else
        {
            position = ground * (anchor - cameraOffset) + (position - anchor);
        }
        position += canvasSize * 0.5;
        // Keep terrain aligned to its grid without collapsing small model triangles.
        // Actor geometry already contains the projected low-poly silhouette.
        if (projection == 0 && pixelSize > 0)
            position = floor(position / pixelSize) * pixelSize;
    }
    else
    {
        // Preserve existing inventory/map coordinates in the center of the widescreen canvas.
        position += (canvasSize - vec2(1000, 700)) * 0.5;
    }
    gl_Position = vec4(position / canvasSize * vec2(2, -2) + vec2(-1, 1), 0, 1);
    color = vertexColor * tint;
    color.a *= clamp(opacity, 0, 1);
    texUV = coordinates;
    lightEnergy = 1 + max(energy - 1, 0) * max(emission, 0);
}
