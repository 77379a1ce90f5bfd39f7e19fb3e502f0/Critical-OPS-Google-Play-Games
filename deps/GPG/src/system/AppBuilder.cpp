#include "AppBuilder.hpp"
#include "Runtime.hpp"

namespace gpg
{

    AppBuilder::AppBuilder(std::string_view package_name) : m_impl(std::make_unique<Impl>(package_name)) {}

    AppBuilder::~AppBuilder() = default;
    AppBuilder::AppBuilder(AppBuilder&&) noexcept = default;
    AppBuilder& AppBuilder::operator=(AppBuilder&&) noexcept = default;

    AppBuilder& AppBuilder::with_module(std::string_view module_name)
    {
        m_impl->module_name = module_name;
        return *this;
    }

    AppBuilder& AppBuilder::with_title(std::string_view title)
    {
        m_impl->render_config.title = title;
        return *this;
    }

    AppBuilder& AppBuilder::with_app_window(int width, int height, bool borderless)
    {
        m_impl->render_config.app_width = width;
        m_impl->render_config.app_height = height;
        m_impl->render_config.app_borderless = borderless;
        m_impl->render_config.enable_app = true;
        return *this;
    }

    AppBuilder& AppBuilder::with_app_clear_color(float r, float g, float b, float a)
    {
        m_impl->render_config.app_clear_color[0] = r;
        m_impl->render_config.app_clear_color[1] = g;
        m_impl->render_config.app_clear_color[2] = b;
        m_impl->render_config.app_clear_color[3] = a;
        return *this;
    }

    AppBuilder& AppBuilder::with_vsync(bool enabled)
    {
        m_impl->render_config.vsync = enabled;
        return *this;
    }

    AppBuilder& AppBuilder::with_poll_interval(std::chrono::milliseconds interval)
    {
        m_impl->poll_interval = interval;
        return *this;
    }

    AppBuilder& AppBuilder::on_app(std::function<void(Context&)> callback)
    {
        m_impl->app_callback = std::move(callback);
        if (m_impl->app_callback)
        {
            m_impl->render_config.enable_app = true;
        }
        return *this;
    }

    AppBuilder& AppBuilder::on_render(std::function<void(Context&)> callback)
    {
        m_impl->render_callback = std::move(callback);
        if (m_impl->render_callback)
        {
            m_impl->render_config.enable_overlay = true;
        }
        return *this;
    }

    std::unique_ptr<App> AppBuilder::build()
    {
        RuntimeConfig cfg{};
        cfg.target_package = std::move(m_impl->package_name);
        cfg.target_module = std::move(m_impl->module_name);
        cfg.render = std::move(m_impl->render_config);
        cfg.poll_interval = m_impl->poll_interval;
        cfg.app_callback = std::move(m_impl->app_callback);
        cfg.render_callback = std::move(m_impl->render_callback);
        return std::make_unique<Runtime>(std::move(cfg));
    }

} // namespace gpg
