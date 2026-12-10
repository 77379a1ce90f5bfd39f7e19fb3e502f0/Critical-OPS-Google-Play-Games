#include "main/memory/Reader.hpp"
#include "main/memory/Offsets.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace memory
{
    namespace
    {
        CTransform fetch_transform(const gpg::Process& process, const Component& component) noexcept
        {
            if (!component.cached_ptr) return {};

            const auto native_comp_opt = process.try_read<CComponent>(component.cached_ptr);
            if (!native_comp_opt || !native_comp_opt->game_object) return {};

            const auto go_opt = process.try_read<CGameObject>(reinterpret_cast<uintptr_t>(native_comp_opt->game_object));
            if (!go_opt || !go_opt->components) return {};

            const auto transform_addr_opt = process.try_read<uintptr_t>(reinterpret_cast<uintptr_t>(go_opt->components) + 0x08);
            if (!transform_addr_opt || !*transform_addr_opt) return {};

            return process.try_read<CTransform>(*transform_addr_opt).value_or(CTransform{});
        }

        Pose fetch_pose(const gpg::Process& process, const CTransform& transform) noexcept
        {
            if (!transform.hierarchy || transform.index < 0 || transform.index > 50000) return {};

            const auto hierarchy_opt = process.try_read<CTransformHierarchy>(reinterpret_cast<uintptr_t>(transform.hierarchy));
            if (!hierarchy_opt || !hierarchy_opt->transform_data_array || !hierarchy_opt->parent_indices_array) return {};

            const auto data_arr = reinterpret_cast<uintptr_t>(hierarchy_opt->transform_data_array);
            const auto parent_arr = reinterpret_cast<uintptr_t>(hierarchy_opt->parent_indices_array);

            const auto data_opt = process.try_read<CTransformData>(data_arr + transform.index * sizeof(CTransformData));
            if (!data_opt) return {};

            Vector3 pos = data_opt->local_position;
            Quaternion rot = data_opt->local_rotation;

            int32_t parent = process.try_read<int32_t>(parent_arr + transform.index * sizeof(int32_t)).value_or(-1);
            for (int depth = 0; parent >= 0 && parent < 50000 && depth < 25; ++depth)
            {
                const auto p_opt = process.try_read<CTransformData>(data_arr + parent * sizeof(CTransformData));
                if (!p_opt) break;

                pos = p_opt->local_position + (p_opt->local_rotation * (pos * p_opt->local_scale));
                rot = p_opt->local_rotation * rot;

                parent = process.try_read<int32_t>(parent_arr + parent * sizeof(int32_t)).value_or(-1);
            }
            return {pos, rot};
        }

        std::string read_il2cpp_string(const gpg::Process& process, uintptr_t addr)
        {
            if (!addr) return {};
            const auto str_opt = process.try_read<Il2cppString>(addr);
            if (!str_opt || str_opt->length <= 0) return {};

            const int32_t count = (std::min)(str_opt->length, 64);
            std::string result;
            result.reserve(count);
            for (int32_t i = 0; i < count; ++i)
            {
                const uint16_t c = str_opt->chars[i];
                if (c == 0) break;
                if (c < 0x80)
                {
                    result.push_back(static_cast<char>(c));
                }
                else if (c < 0x800)
                {
                    result.push_back(static_cast<char>(0xC0 | ((c >> 6) & 0x1F)));
                    result.push_back(static_cast<char>(0x80 | (c & 0x3F)));
                }
                else
                {
                    result.push_back(static_cast<char>(0xE0 | ((c >> 12) & 0x0F)));
                    result.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3F)));
                    result.push_back(static_cast<char>(0x80 | (c & 0x3F)));
                }
            }
            return result;
        }

        std::optional<uintptr_t> lookup_sparse_set(const gpg::Process& process, uintptr_t sparse_set_addr, int32_t key, uint32_t* out_elem_size = nullptr) noexcept
        {
            if (!sparse_set_addr || key <= 0xFFFF) return std::nullopt;

            const auto set_opt = process.try_read<SparseSet>(sparse_set_addr);
            if (!set_opt || !set_opt->sparse || !set_opt->dense_keys || !set_opt->values) return std::nullopt;

            const uint16_t slot = static_cast<uint16_t>(key & 0xFFFF);
            const auto sparse_addr = reinterpret_cast<uintptr_t>(set_opt->sparse);
            const auto sparse_arr = process.try_read<Il2cppArray>(sparse_addr);
            if (!sparse_arr || sparse_arr->max_length <= 0 || static_cast<int32_t>(slot) >= sparse_arr->max_length) return std::nullopt;

            const auto dense_idx_opt = process.try_read<int32_t>(sparse_addr + 0x20 + static_cast<uintptr_t>(slot) * sizeof(int32_t));
            if (!dense_idx_opt || *dense_idx_opt < 0) return std::nullopt;

            const int32_t dense_idx = *dense_idx_opt;
            const auto dense_keys_addr = reinterpret_cast<uintptr_t>(set_opt->dense_keys);
            const auto keys_arr = process.try_read<Il2cppArray>(dense_keys_addr);
            if (!keys_arr || dense_idx >= keys_arr->max_length) return std::nullopt;

            const auto stored_key_opt = process.try_read<int32_t>(dense_keys_addr + 0x20 + static_cast<uintptr_t>(dense_idx) * sizeof(int32_t));
            if (!stored_key_opt || *stored_key_opt != key) return std::nullopt;

            const auto values_addr = reinterpret_cast<uintptr_t>(set_opt->values);
            const auto values_arr = process.try_read<Il2cppArray>(values_addr);
            if (!values_arr || dense_idx >= values_arr->max_length || !values_arr->klass) return std::nullopt;

            const auto values_klass = process.try_read<Il2cppClass>(reinterpret_cast<uintptr_t>(values_arr->klass));
            if (!values_klass || values_klass->element_size == 0) return std::nullopt;

            if (out_elem_size) *out_elem_size = values_klass->element_size;
            return values_addr + 0x20 + static_cast<uintptr_t>(dense_idx) * values_klass->element_size;
        }

        bool load_pools_from_owner_state(const gpg::Process& process, uintptr_t owner_state_addr, uintptr_t& pools_arr_addr, int32_t& pools_max_len) noexcept
        {
            if (!owner_state_addr) return false;
            const auto os = process.try_read<OwnerState>(owner_state_addr);
            if (!os || !os->state_frame) return false;

            const auto sf_frame = process.try_read<StateFrame>(reinterpret_cast<uintptr_t>(os->state_frame));
            if (!sf_frame || !sf_frame->frame_dictionary) return false;

            const auto fdict = process.try_read<FrameDictionary>(reinterpret_cast<uintptr_t>(sf_frame->frame_dictionary));
            if (!fdict || !fdict->pools) return false;

            const auto parr_addr = reinterpret_cast<uintptr_t>(fdict->pools);
            const auto parr = process.try_read<Il2cppArray>(parr_addr);
            if (!parr || parr->max_length <= 0 || parr->max_length > 512) return false;

            pools_arr_addr = parr_addr;
            pools_max_len = parr->max_length;
            return true;
        }

        int32_t read_team(const gpg::Process& process, const Player* player_ptr) noexcept
        {
            if (!player_ptr) return 0;
            const auto pl = process.try_read<Player>(reinterpret_cast<uintptr_t>(player_ptr));
            if (!pl || !pl->properties) return 0;
            const auto pp = process.try_read<PlayerProperties>(reinterpret_cast<uintptr_t>(pl->properties));
            if (!pp || !pp->team) return 0;
            const auto prop = process.try_read<Property>(reinterpret_cast<uintptr_t>(pp->team));
            if (!prop) return 0;

            int32_t team = prop->value.int_value;
            if (team < 0 || team > 10)
            {
                team = static_cast<int32_t>(prop->value.byte_value);
            }
            return team;
        }

        void resolve_bones(const gpg::Process& process,
                           uintptr_t body_parts_addr,
                           int bone_mode,
                           std::array<Vector3, 3>& out_bones,
                           uint8_t& out_mask) noexcept
        {
            if (!body_parts_addr) return;
            const auto arr = process.try_read<Il2cppArray>(body_parts_addr);
            if (!arr || arr->max_length <= 0 || arr->max_length > 32) return;

            uintptr_t ptrs[32]{};
            if (!process.read_raw(body_parts_addr + 0x20, ptrs, static_cast<size_t>(arr->max_length) * sizeof(uintptr_t)))
            {
                return;
            }

            uint8_t want_mask = 0;
            if (bone_mode == 0) want_mask = 0x01;
            else if (bone_mode == 1) want_mask = 0x02;
            else if (bone_mode == 2) want_mask = 0x04;
            else want_mask = 0x07;

            for (int32_t i = 0; i < arr->max_length && out_mask != want_mask; ++i)
            {
                if (!ptrs[i]) continue;
                const auto bp = process.try_read<CharacterBodyPart>(ptrs[i]);
                if (!bp || !bp->hit_sphere) continue;

                int slot = -1;
                if (bp->body_part == BodyPart::HEAD) slot = 0;
                else if (bp->body_part == BodyPart::CHEST) slot = 1;
                else if (bp->body_part == BodyPart::STOMACH) slot = 2;
                if (slot < 0 || (want_mask & (1u << slot)) == 0 || (out_mask & (1u << slot)) != 0) continue;

                const auto hs = process.try_read<HitSphere>(reinterpret_cast<uintptr_t>(bp->hit_sphere));
                if (!hs || !hs->transform) continue;

                const auto tr = process.try_read<Transform>(reinterpret_cast<uintptr_t>(hs->transform));
                if (!tr || !tr->cached_ptr) continue;

                Component comp{};
                comp.cached_ptr = tr->cached_ptr;
                const CTransform ct = fetch_transform(process, comp);
                if (!ct.hierarchy) continue;

                const Pose p = fetch_pose(process, ct);
                if (std::isnan(p.position.x) || p.position.LengthSq() < 0.001f) continue;

                out_bones[static_cast<size_t>(slot)] = p.position;
                out_mask |= static_cast<uint8_t>(1u << slot);
            }
        }
    } // namespace

    std::optional<model::Snapshot> Reader::capture(const gpg::Process& process, const gpg::Module& module, bool read_bones, int bone_mode) const
    {
        const auto klass_ptr = module.try_read<uint64_t>(offsets::k_type_info_gameplay_module);
        if (!klass_ptr || *klass_ptr == 0) return std::nullopt;

        const auto klass = process.try_read<Il2cppClass>(*klass_ptr);
        if (!klass || !klass->static_fields) return std::nullopt;

        const auto sf = process.try_read<Il2cppClass_StaticFields>(reinterpret_cast<uintptr_t>(klass->static_fields));
        if (!sf || !sf->instance) return std::nullopt;

        const auto gp_mod = process.try_read<GameplayModule>(sf->instance);
        if (!gp_mod || !gp_mod->camera_system || !gp_mod->game_system) return std::nullopt;

        // --- Resolve active camera & local character (no fallbacks) ---
        const auto cam_sys = process.try_read<CameraSystem>(reinterpret_cast<uintptr_t>(gp_mod->camera_system));
        if (!cam_sys || !cam_sys->camera || !cam_sys->viewing_character) return std::nullopt;

        const auto unity_cam = process.try_read<UnityCamera>(reinterpret_cast<uintptr_t>(cam_sys->camera));
        if (!unity_cam || !unity_cam->cached_ptr) return std::nullopt;

        const auto native_cam = process.try_read<CCamera>(unity_cam->cached_ptr);
        if (!native_cam || std::isnan(native_cam->vp_matrix.m00) || native_cam->vp_matrix.m00 == 0.0f) return std::nullopt;

        Component cam_comp{};
        cam_comp.cached_ptr = unity_cam->cached_ptr;
        const CTransform cam_ct = fetch_transform(process, cam_comp);
        if (!cam_ct.hierarchy) return std::nullopt;

        const Pose cam_pose = fetch_pose(process, cam_ct);
        if (std::isnan(cam_pose.position.x)) return std::nullopt;

        const uintptr_t local_char_addr = reinterpret_cast<uintptr_t>(cam_sys->viewing_character);
        const auto local_char = process.try_read<Character>(local_char_addr);
        if (!local_char || !local_char->root) return std::nullopt;

        const auto local_root_tr = process.try_read<Transform>(reinterpret_cast<uintptr_t>(local_char->root));
        if (!local_root_tr || !local_root_tr->cached_ptr) return std::nullopt;

        Component local_comp{};
        local_comp.cached_ptr = local_root_tr->cached_ptr;
        const CTransform local_ct = fetch_transform(process, local_comp);
        if (!local_ct.hierarchy) return std::nullopt;

        const Pose local_pose = fetch_pose(process, local_ct);
        if (std::isnan(local_pose.position.x) || local_pose.position.LengthSq() < 0.001f) return std::nullopt;

        model::Snapshot snapshot{};
        const Vector3 cam_fwd = cam_pose.rotation * Vector3(0.0f, 0.0f, 1.0f);
        snapshot.camera.view = native_cam->vp_matrix;
        snapshot.camera.position = cam_pose.position;
        snapshot.camera.rotation = cam_pose.rotation;
        snapshot.camera.yaw = std::atan2(cam_fwd.x, cam_fwd.z);
        snapshot.origin = local_pose.position;
        snapshot.team = read_team(process, local_char->player_instance);

        // --- Resolve FrameDictionary pools (ECS store for CharacterData & ArmorComponent) ---
        constexpr uintptr_t vector_offset = 0x20; // offsetof(Il2cppArray, vector)
        uintptr_t pools_arr_addr = 0;
        int32_t pools_max_len = 0;
        uintptr_t char_data_set_addr = 0;
        uintptr_t armor_set_addr = 0;

        if (gp_mod->owner_state)
        {
            load_pools_from_owner_state(process, reinterpret_cast<uintptr_t>(gp_mod->owner_state), pools_arr_addr, pools_max_len);
        }

        auto get_sparse_set_at = [&](int32_t pool_id) -> uintptr_t
        {
            if (!pools_arr_addr || pool_id < 0 || pool_id >= pools_max_len) return 0;
            const auto pool_ptr = process.try_read<uintptr_t>(pools_arr_addr + vector_offset + static_cast<uintptr_t>(pool_id) * sizeof(uintptr_t));
            if (!pool_ptr || !*pool_ptr) return 0;
            const auto pool = process.try_read<ComponentPool>(*pool_ptr);
            if (!pool || !pool->sparse_set) return 0;
            return reinterpret_cast<uintptr_t>(pool->sparse_set);
        };

        // --- Iterate player dictionary ---
        const auto gs = process.try_read<GameSystem>(reinterpret_cast<uintptr_t>(gp_mod->game_system));
        if (!gs || !gs->player_list) return snapshot;

        const auto fd = process.try_read<FasterDictionary>(reinterpret_cast<uintptr_t>(gs->player_list));
        if (!fd || fd->count <= 0 || fd->count > 200 || !fd->array) return snapshot;

        const auto dict_arr = process.try_read<Il2cppArray>(reinterpret_cast<uintptr_t>(fd->array));
        if (!dict_arr || dict_arr->max_length <= 0 || dict_arr->max_length > 500) return snapshot;

        const int32_t scan_len = (std::min)(dict_arr->max_length, 64);
        snapshot.actors.reserve(static_cast<size_t>(scan_len));

        for (int32_t i = 0; i < scan_len; ++i)
        {
            const auto item = process.try_read<uintptr_t>(reinterpret_cast<uintptr_t>(fd->array) + vector_offset + static_cast<uintptr_t>(i) * sizeof(uintptr_t));
            if (!item || *item == 0 || *item == local_char_addr) continue;

            const auto character = process.try_read<Character>(*item);
            if (!character || !character->root) continue;

            if (pools_arr_addr == 0 && character->gameplay_module)
            {
                if (const auto char_gm = process.try_read<GameplayModule>(reinterpret_cast<uintptr_t>(character->gameplay_module)); char_gm && char_gm->owner_state)
                {
                    load_pools_from_owner_state(process, reinterpret_cast<uintptr_t>(char_gm->owner_state), pools_arr_addr, pools_max_len);
                }
            }

            // --- Health & Armor (Kevlar + Helmet) via ECS SparseSet ---
            std::optional<CharacterData> char_data_opt;
            int32_t kevlar_points = 0;
            int32_t helmet_points = 0;

            if (pools_arr_addr != 0 && character->identifier > 0xFFFF)
            {
                if (char_data_set_addr != 0)
                {
                    uint32_t elem_size = 0;
                    if (const auto cd_addr = lookup_sparse_set(process, char_data_set_addr, character->identifier, &elem_size); cd_addr && elem_size == sizeof(CharacterData))
                    {
                        char_data_opt = process.try_read<CharacterData>(*cd_addr);
                    }
                }

                if (!char_data_opt && char_data_set_addr == 0)
                {
                    const int32_t pool_scan_limit = (std::min)(pools_max_len, 256);
                    for (int32_t p = 0; p < pool_scan_limit; ++p)
                    {
                        const uintptr_t set_addr = get_sparse_set_at(p);
                        if (!set_addr) continue;
                        uint32_t elem_size = 0;
                        if (const auto cd_addr = lookup_sparse_set(process, set_addr, character->identifier, &elem_size); cd_addr && elem_size == sizeof(CharacterData))
                        {
                            char_data_set_addr = set_addr;
                            char_data_opt = process.try_read<CharacterData>(*cd_addr);
                            break;
                        }
                    }
                }

                if (char_data_opt)
                {
                    if (char_data_opt->health <= 0) continue;

                    const int32_t probe_armor_id = (char_data_opt->kevlar_id > 0xFFFF) ? char_data_opt->kevlar_id : char_data_opt->helmet_id;
                    if (armor_set_addr == 0 && probe_armor_id > 0xFFFF)
                    {
                        const int32_t pool_scan_limit = (std::min)(pools_max_len, 256);
                        for (int32_t p = 0; p < pool_scan_limit; ++p)
                        {
                            const uintptr_t set_addr = get_sparse_set_at(p);
                            if (!set_addr) continue;
                            uint32_t elem_size = 0;
                            if (const auto a_addr = lookup_sparse_set(process, set_addr, probe_armor_id, &elem_size); a_addr && elem_size == sizeof(ArmorComponent))
                            {
                                if (const auto ac = process.try_read<ArmorComponent>(*a_addr); ac && ac->owner_id == character->identifier)
                                {
                                    armor_set_addr = set_addr;
                                    break;
                                }
                            }
                        }
                    }

                    if (armor_set_addr != 0)
                    {
                        auto read_armor_points = [&](int32_t armor_id) -> int32_t
                        {
                            if (armor_id <= 0xFFFF) return 0;
                            uint32_t elem_size = 0;
                            const auto a_addr = lookup_sparse_set(process, armor_set_addr, armor_id, &elem_size);
                            if (!a_addr || elem_size < sizeof(ArmorComponent)) return 0;
                            const auto ac = process.try_read<ArmorComponent>(*a_addr);
                            return (ac && ac->armor_points > 0) ? ac->armor_points : 0;
                        };

                        kevlar_points = read_armor_points(char_data_opt->kevlar_id);
                        helmet_points = read_armor_points(char_data_opt->helmet_id);
                    }
                }
            }

            // --- Root & Head transforms ---
            const auto root_tr = process.try_read<Transform>(reinterpret_cast<uintptr_t>(character->root));
            if (!root_tr || !root_tr->cached_ptr) continue;

            Component root_comp{};
            root_comp.cached_ptr = root_tr->cached_ptr;
            const CTransform root_ct = fetch_transform(process, root_comp);
            if (!root_ct.hierarchy) continue;

            const Pose root_pose = fetch_pose(process, root_ct);
            if (std::isnan(root_pose.position.x) || root_pose.position.LengthSq() < 0.001f) continue;

            Vector3 head_pos = root_pose.position + Vector3(0.0f, 1.8f, 0.0f);
            if (character->head)
            {
                if (const auto head_tr = process.try_read<Transform>(reinterpret_cast<uintptr_t>(character->head)); head_tr && head_tr->cached_ptr)
                {
                    Component head_comp{};
                    head_comp.cached_ptr = head_tr->cached_ptr;
                    const CTransform head_ct = fetch_transform(process, head_comp);
                    if (head_ct.hierarchy)
                    {
                        const Pose hp = fetch_pose(process, head_ct);
                        if (!std::isnan(hp.position.x) && hp.position.LengthSq() > 0.001f)
                        {
                            head_pos = hp.position;
                        }
                    }
                }
            }

            // --- Team & Name ---
            int32_t team = 0;
            std::string name;
            if (character->player_instance)
            {
                if (const auto pl = process.try_read<Player>(reinterpret_cast<uintptr_t>(character->player_instance)); pl && pl->properties)
                {
                    if (const auto pp = process.try_read<PlayerProperties>(reinterpret_cast<uintptr_t>(pl->properties)))
                    {
                        if (pp->team)
                        {
                            if (const auto tp = process.try_read<Property>(reinterpret_cast<uintptr_t>(pp->team)))
                            {
                                team = tp->value.int_value;
                                if (team < 0 || team > 10) team = static_cast<int32_t>(tp->value.byte_value);
                            }
                        }

                        auto read_prop_string = [&](Property* prop_ptr) -> std::string
                        {
                            if (!prop_ptr) return {};
                            const auto prop = process.try_read<Property>(reinterpret_cast<uintptr_t>(prop_ptr));
                            if (!prop || prop->value.string == 0) return {};
                            return read_il2cpp_string(process, static_cast<uintptr_t>(prop->value.string));
                        };

                        const std::string clan = read_prop_string(pp->clan);
                        const std::string player_name = read_prop_string(pp->name);
                        if (!clan.empty() && !player_name.empty())
                            name = "[" + clan + "] " + player_name;
                        else if (!clan.empty())
                            name = "[" + clan + "]";
                        else
                            name = player_name;
                    }
                }
            }

            model::Actor actor{};
            actor.name = std::move(name);
            actor.root = root_pose.position;
            actor.head = head_pos;
            actor.rotation = root_pose.rotation;
            actor.team = team;
            actor.spotted = character->last_spot_time;
            actor.friendly = (snapshot.team != 0 && team != 0 && team == snapshot.team);
            if (read_bones && !actor.friendly && character->body_parts)
            {
                resolve_bones(process, reinterpret_cast<uintptr_t>(character->body_parts), bone_mode, actor.bones, actor.bone_mask);
            }
            actor.vitals = char_data_opt.has_value();
            if (char_data_opt)
            {
                actor.health = char_data_opt->health;
                actor.kevlar = kevlar_points;
                actor.helmet = helmet_points;
            }
            snapshot.actors.push_back(std::move(actor));
        }

        return snapshot;
    }

} // namespace memory
