#ifndef __SCENE_SCENE_DEFINITION_H__
#define __SCENE_SCENE_DEFINITION_H__

#include "../math/vector3.h"
#include "../math/vector2.h"
#include "../math/quaternion.h"
#include "../cutscene/expression.h"
#include "../collision/collider_shape.h"
#include <stdint.h>
#include <stdbool.h>

enum entity_type_id {
    ENTITY_TYPE_empty,
    ENTITY_TYPE_biter,
    ENTITY_TYPE_collectable,
    ENTITY_TYPE_crate,
    ENTITY_TYPE_ground_torch,
    ENTITY_TYPE_npc,
    ENTITY_TYPE_training_dummy,
    ENTITY_TYPE_treasure_chest,
    ENTITY_TYPE_water_cube,
    ENTITY_TYPE_mana_plant,
    ENTITY_TYPE_jelly,
    ENTITY_TYPE_jelly_king,
    ENTITY_TYPE_door,
    ENTITY_TYPE_timed_torch_puzzle,
    ENTITY_TYPE_elevator,
    ENTITY_TYPE_room_portal,
    ENTITY_TYPE_burning_thorns,
    ENTITY_TYPE_bool_and_logic,
    ENTITY_TYPE_camera_focus,
    ENTITY_TYPE_sign,
    ENTITY_TYPE_rotating_fire,
    ENTITY_TYPE_electric_ball,
    ENTITY_TYPE_electric_ball_grabber,
    ENTITY_TYPE_electric_ball_dropper,
    ENTITY_TYPE_step_switch,
    ENTITY_TYPE_pottery_wheel,
    ENTITY_TYPE_fan_switch,
    ENTITY_TYPE_trigger_cube,
    ENTITY_TYPE_line_mesh,
    ENTITY_TYPE_script_runner,
    ENTITY_TYPE_golem_enemy,
    ENTITY_TYPE_pinwheel,
    ENTITY_TYPE_breakable,
    ENTITY_TYPE_jelly_pot,
    ENTITY_TYPE_comm_stone,
    ENTITY_TYPE_repair_scene,
    ENTITY_TYPE_repair_part,
    ENTITY_TYPE_item_pickup,
    ENTITY_TYPE_repair_interaction,
    ENTITY_TYPE_pulley_gate,
    ENTITY_TYPE_dynamic_water,
    ENTITY_TYPE_cut_rope,
    ENTITY_TYPE_rune_upgrade,
    ENTITY_TYPE_boss_door,
    ENTITY_TYPE_generic_actor,
    // type enum insert point
    
    ENTITY_TYPE_count,
};

enum tutorial_menu_state {
    TUTORIAL_MENU_STATE_NONE,
    TUTORIAL_MENU_CREATE_FIRE,
    TUTORIAL_MENU_CAST,
    TUTORIAL_MENU_MEDITATE,
    TUTORIAL_STATE_COUNT,
};

enum fixed_entity_ids {
    ENTITY_ID_PLAYER = 1,
    ENTITY_ID_SUBJECT = 2,

    ENTITY_ID_FIRST_DYNAMIC,
};

#define ROOM_NONE 0xFFFF

typedef uint16_t room_id;

typedef uint32_t entity_spawner;
#define ENTITY_SPAWNER_UNLINKED 0xFFFFFFFF

struct empty_definition {
    struct Vector3 position;
    struct Vector2 rotation;
};

struct crate_definition {
    struct Vector3 position;
    struct Vector2 rotation;
    float scale;
    entity_spawner line_mesh;
};

enum collectable_type {
    COLLECTABLE_TYPE_HEALTH,
    COLLECTABLE_TYPE_MANA_UPGRADE,
    COLLECTABLE_TYPE_SPELL_SCROLL,
};

enum inventory_item_type {
    ITEM_TYPE_NONE,
    SPELL_SYMBOL_FIRE,
    SPELL_SYMBOL_WATER,
    SPELL_SYMBOL_EARTH,
    SPELL_SYMBOL_AIR,
    SPELL_SYMBOL_LIFE,

    SPELL_SYMBOL_RECAST,
    SPELL_SYMBOL_BREAK,

    ITEM_TYPE_STAFF_DEFAULT,

    ITEM_TYPE_KEY_GEM,

    ITEM_TYPE_COUNT,
};

typedef enum inventory_item_type inventory_item_type_t;

#define SPELL_SYBMOL_COUNT ITEM_TYPE_STAFF_DEFAULT

#define VARIABLE_DISCONNECTED   0xFFFF
#define SCENE_VARIABLE_FLAG 0x8000
#define INT_SIZE_MASK       0x7000
#define INT_OFFSET_MASK     0x0FFF

#define GET_INT_VAR_SIZE(var)   (data_type_t)(((var) & INT_SIZE_MASK) >> 12)

typedef uint16_t boolean_variable;
typedef uint16_t integer_variable;
typedef uint16_t any_variable;

typedef char* script_location;
typedef char* scene_entry_point;
typedef char* mesh_location;

struct line_mesh_data {
    uint8_t point_count;
    uint8_t line_count;
    char data[];
};

typedef struct line_mesh_data *line_mesh_data_ref;

struct collectable_definition {
    struct Vector3 position;
    struct Vector2 rotation;
    enum collectable_type collectable_type;
    boolean_variable has_item;
};

struct training_dummy_definition {
    struct Vector3 position;
    struct Vector2 rotation;
};

struct treasure_chest_definition {
    struct Vector3 position;
    struct Vector2 rotation;
    any_variable item;
    boolean_variable has_item;
};

struct biter_definition {
    struct Vector3 position;
    struct Vector2 rotation;
};

enum ground_torch_type {
    GROUND_TORCH_FIRE,
    GROUND_TORCH_LIGHTNING,
    GROUND_TORCH_KILN,
};

struct ground_torch_definition {
    struct Vector3 position;
    struct Vector2 rotation;
    enum ground_torch_type torch_type;
    boolean_variable lit_source;
};

struct water_cube_definition {
    struct Vector3 position;
    struct Vector2 rotation;
    struct Vector3 scale;
};

struct dynamic_water_definition {
    struct Vector3 position;
    mesh_location mesh;
    mesh_location mesh_lod1;
    collider_shape_t collider;
    struct Vector3 other_level;
    boolean_variable is_other_level;
};

struct mana_plant_definition {
    struct Vector3 position;
    struct Vector2 rotation;
};

struct jelly_definition {
    struct Vector3 position;
    struct Vector2 rotation;
};

struct jelly_king_definition {
    struct Vector3 position;
    struct Vector2 rotation;
};

struct door_definition {
    struct Vector3 position;
    struct Vector2 rotation;
    room_id room_a;
    room_id room_b;
    boolean_variable unlocked;
    integer_variable key_lock_3;
};

struct room_portal_definition {
    struct Vector3 position;
    struct Quaternion rotation;
    float scale;
    room_id room_a;
    room_id room_b;
    mesh_location mesh;
};

struct burning_thorns_definition {
    struct Vector3 position;
    struct Vector2 rotation;
    float scale;
    mesh_location mesh;
    boolean_variable is_green;
};

struct timed_torch_puzzle_definition {
    struct Vector3 position;
    float torch_time;
    boolean_variable output;
    boolean_variable input_0;
    boolean_variable input_1;
    boolean_variable input_2;
    boolean_variable input_3;
    boolean_variable input_4;
    boolean_variable input_5;
    boolean_variable input_6;
};

struct elevator_definition {
    struct Vector3 position;
    struct Vector2 rotation;
    struct Vector3 target;
    
    room_id room_a;
    room_id room_b;

    boolean_variable enabled;
    bool inv_enabled;
};

struct bool_and_logic_definition {
    struct Vector3 position;
    boolean_variable output;
    boolean_variable input_0;
    boolean_variable input_1;
    boolean_variable input_2;
    boolean_variable input_3;
    boolean_variable input_4;
    boolean_variable input_5;
    boolean_variable input_6;
    bool should_unset;
    bool input_0_invert;
    bool input_1_invert;
    bool input_2_invert;
    bool input_3_invert;
    bool input_4_invert;
    bool input_5_invert;
    bool input_6_invert;
};

struct camera_focus_definition {
    struct Vector3 position;
    struct Quaternion rotation;
    float fov;
    boolean_variable input;
    boolean_variable output;
    bool repeat;
};

enum sign_type {
    SIGN_TYPE_WOOD,
    SIGN_TYPE_STONE,
};

struct sign_definition {
    struct Vector3 position;
    struct Vector2 rotation;
    enum sign_type sign_type;
    script_location message;
};

struct rotating_fire_definition {
    struct Vector3 position;
    struct Vector2 rotation;
};

struct electric_ball_definition {
    struct Vector3 position;
    bool is_energized;
};

struct electric_ball_grabber_definition {
    struct Vector3 position;
    struct Vector2 rotation;
    boolean_variable output;
};

struct electric_ball_dropper_definition {
    struct Vector3 position;
    boolean_variable is_active;
    bool is_energized;
};

struct step_switch_definition {
    struct Vector3 position;
    boolean_variable output;
};

enum npc_type {
    NPC_TYPE_NONE,
    NPC_TYPE_PLAYER,
    NPC_TYPE_SUBJECT,
    NPC_TYPE_MENTOR,
    NPC_TYPE_JELLY_KING,
    NPC_TYPE_GENERIC,
};

enum interaction_type {
    INTERACTION_NONE,

    INTERACTION_LOOK,
    INTERACTION_MOVE,
    INTERACTION_LOOK_MOVE,
    INTERACTION_SPACE,
    INTERACTION_LOOK_SPACE,
    INTERACTION_MOVE_SPACE,
    INTERACTION_LOOK_MOVE_SPACE,
};

enum fade_colors {
    FADE_COLOR_NONE,
    FADE_COLOR_BLACK,
    FADE_COLOR_WHITE,
};

struct npc_definition {
    struct Vector3 position;
    struct Vector2 rotation;
    enum npc_type npc_type;
    script_location dialog;
};

struct script_runner_definition {
    struct Vector3 position;
    script_location target;
    bool loop;
};

struct pottery_wheel_definition {
    struct Vector3 position;
    boolean_variable input;
    integer_variable output;
};

struct fan_switch_definition {
    struct Vector3 position;
    struct Vector2 rotation;
    boolean_variable output;
};

struct trigger_cube_definition {
    struct Vector3 position;
    struct Vector2 rotation;
    struct Vector3 scale;
};

struct line_mesh_definition {
    struct Vector3 position;
    line_mesh_data_ref mesh;
};

struct golem_enemy_definition {
    struct Vector3 position;    
    struct Vector2 rotation;
    boolean_variable activated;
};

struct pinwheel_definition {
    struct Vector3 position;
    struct Quaternion rotation;
};

enum breakable_type {
    BREAKABLE_FIRE_POT_MED,
    BREAKABLE_TYPE_COUNT,
};

struct breakable_definition {
    struct Vector3 position;     
    struct Vector2 rotation; 
    enum breakable_type breakable_type;
};

struct jelly_pot_definition {
    struct Vector3 position;    
    struct Vector2 rotation; 
};

struct comm_stone_definition {
    struct Vector3 position;    
};

struct repair_scene_definition {
    struct Vector3 position;    
    struct Quaternion rotation;
    float fov;
    boolean_variable puzzle_complete;
    scene_entry_point exit_scene;
};

struct repair_part_definition {
    struct Vector3 position;    
    struct Quaternion rotation;
    struct Vector3 start_position;
    struct Quaternion start_rotation;
    boolean_variable has_part;
    bool prevent_rotation;
    entity_spawner depends_on;
    mesh_location mesh;
};

struct item_pickup_definition {
    struct Vector3 position;
    struct Vector2 rotation;
    boolean_variable has_item;
    integer_variable has_item_count;
    mesh_location mesh;
};

struct repair_interaction_definition {
    struct Vector3 position;
    struct Vector2 rotation;
    boolean_variable is_repaired;
    mesh_location broken_mesh;
    mesh_location repaired_mesh;
    scene_entry_point on_interact;
};

struct pulley_gate_definition {
    struct Vector3 position;    
    struct Vector2 rotation;
    struct Vector3 harness_position;
    boolean_variable output;
};

struct cut_rope_definition {
    struct Vector3 position;
    entity_spawner connected_to;
};

struct rune_upgrade_definition {
    struct Vector3 position;    
    struct Vector2 rotation;
    mesh_location mesh;
    integer_variable rune_level;
    boolean_variable has_item;
};

struct boss_door_definition {
    struct Vector3 position;
    struct Vector2 rotation;
    room_id room_a;
    room_id room_b;
    boolean_variable unlocked;
    scene_entry_point on_interact;
};

struct generic_actor_definition {
    struct Vector3 position;
    struct Vector2 rotation;
    mesh_location mesh;
    collider_shape_t collider;
};

// definition insert point

#endif