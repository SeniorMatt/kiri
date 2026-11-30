#version 440
// Draws `src` (the screen-sized wallpaper) in the middle of a larger item, 1 : 1, and repeats its edge pixels around it,
// so the blurred backdrop reaches past the screen edges without enlarging the picture.
// pad.frag.qsb is built from it: qsb --qt6 --qsbversion 64 -o pad.frag.qsb pad.frag

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    // the item's size over the screen's size
    float grow;
};

layout(binding = 1) uniform sampler2D src;

void main()
{
    // the texture's wrap mode is clamp to edge, so the outside of 0..1 is the edge pixel
    fragColor = texture(src, (qt_TexCoord0 - 0.5) * grow + 0.5) * qt_Opacity;
}
