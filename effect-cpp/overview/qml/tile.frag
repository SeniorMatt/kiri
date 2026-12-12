#version 440
// The tile shader: corner mask and blurred wallpaper behind the window (one pass per tile).
// tile.frag.qsb is built from it, so building Kiri needs no Qt ShaderTools:
//   qsb --qt6 --qsbversion 64 -o tile.frag.qsb tile.frag

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    // the tile's size and corner radius in px
    vec2 tileSize;
    float radius;
    // where the tile starts in this item and the item's size: the item is larger than the tile when the window's own shadow
    // (the decoration's, in the thumbnail's texture) is drawn around it
    vec2 pad;
    vec2 itemSize;
    // 1 when that shadow is drawn, and the decoration's outline width in tile px (see kiri_corners_core.frag)
    float nativeShadow;
    float outlineWidth;
    // 1 when the blurred wallpaper shows behind the window; its rect is where this tile is in that texture (0..1)
    float blurMix;
    vec4 blurRect;
    // where the window's frame is in the source texture, which also holds its shadow (0..1)
    vec4 crop;
    // KWin's onscreen blur pass: half a pixel of level 1, the offset, the saturation and the noise strength
    vec2 halfpixel;
    float offset;
    float saturation;
    float noise;
};

layout(binding = 1) uniform sampler2D source;
layout(binding = 2) uniform sampler2D blurred;

#extension GL_GOOGLE_include_directive : require
#include "rounded.glsl"

// KWin's onscreen pass (plugins/blur/shaders/onscreen.frag): the last upsample from level 1, then the colour matrix
vec3 blurAt(vec2 uv)
{
    vec4 sum = texture(blurred, uv + vec2(-halfpixel.x * 2.0, 0.0) * offset);
    sum += texture(blurred, uv + vec2(-halfpixel.x, halfpixel.y) * offset) * 2.0;
    sum += texture(blurred, uv + vec2(0.0, halfpixel.y * 2.0) * offset);
    sum += texture(blurred, uv + vec2(halfpixel.x, halfpixel.y) * offset) * 2.0;
    sum += texture(blurred, uv + vec2(halfpixel.x * 2.0, 0.0) * offset);
    sum += texture(blurred, uv + vec2(halfpixel.x, -halfpixel.y) * offset) * 2.0;
    sum += texture(blurred, uv + vec2(0.0, -halfpixel.y * 2.0) * offset);
    sum += texture(blurred, uv + vec2(-halfpixel.x, -halfpixel.y) * offset) * 2.0;
    vec3 c = sum.rgb / 12.0;
    // KWin's saturation matrix: each channel moves away from the luminance
    float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
    return clamp(mix(vec3(l), c, saturation), 0.0, 1.0);
}

// the window's own shadow around the rounded frame, as kiri_corners_core.frag reshapes it: what lies outside the rounded
// shape is the profile a straight edge has at that distance (taken past the outline), so the shadow wraps the corner
vec4 shadowAt(vec2 p, float dist)
{
    vec2 uv;
    if (radius <= 0.0) {
        uv = p / tileSize;
    } else {
        vec2 c = clamp(p, vec2(radius), max(tileSize - vec2(radius), vec2(radius)));
        vec2 n = p - c;
        float len = length(n);
        n = len > 0.0001 ? n / len : vec2(0.0, -1.0);
        float want = max(dist, 0.0) + outlineWidth;
        float t = 1e9;
        for (int a = 0; a < 2; ++a) {
            float na = a == 0 ? n.x : n.y;
            float ca = a == 0 ? c.x : c.y;
            float sa = a == 0 ? tileSize.x : tileSize.y;
            if (na < -0.0001) {
                t = min(t, (want + ca) / -na);
            } else if (na > 0.0001) {
                t = min(t, (want + sa - ca) / na);
            }
        }
        uv = (c + n * min(t, 1e5)) / tileSize;
    }
    vec2 tc = crop.xy + uv * crop.zw;
    if (tc.x < 0.0 || tc.x > 1.0 || tc.y < 0.0 || tc.y > 1.0) {
        return vec4(0.0);
    }
    return texture(source, tc);
}

void main()
{
    // distance to the rounded rectangle, 0.5 px wide edge
    vec2 P = qt_TexCoord0 * itemSize - pad;      // in the tile's px
    vec2 f = P / tileSize;                       // in the tile, 0..1
    vec2 half_ = tileSize * 0.5;
    float d = roundedRectDist(P - half_, half_, radius);
    bool inFrame = P.x >= 0.0 && P.y >= 0.0 && P.x < tileSize.x && P.y < tileSize.y;
    float cover = inFrame ? clamp(0.5 - d, 0.0, 1.0) : 0.0;
    vec4 behind = vec4(0.0);
    if (nativeShadow > 0.5 && d > -0.5) {
        behind = shadowAt(P, d) * (1.0 - cover) * qt_Opacity;
    }
    f = clamp(f, vec2(0.0), vec2(1.0));

    vec4 c = texture(source, crop.xy + f * crop.zw);
    if (blurMix > 0.0) {
        // as KWin draws it: the blur under the window with its opacity squared, its additive noise (0 to noise - 1 of
        // 255, screen-space), then the window over it with its opacity
        float o = qt_Opacity;
        float m = o * o;
        vec2 raw = blurRect.xy + f * blurRect.zw;
        vec2 uv = clamp(raw, vec2(0.0), vec2(1.0));
        // the blur texture is the desktop's wallpaper: where the tile lies past the desktop's edge (a dragged window over the
        // gap between desktops, a column hanging out sideways) there is nothing to blur, and the clamped edge pixel would
        // show as a strip; the window shows over what is behind it there, and the blur fades out over 16 px past the edge
        vec2 outside = max(-raw, raw - 1.0) * (tileSize / blurRect.zw);
        float edge = 1.0 - clamp(max(outside.x, outside.y) / 16.0, 0.0, 1.0);
        vec2 cell = floor(gl_FragCoord.xy);
        float n = floor(fract(sin(dot(cell, vec2(12.9898, 78.233))) * 43758.5453) * noise) / 255.0;
        float mm = m * edge;
        vec3 b = (blurAt(uv) + vec3(n)) * mm;
        float under = 1.0 - c.a * o;
        fragColor = vec4(c.rgb * o + b * under, 1.0 - under * (1.0 - mm)) * cover + behind;
    } else {
        fragColor = c * (cover * qt_Opacity) + behind;
    }
}
