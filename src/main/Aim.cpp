#include "main/Aim.hpp"

#include <algorithm>
#include <cmath>
#include <windows.h>

namespace combat
{

    void Aim::clear() noexcept
    {
        rem_x_ = 0.0f;
        rem_y_ = 0.0f;
    }

    void Aim::reset() noexcept
    {
        clear();
        clock_start_ = {};
        clock_offset_ = 0.0f;
        clock_init_ = false;
    }

    float Aim::game_time() const noexcept
    {
        if (!clock_init_) return 0.0f;
        const float elapsed = std::chrono::duration<float>(std::chrono::steady_clock::now() - clock_start_).count();
        return elapsed + clock_offset_;
    }

    void Aim::calibrate(float last_spot) noexcept
    {
        if (last_spot <= 0.0f || last_spot > 100000.0f) return;

        const auto now = std::chrono::steady_clock::now();
        if (!clock_init_)
        {
            clock_start_ = now;
            clock_offset_ = last_spot;
            clock_init_ = true;
            return;
        }

        const float elapsed = std::chrono::duration<float>(now - clock_start_).count();
        const float current_est = elapsed + clock_offset_;
        if (last_spot > current_est)
        {
            clock_offset_ = last_spot - elapsed;
        }
    }

    bool Aim::visible(float last_spot) const noexcept
    {
        if (last_spot <= 0.0f || !clock_init_) return false;
        return (last_spot + 0.5f) > game_time();
    }

    void Aim::step(const model::Snapshot& snapshot,
                   const model::Settings& settings,
                   const render::Projector& projector,
                   const render::Viewport& viewport,
                   bool active_window,
                   float dt) noexcept
    {
        for (const auto& actor : snapshot.actors)
        {
            calibrate(actor.spotted);
        }

        if (!settings.aim_enabled || !active_window || settings.aim_key <= 0 || viewport.width <= 0.0f || viewport.height <= 0.0f)
        {
            clear();
            return;
        }

        if ((GetAsyncKeyState(settings.aim_key) & 0x8000) == 0)
        {
            clear();
            return;
        }

        const float cx = viewport.width * 0.5f;
        const float cy = viewport.height * 0.5f;

        float best_dist = settings.aim_fov_radius;
        float best_dx = 0.0f;
        float best_dy = 0.0f;
        bool has_target = false;

        for (const auto& actor : snapshot.actors)
        {
            if (actor.friendly || !visible(actor.spotted)) continue;

            auto eval_point = [&](float tx, float ty)
            {
                const float dx = tx - cx;
                const float dy = ty - cy;
                const float dist = std::hypot(dx, dy);
                if (dist <= best_dist)
                {
                    best_dist = dist;
                    best_dx = dx;
                    best_dy = dy;
                    has_target = true;
                }
            };

            bool used_bone = false;
            auto try_bone = [&](int slot)
            {
                if ((actor.bone_mask & (1u << slot)) == 0) return false;
                Vector3 sp{};
                if (!projector.project(snapshot.camera.view, actor.bones[static_cast<size_t>(slot)], viewport, sp) || sp.z <= 0.05f)
                {
                    return false;
                }
                eval_point(sp.x, sp.y);
                return true;
            };

            if (settings.aim_bone == 3) // Nearest among Head, Chest, Stomach
            {
                for (int slot = 0; slot < 3; ++slot)
                {
                    if (try_bone(slot)) used_bone = true;
                }
            }
            else if (settings.aim_bone >= 0 && settings.aim_bone <= 2)
            {
                used_bone = try_bone(settings.aim_bone);
            }

            if (!used_bone)
            {
                const render::Bounds box = projector.bounds(actor.head, actor.root, actor.rotation, snapshot.camera.view, viewport);
                if (!box.visible) continue;

                const float tx = box.volumetric ? (box.top.x + box.bottom.x) * 0.5f : (box.min_x + box.max_x) * 0.5f;
                const float ty = box.volumetric ? (box.top.y + box.bottom.y) * 0.5f : (box.min_y + box.max_y) * 0.5f;
                eval_point(tx, ty);
            }
        }

        if (!has_target || best_dist <= 1.0f)
        {
            clear();
            return;
        }

        const float safe_dt = std::clamp(dt, 0.001f, 0.05f);
        const float dt_scale = safe_dt * 60.0f;
        const float t = std::clamp((settings.aim_smooth - 1.0f) / 24.0f, 0.0f, 1.0f);

        // Non-linear smoothness curve [1..25] -> 60Hz convergence [0.65..0.10]
        const float gain_60 = 0.10f + 0.55f * std::pow(1.0f - t, 1.6f);
        const float gain = 1.0f - std::pow(1.0f - gain_60, dt_scale);

        float step_x = best_dx * gain;
        float step_y = best_dy * gain;

        // Minimum tracking floor so mid/high smoothness doesn't stall near the target
        const float step_len = std::hypot(step_x, step_y);
        const float min_step = (std::min)(best_dist * 0.65f, (0.5f + 1.0f * (1.0f - t)) * dt_scale);
        if (step_len > 1e-4f && step_len < min_step)
        {
            const float boost = min_step / step_len;
            step_x *= boost;
            step_y *= boost;
        }

        // Per-tick magnitude clamp to prevent Windows pointer acceleration / emulator overshoot
        const float max_step = (14.0f + 50.0f * (1.0f - t)) * dt_scale;
        const float clamped_len = std::hypot(step_x, step_y);
        if (clamped_len > max_step && clamped_len > 1e-4f)
        {
            const float scale = max_step / clamped_len;
            step_x *= scale;
            step_y *= scale;
        }

        if (rem_x_ * best_dx < 0.0f) rem_x_ = 0.0f;
        if (rem_y_ * best_dy < 0.0f) rem_y_ = 0.0f;

        rem_x_ += step_x;
        rem_y_ += step_y;

        const LONG move_x = static_cast<LONG>(std::trunc(rem_x_));
        const LONG move_y = static_cast<LONG>(std::trunc(rem_y_));
        rem_x_ -= static_cast<float>(move_x);
        rem_y_ -= static_cast<float>(move_y);

        if (move_x == 0 && move_y == 0) return;

        INPUT input{};
        input.type = INPUT_MOUSE;
        input.mi.dx = move_x;
        input.mi.dy = move_y;
        input.mi.dwFlags = MOUSEEVENTF_MOVE;
        SendInput(1, &input, sizeof(INPUT));
    }

} // namespace combat
