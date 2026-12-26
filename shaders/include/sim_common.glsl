// Shared definitions for the Position Based Fluids solver.
// Must match SimParamsGPU / SimContextGPU in engine/physics/fluid/PbfSolver.cpp.
#ifndef SIM_COMMON_GLSL
#define SIM_COMMON_GLSL

#include "buffers.glsl"
#include "waves.glsl"

struct SimParams {
    vec4 domainMin;  // xyz, w = kernel radius h
    vec4 domainMax;  // xyz, w = particle collision radius
    vec4 gravity;    // xyz, w = dt
    uvec4 grid;      // xyz = cell counts, w = particle capacity
    vec4 kernel;     // x = poly6 coefficient, y = spiky gradient coefficient, z = particle mass, w = 1/h
    vec4 solver;     // x = relaxation eps, y = s_corr k, z = 1/W(dq), w = max speed
    vec4 viscosity;  // x = XSPH c, y = vorticity confinement, z = terrain friction, w = over-relaxation factor
    vec4 coupling;   // x = boundary zone width, y = boundary relaxation rate (1/s), z = wave time offset, w = wave count
    vec4 foam;       // x = generation rate, y = decay, z = trapped-air min, w = trapped-air max
    vec4 foam2;      // x = kinetic energy min, y = kinetic energy max
    vec4 terrain;    // xy = heightfield origin XZ, z = world size, w = resolution
    vec4 impulse;    // xyz = centre, w = strength (0 = none)
    vec4 impulse2;   // x = radius
    vec4 spawn;      // x = lattice spacing, yzw = lattice dimensions (for domain shifts / reset)
    vec4 oldDomainMin; // previous domain during a shift (water inside it is kept); w = 1 if valid
    vec4 oldDomainMax;
};

// Not declared readonly: its members are passed to functions taking plain buffer references.
layout(buffer_reference, std430, buffer_reference_align = 16) buffer SimContext {
    SimParams p;
    Vec4Buffer pos;          // persistent state: xyz position, w = density (for rendering)
    Vec4Buffer vel;          // persistent state: xyz velocity, w = foam amount
    Vec4Buffer sortedPos;    // state reordered by grid cell
    Vec4Buffer sortedVel;
    Vec4Buffer predUnsorted; // predicted positions before sorting
    Vec4Buffer predA;        // predicted positions, ping-pong for Jacobi iterations
    Vec4Buffer predB;
    Vec4Buffer vorticity;
    FloatBuffer lambda;
    FloatBuffer density;
    UintBuffer particleCell;
    UintBuffer particleLocal;
    UintBuffer cellCount;
    UintBuffer cellStart;
    FloatBuffer heights;
    WaveBuffer waves;
    UintBuffer state;        // [0] = particle count, [1..3] = dispatch args, [4..7] = draw args
};

#define SIM_PUSH_CONSTANTS                                                                         \
    layout(push_constant) uniform SimPush {                                                        \
        SimContext ctx;                                                                            \
        Vec4Buffer predIn;                                                                         \
        Vec4Buffer predOut;                                                                        \
        uint count;                                                                                \
    } pc;

#define SIM_WORKGROUP_SIZE 128

// Live particle count (changes on the GPU when the domain moves).
#define SIM_COUNT (pc.ctx.state.data[0])

SimParams P; // loaded once per invocation

// --- SPH kernels -------------------------------------------------------------------------------

float kernelH() { return P.domainMin.w; }

float poly6(float r2) {
    float h2 = kernelH() * kernelH();
    if (r2 >= h2) return 0.0;
    float d = h2 - r2;
    return P.kernel.x * d * d * d;
}

// Gradient of the spiky kernel with respect to p_i, for r = p_i - p_j.
vec3 spikyGrad(vec3 r, float len) {
    float h = kernelH();
    if (len >= h || len < 1e-6) return vec3(0.0);
    float d = h - len;
    return (P.kernel.y * d * d / len) * r;
}

// --- Uniform grid ------------------------------------------------------------------------------

ivec3 gridCell(vec3 p) {
    ivec3 c = ivec3(floor((p - P.domainMin.xyz) * P.kernel.w));
    return clamp(c, ivec3(0), ivec3(P.grid.xyz) - 1);
}

uint cellId(ivec3 c) { return (uint(c.z) * P.grid.y + uint(c.y)) * P.grid.x + uint(c.x); }

// Iterates all particles in the 27 cells around PI. Particles are sorted by cell
// with X fastest, so each row of 3 cells is one contiguous index range: 9 ranges.
// Requires UintBuffer locals named cellStart and cellCount in scope.
#define NEIGHBOR_LOOP_BEGIN(PI, J)                                                                 \
    {                                                                                              \
        ivec3 c_ = gridCell(PI);                                                                   \
        ivec3 g_ = ivec3(P.grid.xyz);                                                              \
        int x0_ = max(c_.x - 1, 0), x1_ = min(c_.x + 1, g_.x - 1);                                 \
        for (int z_ = max(c_.z - 1, 0); z_ <= min(c_.z + 1, g_.z - 1); ++z_)                       \
            for (int y_ = max(c_.y - 1, 0); y_ <= min(c_.y + 1, g_.y - 1); ++y_) {                 \
                uint last_ = cellId(ivec3(x1_, y_, z_));                                           \
                uint s_ = cellStart.data[cellId(ivec3(x0_, y_, z_))];                              \
                uint e_ = cellStart.data[last_] + cellCount.data[last_];                           \
                for (uint J = s_; J < e_; ++J) {

#define NEIGHBOR_LOOP_END                                                                          \
    }                                                                                              \
    }                                                                                              \
    }

// --- Terrain -----------------------------------------------------------------------------------

float terrainHeight(FloatBuffer heights, vec2 xz) {
    float res = P.terrain.w;
    float spacing = P.terrain.z / (res - 1.0);
    vec2 g = clamp((xz - P.terrain.xy) / spacing, vec2(0.0), vec2(res - 1.001));
    ivec2 i0 = ivec2(floor(g));
    vec2 f = g - vec2(i0);
    uint r = uint(res);
    uint base = uint(i0.y) * r + uint(i0.x);
    float h00 = heights.data[base], h10 = heights.data[base + 1];
    float h01 = heights.data[base + r], h11 = heights.data[base + r + 1];
    return mix(mix(h00, h10, f.x), mix(h01, h11, f.x), f.y);
}

vec3 terrainNormal(FloatBuffer heights, vec2 xz) {
    float e = P.terrain.z / (P.terrain.w - 1.0);
    float dx = terrainHeight(heights, xz + vec2(e, 0)) - terrainHeight(heights, xz - vec2(e, 0));
    float dz = terrainHeight(heights, xz + vec2(0, e)) - terrainHeight(heights, xz - vec2(0, e));
    return normalize(vec3(-dx, 2.0 * e, -dz));
}

// --- Boundaries --------------------------------------------------------------------------------

// Projects a position out of the terrain and the domain walls.
void collide(FloatBuffer heights, inout vec3 p) {
    float r = P.domainMax.w;
    float h = terrainHeight(heights, p.xz);
    if (p.y < h + 2.0 * r) {
        vec3 n = terrainNormal(heights, p.xz);
        float dist = (p.y - h) * n.y; // distance to the local tangent plane
        if (dist < r) p += n * (r - dist);
    }
    p = clamp(p, P.domainMin.xyz + r, P.domainMax.xyz - r);
}

#endif
