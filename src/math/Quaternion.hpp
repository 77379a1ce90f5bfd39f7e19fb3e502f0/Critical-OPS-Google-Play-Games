/**
 * @file Quaternion.hpp
 * @brief Four-dimensional unit quaternion rotations.
 */

#pragma once

#include "Vector3.hpp"

/**
 * @struct Quaternion
 * @brief Mathematical rotation quaternion representation.
 */
struct Quaternion
{
    float pos_x{0.0f};
    float pos_y{0.0f};
    float pos_z{0.0f};
    float rot_w{1.0f};

    constexpr Quaternion() = default;

    constexpr Quaternion(float first, float second, float third, float fourth) : pos_x(first), pos_y(second), pos_z(third), rot_w(fourth) {}

    constexpr Quaternion operator*(const Quaternion& other) const
    {
        return Quaternion(rot_w * other.pos_x + pos_x * other.rot_w + pos_y * other.pos_z - pos_z * other.pos_y, rot_w * other.pos_y + pos_y * other.rot_w + pos_z * other.pos_x - pos_x * other.pos_z, rot_w * other.pos_z + pos_z * other.rot_w + pos_x * other.pos_y - pos_y * other.pos_x, rot_w * other.rot_w - pos_x * other.pos_x - pos_y * other.pos_y - pos_z * other.pos_z);
    }

    constexpr Vector3 operator*(const Vector3& point) const
    {
        const float num_x = pos_x * 2.0f;
        const float num_y = pos_y * 2.0f;
        const float num_z = pos_z * 2.0f;

        const float xx = pos_x * num_x;
        const float yy = pos_y * num_y;
        const float zz = pos_z * num_z;
        const float xy = pos_x * num_y;
        const float xz = pos_x * num_z;
        const float yz = pos_y * num_z;
        const float wx = rot_w * num_x;
        const float wy = rot_w * num_y;
        const float wz = rot_w * num_z;

        return Vector3((1.0f - (yy + zz)) * point.x + (xy - wz) * point.y + (xz + wy) * point.z, (xy + wz) * point.x + (1.0f - (xx + zz)) * point.y + (yz - wx) * point.z, (xz - wy) * point.x + (yz + wx) * point.y + (1.0f - (xx + yy)) * point.z);
    }
};
