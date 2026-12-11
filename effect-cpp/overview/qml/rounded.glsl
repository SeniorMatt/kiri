// Shared by the overview's shaders (#include, resolved by qsb when the .qsb files are built).

// signed distance from p to a rounded rectangle centred on 0: halfSize is half its size, r its corner radius
float roundedRectDist(vec2 p, vec2 halfSize, float r)
{
    vec2 q = abs(p) - halfSize + r;
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
}
