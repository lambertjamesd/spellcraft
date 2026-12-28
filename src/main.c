#include <stdio.h>

#include <t3d/t3d.h>

#include "resource/material_cache.h"
#include "resource/sprite_cache.h"
#include "resource/resource_cache.h"
#include "render/camera.h"
#include "math/transform.h"
#include "savefile/savefile.h"
#include "time/time.h"
#include "collision/collision_scene.h"
#include "menu/menu_rendering.h"
#include "render/render_scene.h"

#include "render/render_batch.h"
#include "render/fog.h"
#include "scene/scene_loader.h"
#include "time/game_mode.h"
#include "render/tmesh.h"
#include "util/init.h"
#include "util/rsp_timer.h"
#include "util/screen_debug.h"
#include "effects/area_title.h"
#include "effects/fade_effect.h"
#include "audio/audio.h"
#include "config.h"
#include "overworld/overworld_load.h"
#include "render/z_clear.h"
#include "render/defs.h"
#include "profile/metrics.h"
#include "profile/profile.h"
#include "render/blur/blur.h"
#include "render/render.h"

#include <libdragon.h>
#include <n64sys.h>

#define RDPQ_VALIDATE_DETACH_ADDR    0x00800000


void setup() {
#if DEBUG_ENABLED
    debug_init_isviewer();
#endif
    // rdpq_debug_start();
    // savefile_check_for_data();
    savefile_new();
    init_engine();
    interactable_reset();
    z_clear_init();

    fade_effect_init();
    fade_effect_set((color_t){0, 0, 0, 255}, 0.0f);
    fade_effect_set((color_t){0, 0, 0, 0}, 3.0f);

    // scene_queue_next("rom:/scenes/fire_trials.scene#pot_repair");
    // scene_queue_next("rom:/scenes/fire_trials.scene#bossdoor");
    // scene_queue_next("rom:/scenes/fire_trials.scene#test_firespinroom");
    // scene_queue_next("rom:/scenes/fire_trials.scene#boxroom");
    // scene_queue_next("rom:/scenes/fire_trials.scene#runehallway");
    scene_queue_next("rom:/scenes/fire_trials.scene#runeroom");
    // scene_queue_next("rom:/scenes/fire_trials.scene#vinewalk");
    // scene_queue_next("rom:/scenes/fire_trials.scene#crossing");

    // scene_queue_next("rom:/scenes/fire_trials.scene#default");

    // scene_queue_next("rom:/scenes/overworld_test.scene");
    // scene_queue_next("rom:/scenes/ability_testing.scene");
    // scene_queue_next("rom:/scenes/material_testing.scene");
    // scene_queue_next("rom:/scenes/textuare_stresstest.scene");
    // scene_queue_next("rom:/scenes/playerhome_basement.scene");
    // scene_queue_next("rom:/scenes/StartArea_ForestWest.scene#west");
    // scene_queue_next("rom:/scenes/StartArea_TempleOutside.scene");

    current_scene = scene_load(scene_get_next());

    scene_clear_next();
    screen_debug_init();
}

void reset() {
    area_title_hide();
}

surface_t* pause_background = NULL;

void render_3d(surface_t* col, surface_t* z_buffer, struct frame_memory_pool* pool) {
    if (col > pause_background) {
        pause_background = col;
    }

    uint8_t colorAmbient[4] = {0xFF, 0xFF, 0xFF, 0xFF};

    if (current_scene && current_scene->overworld) {
        z_clear_dithered(z_buffer);
    } else {
        t3d_screen_clear_depth();
    }
    rdpq_set_color_image(col);
    rdpq_set_z_image(z_buffer);

    if (current_scene && (current_scene->clear_color.a > 128 || camera_is_touching_wall(&current_scene->player.camera_controller))) {
        t3d_screen_clear_color(RGBA32(
            current_scene->clear_color.r,
            current_scene->clear_color.g,
            current_scene->clear_color.b,
            current_scene->clear_color.a
        ));
    }
    
    t3d_frame_start();

    t3d_light_set_ambient(colorAmbient); // one global ambient light, always active
    t3d_light_set_count(0);

    T3DViewport* viewport = frame_malloc(pool, sizeof(T3DViewport));
    *viewport = t3d_viewport_create();

    if (current_scene) {
        render_scene_render(viewport, frame_pool_curr());
    }
}

static T3DViewport menu_viewpoint;

void render_menu(struct frame_memory_pool* pool) {
#if ENABLE_BIG_SCREEN_SHOT
    if (camera_is_showing_fov()) {
        return;
    }
#endif
    rdpq_sync_pipe();
    rdpq_mode_persp(false);
    rdpq_set_mode_standard();

    T3DViewport* viewport = &menu_viewpoint;
    *viewport = t3d_viewport_create();
    t3d_viewport_set_ortho(viewport, 0.0f, SCREEN_WD, SCREEN_HT, 0.0f, 1.0f, 100.0f);
    t3d_viewport_set_w_normalize(viewport, 1.0f, 1000.0f);
    
    T3DMat4 view;
    t3d_mat4_identity(&view);
    t3d_mat4_translate(&view, 0.0f, 0.0f, -50.0f);
    t3d_viewport_set_view_matrix(viewport, &view);
    t3d_viewport_attach(viewport);

    t3d_segment_set(T3D_SEGMENT_SKELETON, NULL);

    menu_render();
    screen_debug_render();
}

static float blur_strength_frames[] = {
    0.1f,
    0.15f,
    0.2f,
    0.3f,
    0.4f,
    0.6f,
    0.8f,
    1.0f,
    1.0f,
};

#define BLUR_STRENGTH_COUNT     (sizeof(blur_strength_frames) / sizeof(blur_strength_frames[0]))

uint8_t blur_frame_counter = BLUR_STRENGTH_COUNT;


#if ENABLE_PROFILE_rsp
    static timer_output_t rsp_timer_output;
#endif

#if ENABLE_METRICS
    static timer_output_t metrics_timer;
#endif

void render(surface_t* col, surface_t* zbuffer, struct frame_memory_pool* pool) {
#if ENABLE_PROFILE_rsp
    rsp_timer_start(0);
#endif

    update_render_time();

    if (current_game_mode == GAME_MODE_3D || current_game_mode == GAME_MODE_TRANSITION_TO_MENU) {
        render_3d(col, zbuffer, pool);
    } else if (current_game_mode == GAME_MODE_MENU) {
        if (blur_frame_counter < BLUR_STRENGTH_COUNT) {
            blur_buffer(pause_background->buffer, blur_strength_frames[blur_frame_counter]);
            blur_frame_counter += 1;
        }

        static surface_t background;
        background = surface_make_linear(pause_background->buffer, FMT_RGBA16, pause_background->width, pause_background->height);
        rdpq_sync_pipe();
        rdpq_set_mode_standard();
        rdpq_mode_combiner(RDPQ_COMBINER_TEX);
        rdpq_tex_blit(&background, 0, 0, NULL);
    }
    render_menu(pool);

    render_parity = render_parity ^ 0x1;

#if ENABLE_PROFILE_rsp
    rsp_timer_end(0, &rsp_timer_output);
#endif
#if ENABLE_PROFILE_rsp
    debugf("render = %f\n", rsp_timer_output_ms(&rsp_timer_output));
#endif
}

#define MAX_FRAME_CATCHUP   2
#define VI_PER_FRAME 2
volatile static int8_t vi_delay;

void on_vi_interrupt() {
    if (vi_delay > -MAX_FRAME_CATCHUP * VI_PER_FRAME) {
        vi_delay -= 1;
    }
}

bool check_scene_load() {
    if (!scene_has_next()) {
        return false;
    }

    rspq_wait();

    if (current_scene) {
        scene_release(current_scene);
        current_scene = NULL;
    }
    reset();
    current_scene = scene_load(scene_get_next());
    scene_clear_next();

    return false;
}

#define DEBUG_CONNECT_DELAY     TICKS_FROM_MS(2500)

void step_simulation() {
    if (update_has_layer(UPDATE_LAYER_WORLD | UPDATE_LAYER_CUTSCENE)) {
        SC_PROFILE_START(main);
        collision_scene_collide();
        SC_PROFILE_END(main, collision_scene_collide);
    }
    SC_PROFILE_START(main);
    update_dispatch();
    SC_PROFILE_END(main, update_dispatch);
}

static int buffer_count = 3;
static resolution_t custom_res = {SCREEN_WD, SCREEN_HT, false};

bool render_frame(surface_t* zbuffer) {
    if (current_game_mode == GAME_MODE_TRANSITION_TO_MENU) {
        buffer_count = 2;
        display_change(custom_res, DEPTH_16_BPP, 2, GAMMA_NONE, FILTERS_DISABLED);

        surface_t* fb = display_get();
        
        frame_memory_pool_t* pool = frame_pool_curr();
        frame_pool_reset(pool);

        rdpq_attach(fb, zbuffer);

        render_3d(pause_background, zbuffer, pool);
        rdpq_sync_pipe();

        // copy the frame buffer into the z buffer
        // to be used as the background while the game
        // is paused
        rdpq_set_color_image_raw(
            0, 
            PhysicalAddr(pause_background->buffer), 
            FMT_RGBA16, 
            pause_background->width, 
            pause_background->height, 
            pause_background->stride
        );
        
        rdpq_set_mode_standard();
        rdpq_mode_combiner(RDPQ_COMBINER_TEX);
        rdpq_tex_blit(pause_background, 0, 0, NULL);

        rdpq_sync_pipe();
        rdpq_set_color_image(fb);

        render_menu(pool);

        rdpq_detach_show();

        current_game_mode = GAME_MODE_MENU;
        
        frame_pool_next();

        return true;
    }

    if (buffer_count == 2 && current_game_mode == GAME_MODE_3D) {
        display_change(custom_res, DEPTH_16_BPP, 3, GAMMA_NONE, FILTERS_DISABLED);
    }

    surface_t* fb = display_try_get();

    if (!fb) {
        return false;
    }
        
    frame_memory_pool_t* pool = frame_pool_curr();
    frame_pool_reset(pool);

    rdpq_attach(fb, zbuffer);

    render(fb, zbuffer, pool);

    rdpq_detach_show();

    frame_pool_next();

    return true;
}

void* zbuffer_data;

int main(void)
{
	if (get_tv_type() == 0) //TEMP: if PAL, adjust vertical res
	{
		custom_res.height = 288;
	}

    display_init(custom_res, DEPTH_16_BPP, 3, GAMMA_NONE, FILTERS_DISABLED);
    // display_set_fps_limit(30.0f);

	// *(volatile uint32_t*)0xA4400000 |= 0x300; //disables resampling on the VI
	
	rdpq_init();
    t3d_init((T3DInitParams){});
    tpx_init((TPXInitParams){});
    dfs_init(DFS_DEFAULT_LOCATION);
    pifile_init();
    joypad_init();

    surface_t zbuffer = surface_alloc(FMT_RGBA16, custom_res.width, custom_res.height);
    zbuffer_data = zbuffer.buffer;

#if DEBUG_ENABLED
    debug_init_usblog();
    console_set_debug(true);

    // give time for the debugger to connect
    long long start_time = timer_ticks();
    while (timer_ticks() - start_time < DEBUG_CONNECT_DELAY);
#endif

    setup();

#if ENABLE_PROFILE_rsp || ENABLE_METRICS
    rsp_timer_init();
#endif

#if ENABLE_METRICS
    metrics_init();
#endif
    
    register_VI_handler(on_vi_interrupt);

#if DEBUG_ENABLED
    debugf("game started\n");
#endif

    while(1) {
        // runs before check_scene_load so sweeps are still queued on scene loads
        resource_cache_update();
        savefile_check_autosave();
        if (current_scene && current_scene->overworld) {
            SC_PROFILE_START(main);
            overworld_check_unload_queue(current_scene->overworld);
            SC_PROFILE_END(main, overworld_check_unload_queue);
        }

        incremental_loader_process_queue(TICKS_FROM_MS(2));

        while (vi_delay > 0) {}

        int update_count = -vi_delay / VI_PER_FRAME + 1;

        if (check_scene_load()) {
            continue;
        }
        
        mixer_try_play();

        SC_PROFILE_START(main);

#if ENABLE_METRICS
        metric_cpu_start(PERFORMANCE_METRIC_RENDER_TIME);
        rsp_timer_start(1);
#endif

        if (render_frame(&zbuffer)) {
#if ENABLE_METRICS
            metric_cpu_end(PERFORMANCE_METRIC_RENDER_TIME);
            rsp_timer_end(1, &metrics_timer);
            metric_set(PERFORMANCE_METRIC_RSP_TIME, rsp_timer_output_ms(&metrics_timer));
#endif
        }
        
        SC_PROFILE_END(main, render);
#if ENABLE_METRICS
        metric_cpu_start(PERFORMANCE_METRIC_UPDATE_TIME);
#endif
        for (int it = 0; it < update_count; it += 1) {
            SC_PROFILE_START(main);
            joypad_poll();
            struct Vector3 right;

            camera_t* camera = render_scene_active_camera();

            if (camera) {
                quatMultVector(&camera->transform.rotation, &gRight, &right);
                audio_update_listener(&camera->transform.position, &right);
            } else {
                audio_update_listener(&gZeroVec, &gRight);
            }
            audio_player_update();
    #if ENABLE_BIG_SCREEN_SHOT
            if (joypad_get_buttons_pressed(0).l) {
                camera_next_sub_fov();
            }
    
            if (!camera_is_showing_fov()) {
                step_simulation();
            }
    #else
            step_simulation();
    #endif
            
            vi_delay += VI_PER_FRAME;

            SC_PROFILE_END(main, update);
        }
    
#if ENABLE_METRICS
        metric_cpu_end(PERFORMANCE_METRIC_UPDATE_TIME);
        heap_stats_t stats;
        sys_get_heap_stats(&stats);

        if (is_memory_expanded()) {
            stats.total -= 1024 * 1024 * 4;
        }
        
        metric_set(PERFORMANCE_METRIC_RAM, (float)stats.used / (float)stats.total);
        metric_set(PERFORMANCE_METRIC_RAM_FRAG, (float)stats.fragmented / (float)stats.total);
#endif
    }
}