#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cmath>

// Timing matches the baked Attack action. ImpactTime is its visual key, not
// a damage event: sweep and close-front hits are active only during the strike.
namespace PlayerAttack
{
constexpr float Duration = .9f;
constexpr float ImpactTime = .38f;
constexpr float StrikeBegin = .28f;
constexpr float StrikeEnd = .48f;
constexpr float TrailLifetime = .14f;
constexpr float EdgeRadius = .08f; // Small collision tolerance in metres.
constexpr float ReachScale = 1.20f; // Expand the ribbon and sweep horizontally, not the weapon mesh.
constexpr float CloseRange = 2.f; // Fixed world metres, measured to the monster's ground centre.
constexpr size_t CloseSteps = 24;
constexpr size_t EdgePoints = 7;
constexpr size_t SweepSteps = 48; // 240 Hz over the 0.2 s strike, independent of FPS.

inline float MovementScale(float remaining)
{
    if (remaining <= 0)
        return 1.f;
    const float elapsed = (std::clamp)(Duration - remaining, 0.f, Duration);
    if (elapsed <= StrikeEnd)
        return .45f;
    // Recover the normal WASD/Shift speed smoothly during the first .2 s of recovery.
    const float t = (std::clamp)((elapsed - StrikeEnd) / .20f, 0.f, 1.f);
    return .45f + .55f * t * t * (3.f - 2.f * t);
}

struct Vec
{
    float x = 0, y = 0, z = 0;
};

using Blade = std::array<Vec, EdgePoints>;
using Path = std::array<Blade, SweepSteps + 1>;

inline Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec operator*(Vec a, float t) { return {a.x * t, a.y * t, a.z * t}; }
inline float Dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec Cross(Vec a, Vec b)
{
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

inline Vec ExpandReach(Vec point, Vec origin)
{
    point.x = origin.x + (point.x - origin.x) * ReachScale;
    point.z = origin.z + (point.z - origin.z) * ReachScale;
    return point; // Preserve the slash's height and timing.
}

inline bool InCloseRange(float dx, float dz, float heading)
{
    return dx * dx + dz * dz <= CloseRange * CloseRange &&
           dx * std::sin(heading) + dz * std::cos(heading) >= 0;
}

inline Vec CloseEdge(Vec origin, float heading, size_t index)
{
    constexpr float pi = 3.14159265359f;
    const float angle = heading - pi * .5f + pi * static_cast<float>(index) / CloseSteps;
    return {origin.x + std::sin(angle) * CloseRange, origin.y, origin.z + std::cos(angle) * CloseRange};
}

inline float Elapsed(float remaining)
{
    return remaining > 0 ? (std::clamp)(Duration - remaining, 0.f, Duration) : -1.f;
}

inline float SliceTime(size_t index)
{
    return StrikeBegin + (StrikeEnd - StrikeBegin) * static_cast<float>(index) / SweepSteps;
}

inline Blade Interpolate(const Blade &a, const Blade &b, float t)
{
    Blade out{};
    for (size_t i = 0; i < EdgePoints; ++i)
        out[i] = a[i] + (b[i] - a[i]) * t;
    return out;
}

// Both damage and the ribbon clip the SAME cached strip to their time interval.
inline bool Strip(const Path &path, size_t i, float from, float to, Blade &a, Blade &b)
{
    const float start = SliceTime(i), end = SliceTime(i + 1);
    from = (std::max)(start, from);
    to = (std::min)(end, to);
    if (to <= from)
        return false;
    a = Interpolate(path[i], path[i + 1], (from - start) / (end - start));
    b = Interpolate(path[i], path[i + 1], (to - start) / (end - start));
    return true;
}

inline float PointSegmentDistance(Vec p, Vec a, Vec b)
{
    const Vec edge = b - a;
    const float length = Dot(edge, edge);
    const float t = length > 1e-10f ? (std::clamp)(Dot(p - a, edge) / length, 0.f, 1.f) : 0.f;
    const Vec delta = p - (a + edge * t);
    return Dot(delta, delta);
}

inline float SegmentDistance(Vec p, Vec q, Vec a, Vec b)
{
    const Vec u = q - p, v = b - a, w = p - a;
    const float uu = Dot(u, u), vv = Dot(v, v), uv = Dot(u, v);
    const float uw = Dot(u, w), vw = Dot(v, w);
    if (uu < 1e-10f)
        return PointSegmentDistance(p, a, b);
    if (vv < 1e-10f)
        return PointSegmentDistance(a, p, q);

    const float denominator = uu * vv - uv * uv;
    float s = denominator > 1e-10f ? (std::clamp)((uv * vw - uw * vv) / denominator, 0.f, 1.f) : 0.f;
    float t = (uv * s + vw) / vv;
    if (t < 0)
    {
        t = 0;
        s = (std::clamp)(-uw / uu, 0.f, 1.f);
    }
    else if (t > 1)
    {
        t = 1;
        s = (std::clamp)((uv - uw) / uu, 0.f, 1.f);
    }
    const Vec delta = (p + u * s) - (a + v * t);
    return Dot(delta, delta);
}

inline bool InTriangle(Vec p, Vec a, Vec b, Vec c, Vec normal)
{
    const float epsilon = -1e-6f * Dot(normal, normal);
    return Dot(Cross(b - a, p - a), normal) >= epsilon &&
           Dot(Cross(c - b, p - b), normal) >= epsilon &&
           Dot(Cross(a - c, p - c), normal) >= epsilon;
}

inline float PointTriangleDistance(Vec p, Vec a, Vec b, Vec c)
{
    const Vec normal = Cross(b - a, c - a);
    const float n2 = Dot(normal, normal), plane = Dot(p - a, normal);
    if (n2 > 1e-10f && InTriangle(p - normal * (plane / n2), a, b, c, normal))
        return plane * plane / n2;
    return (std::min)({PointSegmentDistance(p, a, b), PointSegmentDistance(p, b, c),
                       PointSegmentDistance(p, c, a)});
}

inline Vec ClosestTrianglePoint(Vec p, Vec a, Vec b, Vec c)
{
    const Vec normal = Cross(b - a, c - a);
    const float n2 = Dot(normal, normal);
    if (n2 > 1e-10f)
    {
        const Vec projected = p - normal * (Dot(p - a, normal) / n2);
        if (InTriangle(projected, a, b, c, normal))
            return projected;
    }
    Vec closest = a;
    float distance = 1e30f;
    const std::array<Vec, 3> corners{a, b, c};
    for (size_t i = 0; i < corners.size(); ++i)
    {
        const Vec start = corners[i], edge = corners[(i + 1) % corners.size()] - start;
        const float length = Dot(edge, edge);
        const float t = length > 1e-10f ? (std::clamp)(Dot(p - start, edge) / length, 0.f, 1.f) : 0.f;
        const Vec candidate = start + edge * t, delta = candidate - p;
        if (Dot(delta, delta) < distance)
        {
            closest = candidate;
            distance = Dot(delta, delta);
        }
    }
    return closest;
}

inline float SegmentTriangleDistance(Vec p, Vec q, Vec a, Vec b, Vec c)
{
    const Vec normal = Cross(b - a, c - a);
    const float denominator = Dot(q - p, normal);
    if (std::abs(denominator) > 1e-10f)
    {
        const float t = Dot(a - p, normal) / denominator;
        if (t >= 0 && t <= 1 && InTriangle(p + (q - p) * t, a, b, c, normal))
            return 0;
    }
    return (std::min)({PointTriangleDistance(p, a, b, c), PointTriangleDistance(q, a, b, c),
                       SegmentDistance(p, q, a, b), SegmentDistance(p, q, b, c),
                       SegmentDistance(p, q, c, a)});
}

inline bool HitsCapsule(const Blade &a, const Blade &b, Vec low, Vec high, float radius, Vec *contact = nullptr)
{
    const float limit = radius * radius;
    for (size_t j = 0; j + 1 < EdgePoints; ++j)
    {
        if (SegmentTriangleDistance(low, high, a[j], b[j], b[j + 1]) <= limit)
        {
            if (contact)
                *contact = ClosestTrianglePoint((low + high) * .5f, a[j], b[j], b[j + 1]);
            return true;
        }
        if (SegmentTriangleDistance(low, high, a[j], b[j + 1], a[j + 1]) <= limit)
        {
            if (contact)
                *contact = ClosestTrianglePoint((low + high) * .5f, a[j], b[j + 1], a[j + 1]);
            return true;
        }
    }
    return false;
}
}
