/**
 * @file Vector2.hpp
 * @brief Two-dimensional floating-point vector math.
 */

#pragma once

#include <cmath>

/**
 * @struct Vector2
 * @brief Two-dimensional vector representation.
 */
struct Vector2
{
    float x{0.0f};
    float y{0.0f};

    constexpr Vector2() = default;

    constexpr Vector2(float first, float second) : x(first), y(second) {}

    constexpr Vector2 operator+(const Vector2& other) const
    {
        return {x + other.x, y + other.y};
    }

    constexpr Vector2 operator-(const Vector2& other) const
    {
        return {x - other.x, y - other.y};
    }

    constexpr Vector2 operator*(float scale) const
    {
        return {x * scale, y * scale};
    }

    constexpr Vector2 operator/(float scale) const
    {
        return {x / scale, y / scale};
    }

    [[nodiscard]] float LengthSq() const
    {
        return x * x + y * y;
    }

    [[nodiscard]] float Length() const
    {
        return std::sqrt(LengthSq());
    }

    [[nodiscard]] Vector2 Normalized() const
    {
        const float length = Length();
        if (length <= 0.0001f)
        {
            return {0.0f, 0.0f};
        }
        return {x / length, y / length};
    }

    [[nodiscard]] float Dot(const Vector2& other) const
    {
        return x * other.x + y * other.y;
    }

    [[nodiscard]] float Distance(const Vector2& other) const
    {
        return (*this - other).Length();
    }
};
