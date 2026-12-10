#include "gpg/GPG.hpp"
#include "main/Aim.hpp"
#include "main/Engine.hpp"
#include "main/Settings.hpp"
#include "main/memory/Reader.hpp"
#include "main/render/Menu.hpp"
#include "main/render/Overlay.hpp"
#include "main/render/Projector.hpp"

int main()
{
    model::Settings settings{};
    memory::Reader reader{};
    render::Projector projector{};
    render::Overlay overlay(projector);
    render::Menu menu{};
    combat::Aim aim{};
    engine::Engine engine(settings, reader, projector, overlay, menu, aim);

    auto app = gpg::App::create("com.criticalforceentertainment.criticalops").with_module("libil2cpp.so").with_title("Xingzhe-PC").with_app_window(620, 442, true).with_vsync(true).on_app([&](gpg::Context& context) { engine.window(context); }).on_render([&](gpg::Context& context) { engine.frame(context); }).build();

    app->run();

    return 0;
}
