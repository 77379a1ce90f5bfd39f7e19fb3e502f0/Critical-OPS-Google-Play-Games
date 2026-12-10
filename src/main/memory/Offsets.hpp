#pragma once

#include "math/Matrix4x4.hpp"
#include "math/Quaternion.hpp"
#include "math/Vector2.hpp"
#include "math/Vector3.hpp"

#include <cstddef>
#include <cstdint>

/*
    public class OE35FBC67D or OD58C7AFCA - Gameplay Module
    public class OB7BFED242 or OD1B069D3A - CameraSystem
    public class O187354160 or OFEF957E32 - GameSystem
    public abstract class OE6BBF6F54 or O003DC937E - Character O55D10FF5E
*/

namespace memory
{
    // Forward declarations
    struct CComponent;
    struct CGameObject;
    struct CTransformData;
    struct CTransformHierarchy;
    struct CTransform;
    struct Object;
    struct Component;
    struct Property;
    struct PlayerProperties;
    struct Player;
    struct SparseSet;
    struct ComponentPool;
    struct FrameDictionary;
    struct StateFrame;
    struct OwnerState;
    struct ArmorComponent;
    struct HitSphere;
    struct CharacterBodyPart;
    struct CharacterData;
    struct Character;
    struct FasterDictionary;
    struct GameSystem;
    struct CameraSystem;
    struct GameplayModule;

    namespace offsets
    {
        constexpr uintptr_t k_type_info_gameplay_module = 0x3195530;
    }

    /* ========================================================================
     * 1. NATIVE ENGINE STRUCTURES (Unity C++ Engine Core - Unmanaged Memory)
     * ======================================================================== */

    struct CComponent
    {
        char pad_00[0x20]{0};              // 0x00..0x20
        CGameObject* game_object{nullptr}; // 0x20
    };

    struct CComponentPair
    {
        int32_t class_id{0};            // +0x00 (raw ClassID int)
        int32_t pad_0004{0};            // +0x04
        CComponent* component{nullptr}; // +0x08
    };

    struct CComponentArray
    {
        CComponentPair* entries{nullptr};
        int32_t count{0};
    };

    struct CNode
    {
        uintptr_t next{0}; // +0x00
        uintptr_t prev{0}; // +0x08
    };

    struct CGameObject
    {
        uintptr_t vtable{0};                  // +0x00
        uint8_t pad_0008[0x18]{0};            // +0x08
        CComponentArray* components{nullptr}; // +0x20
        uint8_t pad_0028[0x1C]{0};            // +0x28
        uint16_t tag{0};                      // +0x44
        uint16_t layer{0};                    // +0x46
        uint8_t pad_0048[0x08]{0};            // +0x48
        const char* name{nullptr};            // +0x50
        CNode active_node;                    // +0x58
    };

    struct CTransformData
    {
        Vector3 local_position;    // 0x00..0x0C
        int32_t pad0{0};           // 0x0C..0x10
        Quaternion local_rotation; // 0x10..0x20
        Vector3 local_scale;       // 0x20..0x2C
        int32_t pad1{0};           // 0x2C..0x30
    };

    struct CTransformHierarchy
    {
        char pad_00[0x18]{0};                          // 0x00..0x18
        CTransformData* transform_data_array{nullptr}; // 0x18
        int32_t* parent_indices_array{nullptr};        // 0x20
    };

    struct CTransform
    {
        char pad_00[0x28]{0};                    // 0x00..0x28
        CTransformHierarchy* hierarchy{nullptr}; // 0x28
        int32_t index{0};                        // 0x30
        int32_t pad_34{0};                       // 0x34..0x38
    };

    struct CCamera
    {
        char pad_00[0x20]{0};              // 0x00..0x20
        CGameObject* game_object{nullptr}; // 0x20
        char pad_28[0xF0 - 0x28]{0};       // 0x28..0xF0
        Matrix4x4 vp_matrix;               // 0xF0..0x130
    };

    /* ========================================================================
     * 2. MANAGED STRUCTURES (IL2CPP Runtime & C# Managed Heap)
     * ======================================================================== */

    struct Il2cppClass_StaticFields
    {
        char pad_00[0x08]{0};  // 0x00..0x08
        uintptr_t instance{0}; // 0x08
    };

    struct Il2cppClass
    {
        char pad_00[0xB8]{0};                             // 0x00..0xB8
        Il2cppClass_StaticFields* static_fields{nullptr}; // 0xB8
        char pad_C0[0x104 - 0xC0]{0};                     // 0xC0..0x104
        uint32_t element_size{0};                         // 0x104
    };

    struct Il2cppArray
    {
        Il2cppClass* klass{nullptr}; // 0x00
        uint64_t monitor{0};         // 0x08
        uint64_t bounds{0};          // 0x10
        int32_t max_length{0};       // 0x18
        int32_t pad_1C{0};           // 0x1C
        uint64_t vector[1]{0};       // 0x20
    };

    template <size_t N> struct Il2cppArrayN
    {
        Il2cppClass* klass{nullptr}; // 0x00
        uint64_t monitor{0};         // 0x08
        uint64_t bounds{0};          // 0x10
        int32_t max_length{0};       // 0x18
        int32_t pad_1C{0};           // 0x1C
        uint64_t vector[N]{0};       // 0x20
    };

    struct Il2cppList
    {
        char pad_00[0x10]{0};        // 0x00..0x10
        Il2cppArray* items{nullptr}; // 0x10
        int32_t size{0};             // 0x18
        int32_t version{0};          // 0x1C
    };

    struct Il2cppString
    {
        char pad_00[0x10]{0};  // 0x00..0x10
        int32_t length{0};     // 0x10
        uint16_t chars[64]{0}; // 0x14
    };

    struct Object
    {
        char pad_00[0x10]{0};    // 0x00..0x10
        uintptr_t cached_ptr{0}; // 0x10 (IntPtr -> pointer to native C++ engine object)
    };

    struct Component : Object
    {
    };

    struct Transform : Component
    {
    };

    struct UnityCamera : Component
    {
    };

#pragma pack(push, 1)
    struct PropertyValue
    {
        union
        {
            uint64_t string;
            uint64_t array;
        };
        uint8_t type;
        union
        {
            int32_t int_value;
            int64_t long_value;
            bool bool_value;
            uint8_t byte_value;
        };
    };
#pragma pack(pop)

    struct Property
    {
        char pad_00[0x18]{0}; // 0x00..0x18
        PropertyValue value;  // 0x18
    };

    struct PlayerProperties
    {
        char pad_00[0x30]{0};        // 0x00..0x30
        Property* name{nullptr};     // 0x30
        Property* clan{nullptr};     // 0x38
        char pad_40[0x48 - 0x40]{0}; // 0x40..0x48
        Property* team{nullptr};     // 0x48
    };

    struct Player
    {
        char pad_00[0xA8]{0};                  // 0x00..0xA8
        PlayerProperties* properties{nullptr}; // 0xA8
    };

    struct SparseSet
    {
        char pad_00[0x10]{0};             // 0x00..0x10
        Il2cppArray* sparse{nullptr};     // 0x10 (int32_t[])
        Il2cppArray* dense_keys{nullptr}; // 0x18 (int32_t[])
        Il2cppArray* values{nullptr};     // 0x20 (T[])
    };

    struct ComponentPool
    {
        char pad_00[0x10]{0};           // 0x00..0x10
        SparseSet* sparse_set{nullptr}; // 0x10
    };

    struct FrameDictionary
    {
        char pad_00[0x18]{0};        // 0x00..0x18
        Il2cppArray* pools{nullptr}; // 0x18 (ComponentPool*[])
    };

    struct StateFrame
    {
        char pad_00[0x48]{0};                       // 0x00..0x48
        FrameDictionary* frame_dictionary{nullptr}; // 0x48
        int32_t current_tick{0};                    // 0x50
    };

    struct OwnerState
    {
        char pad_00[0x30]{0};             // 0x00..0x30
        StateFrame* state_frame{nullptr}; // 0x30
    };

    struct ArmorComponent
    {
        int32_t armor_def_id{0}; // 0x00
        int32_t owner_id{0};     // 0x04
        int32_t armor_points{0}; // 0x08
    };

    struct CharacterData
    {
        char pad_00[0x24]{0};        // 0x00..0x24
        Vector2 recoil;              // 0x24..0x2C
        char pad_2C[0x04]{0};        // 0x2C..0x30
        Vector2 angles;              // 0x30..0x38
        Vector3 position;            // 0x38..0x44
        Vector3 velocity;            // 0x44..0x50
        uint8_t is_grounded{0};      // 0x50
        char pad_51[0x07]{0};        // 0x51..0x58
        Vector2 view_angles;         // 0x58..0x60
        char pad_60[0x10]{0};        // 0x60..0x70
        int32_t helmet_id{0};        // 0x70 (ArmorKind == 0)
        char pad_74[0x10]{0};        // 0x74..0x84
        int32_t shots_fired{0};      // 0x84
        char pad_88[0x2C]{0};        // 0x88..0xB4
        int32_t protection_end{0};   // 0xB4
        char pad_B8[0x04]{0};        // 0xB8..0xBC
        int32_t health{0};           // 0xBC
        char pad_C0[0x04]{0};        // 0xC0..0xC4
        float armor_speed_mod{0.0f}; // 0xC4
        int32_t kevlar_id{0};        // 0xC8 (ArmorKind == 1)
        char pad_CC[0x18]{0};        // 0xCC..0xE4
        int32_t weapon_entity_id{0}; // 0xE4
        char pad_E8[0x04]{0};        // 0xE8..0xEC
        int32_t crouch_state{0};     // 0xEC
        char pad_F0[0x08]{0};        // 0xF0..0xF8
    };

    enum class BodyPart : int32_t
    {
        LOWERLEG_LEFT = 0,
        LOWERLEG_RIGHT = 1,
        UPPERLEG_LEFT = 2,
        UPPERLEG_RIGHT = 3,
        STOMACH = 4,
        CHEST = 5,
        UPPERARM_LEFT = 6,
        UPPERARM_RIGHT = 7,
        LOWERARM_LEFT = 8,
        LOWERARM_RIGHT = 9,
        HEAD = 10,
    };

    struct HitSphere
    {
        char pad_00[0x20]{0};          // 0x00..0x20
        Vector3 center;                // 0x20..0x2C
        char pad_2C[0x38 - 0x2C]{0};   // 0x2C..0x38
        Transform* transform{nullptr}; // 0x38
    };

    struct CharacterBodyPart
    {
        char pad_00[0x20]{0};                 // 0x00..0x20
        BodyPart body_part{BodyPart::HEAD};   // 0x20
        char pad_24[0x04]{0};                 // 0x24..0x28
        HitSphere* hit_sphere{nullptr};       // 0x28
        Character* parent_character{nullptr}; // 0x30
    };

    struct Character
    {
        char pad_00[0x60]{0};                     // 0x00..0x60
        GameSystem* game_system{nullptr};         // 0x60
        GameplayModule* gameplay_module{nullptr}; // 0x68
        char pad_70[0x8C - 0x70]{0};              // 0x70..0x8C
        float last_spot_time{0.0f};               // 0x8C
        char pad_90[0xB8 - 0x90]{0};              // 0x90..0xB8
        int32_t identifier{0};                    // 0xB8
        char pad_BC[0xD0 - 0xBC]{0};              // 0xBC..0xD0
        Transform* head{nullptr};                 // 0xD0
        Transform* root{nullptr};                 // 0xD8
        char pad_E0[0x110 - 0xE0]{0};             // 0xE0..0x110
        Il2cppArray* body_parts{nullptr};         // 0x110
        char pad_118[0x138 - 0x118]{0};           // 0x118..0x138
        Player* player_instance{nullptr};         // 0x138
    };

    struct FasterDictionary
    {
        char pad_00[0x10]{0};        // 0x00..0x10
        Il2cppArray* array{nullptr}; // 0x10
        char pad_18[0x30 - 0x18]{0}; // 0x18..0x30
        int32_t count{0};            // 0x30
    };

    struct GameSystem
    {
        char pad_00[0x78]{0};                   // 0x00..0x78
        FasterDictionary* player_list{nullptr}; // 0x78
    };

    struct CameraSystem
    {
        char pad_00[0x88]{0};                  // 0x00..0x88
        UnityCamera* camera{nullptr};          // 0x88
        char pad_90[0xC8 - 0x90]{0};           // 0x90..0xC8
        Character* viewing_character{nullptr}; // 0xC8
    };

    struct GameplayModule
    {
        char pad_00[0x30]{0};                 // 0x00..0x30
        GameSystem* game_system{nullptr};     // 0x30
        CameraSystem* camera_system{nullptr}; // 0x38
        char pad_40[0x90 - 0x40]{0};          // 0x40..0x90
        OwnerState* owner_state{nullptr};     // 0x90
    };

    struct Pose
    {
        Vector3 position{0.0f, 0.0f, 0.0f};
        Quaternion rotation{0.0f, 0.0f, 0.0f, 1.0f};
    };

} // namespace memory
