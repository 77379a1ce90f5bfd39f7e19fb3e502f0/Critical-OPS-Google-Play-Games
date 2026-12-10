#pragma once

#include "gpg/GPG.hpp"
#include "main/Snapshot.hpp"

#include <optional>

namespace memory
{

    class Reader
    {
    public:
        std::optional<model::Snapshot> capture(const gpg::Process& process, const gpg::Module& module, bool read_bones = false, int bone_mode = 0) const;
    };

} // namespace memory
