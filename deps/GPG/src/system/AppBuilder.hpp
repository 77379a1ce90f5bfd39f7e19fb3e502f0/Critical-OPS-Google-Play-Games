#pragma once

#include "gpg/GPG.hpp"
#include "render/RenderSystem.hpp"

#include <chrono>
#include <functional>
#include <string>

namespace gpg
{

    class AppBuilder::Impl
    {
    public:
        std::string package_name;
        std::string module_name;
        render::RenderConfig render_config{};
        std::chrono::milliseconds poll_interval{1000};
        std::function<void(Context&)> app_callback;
        std::function<void(Context&)> render_callback;

        explicit Impl(std::string_view pkg) : package_name(pkg) {}
    };

} // namespace gpg
