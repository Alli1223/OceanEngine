// Layouts of ocean::ui::Canvas.
#ifndef UI_GLSL
#define UI_GLSL
#extension GL_EXT_buffer_reference : require

struct UiVertex {
    vec2 position, uv;
    uint color, shape;
};
struct UiShape {
    vec2 halfSize;
    float radius, border;
    uint fill, lower, edge;
    uint material;
    float soft, seed, glow, plank;
};
layout(buffer_reference, std430, buffer_reference_align = 8) readonly buffer UiVertices { UiVertex v[]; };
layout(buffer_reference, std430, buffer_reference_align = 8) readonly buffer UiShapes { UiShape s[]; };

layout(push_constant) uniform Push {
    UiVertices vertices;
    UiShapes shapes;
    vec2 screen;
    float pixel; // size of one, in canvas units
} pc;

#endif
