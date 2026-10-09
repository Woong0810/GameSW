#pragma once

#include <array>
#include <vector>
#include <fstream>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <algorithm>

// Offline-baked rigid skin transforms. Editing the Blender action needs only
// re-exporting the selected clip, not changing runtime motion equations.
class PlayerAnimation
{
public:
    using Matrix = std::array<float, 16>;
    static constexpr size_t BoneCount = 11;
    using Pose = std::array<Matrix, BoneCount>;
    using Key = std::array<float, 7>; // Translation xyz, quaternion xyzw.
    using Frame = std::array<Key, BoneCount>;

    template<class Bones>
    bool Load(std::istream &file, const Bones &bones)
    {
        m_samples.clear();
        char magic[4]{};
        uint32_t boneCount = 0, count = 0;
        float duration = 0, distance = 0;
        file.read(magic, 4);
        file.read(reinterpret_cast<char *>(&boneCount), 4);
        file.read(reinterpret_cast<char *>(&count), 4);
        file.read(reinterpret_cast<char *>(&duration), 4);
        file.read(reinterpret_cast<char *>(&distance), 4);
        if (!file || std::memcmp(magic, "PAN1", 4) || boneCount != bones.size() || count < 2 || count > 3601 ||
            !std::isfinite(duration) || duration <= 0 || duration > 60 ||
            !std::isfinite(distance) || distance <= 0 || distance > 10) return false;

        for (const auto &bone : bones)
        {
            int32_t parent = 0;
            std::array<float, 3> pivot{};
            file.read(reinterpret_cast<char *>(&parent), 4);
            file.read(reinterpret_cast<char *>(pivot.data()), 12);
            if (!file || parent != bone.parent) return false;
            const std::array<float, 3> expected{bone.x, bone.y, bone.z};
            for (int i = 0; i < 3; ++i)
                if (!std::isfinite(pivot[i]) || std::abs(pivot[i]-expected[i]) > .00001f) return false;
        }

        std::vector<Frame> samples(count);
        for (auto &frame : samples)
            for (auto &key : frame)
            {
                file.read(reinterpret_cast<char *>(key.data()), 7*sizeof(float));
                if (!file) return false;
                for (float value : key) if (!std::isfinite(value)) return false;
                float norm = 0;
                for (int j = 3; j < 7; ++j) norm += key[j]*key[j];
                if (std::abs(norm-1.f) > .001f) return false;
            }
        if (file.peek() != std::char_traits<char>::eof()) return false;
        m_distance = distance;
        m_duration = duration;
        m_samples.swap(samples);
        return true;
    }

    float Distance() const { return m_distance; }
    float Duration() const { return m_duration; }
    bool Ready() const { return !m_samples.empty(); }

    static Frame Rest()
    {
        Frame result{};
        for (auto &key : result) key[6] = 1;
        return result;
    }

    static Key Interpolate(const Key &a, const Key &b, float t)
    {
        Key result{};
        for (int j = 0; j < 3; ++j) result[j] = a[j]*(1-t)+b[j]*t;
        float dot = 0, norm = 0;
        for (int j = 3; j < 7; ++j) dot += a[j]*b[j];
        for (int j = 3; j < 7; ++j)
        {
            result[j] = a[j]*(1-t)+b[j]*t*(dot < 0 ? -1.f : 1.f);
            norm += result[j]*result[j];
        }
        norm = std::sqrt(norm);
        for (int j = 3; j < 7; ++j) result[j] /= norm;
        return result;
    }

    static Frame Blend(const Frame &a, const Frame &b, float weight)
    {
        const float t = std::isfinite(weight) ? (std::clamp)(weight, 0.f, 1.f) : 0.f;
        Frame result{};
        for (size_t i = 0; i < result.size(); ++i) result[i] = Interpolate(a[i], b[i], t);
        return result;
    }

    Frame Sample(float phase) const
    {
        if (m_samples.empty() || !std::isfinite(phase)) return Rest();
        float cycle = phase / 6.28318530718f;
        cycle -= std::floor(cycle);
        const float frame = cycle * static_cast<float>(m_samples.size()-1);
        const size_t a = (std::min)(static_cast<size_t>(frame), m_samples.size()-2);
        const float t = frame-static_cast<float>(a);
        return Blend(m_samples[a], m_samples[a+1], t);
    }

    // Clamp rather than wrap: an attack must finish at its final recovery pose.
    Frame SampleOnce(float elapsed) const
    {
        if (m_samples.empty() || !std::isfinite(elapsed)) return Rest();
        const float frame = (std::clamp)(elapsed / m_duration, 0.f, 1.f)
                            * static_cast<float>(m_samples.size()-1);
        const size_t a = (std::min)(static_cast<size_t>(frame), m_samples.size()-2);
        return Blend(m_samples[a], m_samples[a+1], frame-static_cast<float>(a));
    }

    static Pose Matrices(const Frame &frame)
    {
        Pose result{};
        for (size_t i = 0; i < result.size(); ++i)
        {
            const auto &key = frame[i];
            const float x=key[3], y=key[4], z=key[5], w=key[6];
            result[i] = {1-2*(y*y+z*z), 2*(x*y+z*w), 2*(x*z-y*w), 0,
                         2*(x*y-z*w), 1-2*(x*x+z*z), 2*(y*z+x*w), 0,
                         2*(x*z+y*w), 2*(y*z-x*w), 1-2*(x*x+y*y), 0,
                         key[0], key[1], key[2], 1};
        }
        return result;
    }

private:
    std::vector<Frame> m_samples;
    float m_distance = .36f;
    float m_duration = 1.f;
};
