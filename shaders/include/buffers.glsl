// Buffer reference ("pointer") types shared by every shader. All buffers are
// accessed through device addresses passed in push constants.
#ifndef BUFFERS_GLSL
#define BUFFERS_GLSL

#extension GL_EXT_buffer_reference : require
#extension GL_EXT_shader_explicit_arithmetic_types_int64 : require

layout(buffer_reference, std430, buffer_reference_align = 16) buffer Vec4Buffer { vec4 data[]; };
layout(buffer_reference, std430, buffer_reference_align = 4) buffer FloatBuffer { float data[]; };
layout(buffer_reference, std430, buffer_reference_align = 4) buffer UintBuffer { uint data[]; };

#endif
