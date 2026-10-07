#pragma once

#include <array>
#include <vector>
#include <fstream>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <algorithm>

// Offline-baked rigid skin transforms. Editing the Blender action needs only
// re-exporting player.walk, not changing runtime gait equations.
class PlayerAnimation
{
public:
    using Matrix = std::array<float, 16>;
    using Pose = std::array<Matrix, 9>;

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
        m_samples.swap(samples);
        return true;
    }

    float Distance() const { return m_distance; }

    Pose Sample(float phase, float blend) const
    {
        Pose result{};
        for (auto &m : result) m = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
        if (m_samples.empty() || !std::isfinite(phase) || !std::isfinite(blend)) return result;
        blend = (std::clamp)(blend, 0.f, 1.f);
        float cycle = phase / 6.28318530718f;
        cycle -= std::floor(cycle);
        const float frame = cycle * static_cast<float>(m_samples.size()-1);
        const size_t a = (std::min)(static_cast<size_t>(frame), m_samples.size()-2);
        const float t = frame-static_cast<float>(a);
        for (size_t i = 0; i < result.size(); ++i)
        {
            const auto &ka = m_samples[a][i], &kb = m_samples[a+1][i];
            float dot = 0;
            for (int j = 3; j < 7; ++j) dot += ka[j]*kb[j];
            std::array<float, 4> q{};
            float norm = 0;
            for (int j = 0; j < 4; ++j)
            {
                q[j] = ka[j+3]*(1-t) + kb[j+3]*t*(dot < 0 ? -1.f : 1.f);
                norm += q[j]*q[j];
            }
            norm = std::sqrt(norm);
            for (float &value : q) value /= norm;
            const float sign = q[3] < 0 ? -1.f : 1.f;
            norm = 0;
            for (int j = 0; j < 4; ++j)
            {
                q[j] = q[j]*sign*blend + (j == 3 ? 1-blend : 0);
                norm += q[j]*q[j];
            }
            norm = std::sqrt(norm);
            for (float &value : q) value /= norm;
            const float x=q[0], y=q[1], z=q[2], w=q[3];
            result[i] = {1-2*(y*y+z*z), 2*(x*y+z*w), 2*(x*z-y*w), 0,
                         2*(x*y-z*w), 1-2*(x*x+z*z), 2*(y*z+x*w), 0,
                         2*(x*z+y*w), 2*(y*z-x*w), 1-2*(x*x+y*y), 0,
                         (ka[0]*(1-t)+kb[0]*t)*blend,
                         (ka[1]*(1-t)+kb[1]*t)*blend,
                         (ka[2]*(1-t)+kb[2]*t)*blend, 1};
        }
        return result;
    }

private:
    using Frame = std::array<std::array<float, 7>, 9>;
    std::vector<Frame> m_samples;
    float m_distance = .36f;
};
