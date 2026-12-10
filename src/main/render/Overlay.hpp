#pragma once

#include "main/Settings.hpp"
#include "main/Snapshot.hpp"
#include "main/render/Projector.hpp"

#include <imgui.h>

namespace render
{

    class Overlay
    {
    public:
        explicit Overlay(const Projector& projector) noexcept : projector_(projector) {}

        void draw(ImDrawList* canvas, const model::Snapshot& snapshot, const model::Settings& settings, const Viewport& viewport) const noexcept;
        void watermark(ImDrawList* canvas, const model::Settings& settings, const Viewport& viewport) const noexcept;
        void reticle(ImDrawList* canvas, const model::Settings& settings, const Viewport& viewport) const noexcept;

    private:
        const Projector& projector_;
    };

} // namespace render
