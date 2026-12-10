#pragma once

#include "main/Settings.hpp"
#include "main/Snapshot.hpp"
#include "main/render/Projector.hpp"

#include <chrono>

namespace combat
{

    class Aim
    {
    public:
        void step(const model::Snapshot& snapshot,
                  const model::Settings& settings,
                  const render::Projector& projector,
                  const render::Viewport& viewport,
                  bool active_window,
                  float dt) noexcept;

        void clear() noexcept;
        void reset() noexcept;

    private:
        float game_time() const noexcept;
        void calibrate(float last_spot) noexcept;
        bool visible(float last_spot) const noexcept;

        float rem_x_{0.0f};
        float rem_y_{0.0f};
        std::chrono::steady_clock::time_point clock_start_{};
        float clock_offset_{0.0f};
        bool clock_init_{false};
    };

} // namespace combat
