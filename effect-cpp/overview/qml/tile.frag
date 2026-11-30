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

void main()
{
    // distance to the rounded rectangle, 0.5 px wide edge
    vec2 half_ = tileSize * 0.5;
    vec2 q = abs((qt_TexCoord0 - 0.5) * tileSize) - (half_ - vec2(radius));
    float d = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - radius;
    float cover = clamp(0.5 - d, 0.0, 1.0);

    vec4 c = texture(source, crop.xy + qt_TexCoord0 * crop.zw);
    if (blurMix > 0.0) {
        // as KWin draws it: the blur under the window with its opacity squared, its additive noise (0 to noise - 1 of
        // 255, screen-space), then the window over it with its opacity
        float o = qt_Opacity;
        float m = o * o;
        vec2 raw = blurRect.xy + qt_TexCoord0 * blurRect.zw;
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
        fragColor = vec4(c.rgb * o + b * under, 1.0 - under * (1.0 - mm)) * cover;
    } else {
        fragColor = c * (cover * qt_Opacity);
    }
}
