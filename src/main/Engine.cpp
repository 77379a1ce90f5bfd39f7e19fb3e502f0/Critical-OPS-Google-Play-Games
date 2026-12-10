#include "main/Engine.hpp"

#include <algorithm>
#include <imgui.h>

namespace engine
{

    void Engine::window(gpg::Context& context)
    {
        menu_.draw(settings_, context);
    }

    void Engine::frame(gpg::Context& context)
    {
        const float width = context.width();
        const float height = context.height();
        const float raw_scale = (height > 0.0f) ? (height / 1080.0f) : 1.0f;
        const render::Viewport viewport{width, height, (std::max)(0.65f, raw_scale)};

        overlay_.watermark(context.canvas(), settings_, viewport);

        if (!context.is_attached() || !context.module().is_valid())
        {
            aim_.reset();
            return;
        }

        overlay_.reticle(context.canvas(), settings_, viewport);

        const auto snapshot = reader_.capture(context.process(), context.module(), settings_.aim_enabled, settings_.aim_bone);
        if (!snapshot)
        {
            aim_.clear();
            return;
        }

        overlay_.draw(context.canvas(), *snapshot, settings_, viewport);

        const bool active_window = context.is_game_focused() && !context.is_app_focused();
        aim_.step(*snapshot, settings_, projector_, viewport, active_window, ImGui::GetIO().DeltaTime);
    }

} // namespace engine
