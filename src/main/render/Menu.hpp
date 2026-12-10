#pragma once

#include "gpg/GPG.hpp"
#include "main/Settings.hpp"
#include "main/render/Widgets.hpp"

namespace render
{

    class Menu
    {
    public:
        void draw(model::Settings& settings, gpg::Context& context);

    private:
        Animator animator_{};
    };

} // namespace render
