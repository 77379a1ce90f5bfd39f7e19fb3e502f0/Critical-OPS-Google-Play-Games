#include "main/render/Projector.hpp"

#include <algorithm>
#include <cmath>

namespace render
{

    bool Projector::project(const Matrix4x4& matrix, const Vector3& world, const Viewport& viewport, Vector3& screen) noexcept
    {
        const float px = matrix.m00 * world.x + matrix.m01 * world.y + matrix.m02 * world.z + matrix.m03;
        const float py = matrix.m10 * world.x + matrix.m11 * world.y + matrix.m12 * world.z + matrix.m13;
        const float pw = matrix.m30 * world.x + matrix.m31 * world.y + matrix.m32 * world.z + matrix.m33;

        if (std::abs(pw) < 0.001f)
        {
            return false;
        }

        const float inv_w = 1.0f / pw;
        screen.x = (1.0f + px * inv_w) * 0.5f * viewport.width;
        screen.y = (1.0f - py * inv_w) * 0.5f * viewport.height;
        screen.z = pw;
        return true;
    }

    Bounds Projector::bounds(const Vector3& head, const Vector3& root, const Quaternion& rotation, const Matrix4x4& matrix, const Viewport& viewport) noexcept
    {
        Bounds out{};

        Vector3 forward = rotation * Vector3(0.0f, 0.0f, 1.0f);
        forward.y = 0.0f;
        forward = forward.Normalized();
        const Vector3 right(forward.z, 0.0f, -forward.x);

        constexpr float half_w = 0.45f;
        constexpr float half_d = 0.40f;
        constexpr float top_pad = 0.125f;
        const float y_min = root.y;
        const float y_max = head.y + top_pad;

        Vector3 c[8];
        c[0] = Vector3(root.x, y_min, root.z) - right * half_w - forward * half_d;
        c[1] = Vector3(root.x, y_min, root.z) + right * half_w - forward * half_d;
        c[2] = Vector3(root.x, y_min, root.z) + right * half_w + forward * half_d;
        c[3] = Vector3(root.x, y_min, root.z) - right * half_w + forward * half_d;
        c[4] = Vector3(root.x, y_max, root.z) - right * half_w - forward * half_d;
        c[5] = Vector3(root.x, y_max, root.z) + right * half_w - forward * half_d;
        c[6] = Vector3(root.x, y_max, root.z) + right * half_w + forward * half_d;
        c[7] = Vector3(root.x, y_max, root.z) - right * half_w + forward * half_d;

        bool all_ok = true;
        for (int i = 0; i < 8; ++i)
        {
            if (!project(matrix, c[i], viewport, out.corners[i]) || out.corners[i].z <= 0.05f)
            {
                all_ok = false;
                break;
            }
        }

        if (all_ok)
        {
            out.min_x = out.max_x = out.corners[0].x;
            out.min_y = out.max_y = out.corners[0].y;
            for (int i = 1; i < 8; ++i)
            {
                out.min_x = (std::min)(out.min_x, out.corners[i].x);
                out.max_x = (std::max)(out.max_x, out.corners[i].x);
                out.min_y = (std::min)(out.min_y, out.corners[i].y);
                out.max_y = (std::max)(out.max_y, out.corners[i].y);
            }
            out.bottom = Vector2{
                (out.corners[0].x + out.corners[1].x + out.corners[2].x + out.corners[3].x) * 0.25f,
                (out.corners[0].y + out.corners[1].y + out.corners[2].y + out.corners[3].y) * 0.25f,
            };
            out.top = Vector2{
                (out.corners[4].x + out.corners[5].x + out.corners[6].x + out.corners[7].x) * 0.25f,
                (out.corners[4].y + out.corners[5].y + out.corners[6].y + out.corners[7].y) * 0.25f,
            };
            out.volumetric = true;
            out.visible = true;
            return out;
        }

        // 2D frustum-clip fallback when target is partially near frustum edge
        Vector3 hs{}, rs{};
        const Vector3 top_pos = head + Vector3(0.0f, top_pad, 0.0f);
        if (project(matrix, top_pos, viewport, hs) && hs.z > 0.05f && project(matrix, root, viewport, rs) && rs.z > 0.05f)
        {
            const float bh = std::abs(rs.y - hs.y);
            const float bw = bh * 0.45f;
            const float cx = (rs.x + hs.x) * 0.5f;
            out.min_x = cx - bw * 0.5f;
            out.max_x = cx + bw * 0.5f;
            out.min_y = (std::min)(hs.y, rs.y);
            out.max_y = (std::max)(hs.y, rs.y);
            out.top = Vector2{cx, out.min_y};
            out.bottom = Vector2{cx, out.max_y};
            out.visible = true;
        }
        return out;
    }

} // namespace render
