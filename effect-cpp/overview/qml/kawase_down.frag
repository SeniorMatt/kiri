#version 440
// The downsample pass of KWin's blur (plugins/blur/shaders/downsample.frag, dual Kawase), as a Qt Quick shader.
// kawase_down.frag.qsb is built from it: qsb --qt6 --qsbversion 64 -o kawase_down.frag.qsb kawase_down.frag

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
    vec4 sum = texture(src, uv) * 4.0;
    sum += texture(src, uv - halfpixel.xy * offset);
    sum += texture(src, uv + halfpixel.xy * offset);
    sum += texture(src, uv + vec2(halfpixel.x, -halfpixel.y) * offset);
    sum += texture(src, uv - vec2(halfpixel.x, -halfpixel.y) * offset);
    fragColor = sum / 8.0;
}
