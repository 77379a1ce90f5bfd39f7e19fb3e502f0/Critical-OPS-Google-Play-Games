/**
 * @file Matrix4x4.hpp
 * @brief Four-dimensional matrix mathematics.
 */

#pragma once

#include "Vector3.hpp"

/**
 * @struct Matrix4x4
 * @brief Column-major four-by-four transformation matrix.
 */
struct Matrix4x4
{
    float m00, m10, m20, m30;
    float m01, m11, m21, m31;
    float m02, m12, m22, m32;
    float m03, m13, m23, m33;

    /**
     * @brief Transforms point through projection space.
     * @param point Input point coordinates.
     * @return Projected position.
     */
    [[nodiscard]] Vector3 map_point(const Vector3& point) const
    {
        const float divider = m30 * point.x + m31 * point.y + m32 * point.z + m33;
        const float factor = (divider != 0.0f) ? (1.0f / divider) : 1.0f;

        Vector3 result;
        result.x = (m00 * point.x + m01 * point.y + m02 * point.z + m03) * factor;
        result.y = (m10 * point.x + m11 * point.y + m12 * point.z + m13) * factor;
        result.z = (m20 * point.x + m21 * point.y + m22 * point.z + m23) * factor;
        return result;
    }

    /**
     * @brief Transforms point through affine subspace.
     * @param point Input point coordinates.
     * @return Transformed position.
     */
    [[nodiscard]] Vector3 map_affine(const Vector3& point) const
    {
        Vector3 result;
        result.x = m00 * point.x + m01 * point.y + m02 * point.z + m03;
        result.y = m10 * point.x + m11 * point.y + m12 * point.z + m13;
        result.z = m20 * point.x + m21 * point.y + m22 * point.z + m23;
        return result;
    }
};
