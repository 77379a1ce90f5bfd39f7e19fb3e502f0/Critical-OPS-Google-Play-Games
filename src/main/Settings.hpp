#pragma once

namespace model
{

    struct Settings
    {
        // Active navigation (0 = Combat, 1 = ESP, 2 = Settings)
        int category{0};
        int subtab_combat{0}; // 0 = Main, 1 = Options
        int subtab_esp{0};    // 0 = Main, 1 = Options

        // COMBAT -> Main
        bool aim_enabled{false};
        bool aim_fov_circle{false};
        float aim_fov_radius{120.0f};
        float aim_smooth{5.0f};

        // COMBAT -> Options
        int aim_key{0x02};    // VK_RBUTTON (RMB)
        int aim_bone{0};      // 0 = Head, 1 = Chest, 2 = Stomach, 3 = Nearest
        int aim_fov_color{0}; // White

        // ESP -> Main (feature toggles)
        bool esp_boxes{true};
        bool esp_names{true};
        bool esp_health{true};
        bool esp_armor{true};
        bool esp_distance{true};
        bool esp_offscreen{false};
        bool esp_team_filter{false}; // ON = hide teammates

        // ESP -> Options (per-feature customization)
        int esp_box_mode{0};  // 0 = 2D, 1 = 3D
        int esp_box_style{0}; // 0 = Corner, 1 = Full
        float esp_box_thickness{1.0f};
        int esp_enemy_box_color{1}; // Red
        int esp_team_box_color{2};  // Green

        float esp_bar_width{2.0f};

        int esp_name_color{0};     // White
        int esp_distance_color{0}; // White

        float esp_indicator_size{5.0f};
        int esp_enemy_indicator_color{1}; // Red
        int esp_team_indicator_color{2};  // Green

        // SETTINGS (single view)
        int theme_accent{0}; // 0 = Blue, 1 = Red, 2 = Pink

        bool any_esp_active() const noexcept
        {
            return esp_boxes || esp_names || esp_health || esp_armor || esp_distance || esp_offscreen;
        }
    };

} // namespace model
