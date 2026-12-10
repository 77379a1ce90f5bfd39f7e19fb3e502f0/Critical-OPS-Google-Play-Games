/**
 * @file Vector3.hpp
 * @brief Three-dimensional floating-point vector math.
 */

#pragma once

#include <cmath>

/**
 * @struct Vector3
 * @brief Three-dimensional vector representation.
 */
struct Vector3
{
    float x{0.0f};
    float y{0.0f};
    float z{0.0f};

    constexpr Vector3() = default;

    constexpr Vector3(float first, float second, float third) : x(first), y(second), z(third) {}

    constexpr Vector3 operator+(const Vector3& other) const
    {
        return {x + other.x, y + other.y, z + other.z};
    }

    constexpr Vector3 operator-(const Vector3& other) const
    {
        return {x - other.x, y - other.y, z - other.z};
    }

    constexpr Vector3 operator*(float scale) const
    {
        return {x * scale, y * scale, z * scale};
    }

    constexpr Vector3 operator*(const Vector3& other) const
    {
        return {x * other.x, y * other.y, z * other.z};
    }

    constexpr Vector3 operator/(float scale) const
    {
        return {x / scale, y / scale, z / scale};
    }

    [[nodiscard]] float LengthSq() const
    {
        return x * x + y * y + z * z;
    }

    [[nodiscard]] float Length() const
    {
        return std::sqrt(LengthSq());
    }

    [[nodiscard]] Vector3 Normalized() const
    {
        const float length = Length();
        if (length <= 0.0001f)
        {
            return {0.0f, 0.0f, 0.0f};
        }
        return {x / length, y / length, z / length};
    }

    [[nodiscard]] float Dot(const Vector3& other) const
    {
        return x * other.x + y * other.y + z * other.z;
    }

    [[nodiscard]] Vector3 Cross(const Vector3& other) const
    {
        return {y * other.z - z * other.y, z * other.x - x * other.z, x * other.y - y * other.x};
    }

    [[nodiscard]] float Distance(const Vector3& other) const
    {
        return (*this - other).Length();
    }

    static Vector3 Lerp(const Vector3& start, const Vector3& target, float ratio)
    {
        return start + (target - start) * ratio;
    }
};
