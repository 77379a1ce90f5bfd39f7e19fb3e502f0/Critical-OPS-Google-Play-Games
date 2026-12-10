#pragma once

#include "gpg/GPG.hpp"
#include "main/Aim.hpp"
#include "main/Settings.hpp"
#include "main/memory/Reader.hpp"
#include "main/render/Menu.hpp"
#include "main/render/Overlay.hpp"
#include "main/render/Projector.hpp"

namespace engine
{

    class Engine
    {
    public:
        Engine(model::Settings& settings,
               const memory::Reader& reader,
               const render::Projector& projector,
               const render::Overlay& overlay,
               render::Menu& menu,
               combat::Aim& aim) noexcept
            : settings_(settings), reader_(reader), projector_(projector), overlay_(overlay), menu_(menu), aim_(aim) {}

        void window(gpg::Context& context);
        void frame(gpg::Context& context);

    private:
        model::Settings& settings_;
        const memory::Reader& reader_;
        const render::Projector& projector_;
        const render::Overlay& overlay_;
        render::Menu& menu_;
        combat::Aim& aim_;
    };

} // namespace engine
