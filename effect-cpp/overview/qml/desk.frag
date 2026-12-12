#version 440
// Rounds the corners of a desktop's wallpaper (a layer the size of the desktop), without the mask texture OpacityMask needs.
// desk.frag.qsb is built from it: qsb --qt6 --qsbversion 64 -o desk.frag.qsb desk.frag

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 itemSize;
    float radius;
};

layout(binding = 1) uniform sampler2D source;

#extension GL_GOOGLE_include_directive : require
#include "rounded.glsl"

void main()
{
    // signed distance to the rounded rectangle, antialiased over one pixel
    float d = roundedRectDist((qt_TexCoord0 - 0.5) * itemSize, itemSize * 0.5, radius);
    fragColor = texture(source, qt_TexCoord0) * clamp(0.5 - d, 0.0, 1.0) * qt_Opacity;
}
