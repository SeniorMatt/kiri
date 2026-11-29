#version 440
// The upsample pass of KWin's blur (plugins/blur/shaders/upsample.frag, dual Kawase), as a Qt Quick shader.
// kawase_up.frag.qsb is built from it: qsb --qt6 --qsbversion 64 -o kawase_up.frag.qsb kawase_up.frag

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float offset;
    // half a pixel of the texture read, 0..1
    vec2 halfpixel;
};

layout(binding = 1) uniform sampler2D src;

void main()
{
    vec2 uv = qt_TexCoord0;
    vec4 sum = texture(src, uv + vec2(-halfpixel.x * 2.0, 0.0) * offset);
    sum += texture(src, uv + vec2(-halfpixel.x, halfpixel.y) * offset) * 2.0;
    sum += texture(src, uv + vec2(0.0, halfpixel.y * 2.0) * offset);
    sum += texture(src, uv + vec2(halfpixel.x, halfpixel.y) * offset) * 2.0;
    sum += texture(src, uv + vec2(halfpixel.x * 2.0, 0.0) * offset);
    sum += texture(src, uv + vec2(halfpixel.x, -halfpixel.y) * offset) * 2.0;
    sum += texture(src, uv + vec2(0.0, -halfpixel.y * 2.0) * offset);
    sum += texture(src, uv + vec2(-halfpixel.x, -halfpixel.y) * offset) * 2.0;
    fragColor = sum / 12.0;
}
