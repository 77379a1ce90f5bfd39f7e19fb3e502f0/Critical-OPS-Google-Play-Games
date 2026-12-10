#pragma once

#include "math/Matrix4x4.hpp"
#include "math/Quaternion.hpp"
#include "math/Vector2.hpp"
#include "math/Vector3.hpp"

namespace render
{

    struct Viewport
    {
        float width{0.0f};
        float height{0.0f};
        float scale{1.0f};
    };

    struct Bounds
    {
        Vector3 corners[8]{};
        float min_x{0.0f}, max_x{0.0f};
        float min_y{0.0f}, max_y{0.0f};
        Vector2 bottom{};
        Vector2 top{};
        bool volumetric{false};
        bool visible{false};
    };

    class Projector
    {
    public:
        static bool project(const Matrix4x4& matrix, const Vector3& world, const Viewport& viewport, Vector3& screen) noexcept;

        static Bounds bounds(const Vector3& head, const Vector3& root, const Quaternion& rotation, const Matrix4x4& matrix, const Viewport& viewport) noexcept;
    };

} // namespace render
