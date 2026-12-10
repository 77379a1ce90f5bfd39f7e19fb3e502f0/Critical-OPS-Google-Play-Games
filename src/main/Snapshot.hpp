#pragma once

#include "math/Matrix4x4.hpp"
#include "math/Quaternion.hpp"
#include "math/Vector3.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace model
{

    struct Camera
    {
        Matrix4x4 view{};
        Vector3 position{};
        Quaternion rotation{0.0f, 0.0f, 0.0f, 1.0f};
        float yaw{0.0f};
    };

    struct Actor
    {
        std::string name;
        Vector3 root{};
        Vector3 head{};
        Quaternion rotation{0.0f, 0.0f, 0.0f, 1.0f};
        std::array<Vector3, 3> bones{}; // 0: Head, 1: Chest, 2: Stomach
        uint8_t bone_mask{0};
        int32_t team{0};
        int32_t health{0};
        int32_t kevlar{0};
        int32_t helmet{0};
        float spotted{0.0f};
        bool friendly{false};
        bool vitals{false};
    };

    struct Snapshot
    {
        Camera camera{};
        Vector3 origin{}; // Always local character root position
        int32_t team{0};  // Always local character team
        std::vector<Actor> actors;
    };

} // namespace model
