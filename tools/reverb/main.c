#include <gtk/gtk.h>
#include <stdio.h>
#include <string.h>

#include "player.h"
#include "reverb.h"
#include "wav.h"

#define ASSETS_DIR      PROJECT_ROOT "/assets"
#define AUDIO_SOURCE    PROJECT_ROOT "/src/audio/audio.c"

#define PATH_KEY        "sound-path"

// Sabine's formula, decay = 0.161 * volume / (surface area * absorption), for a
// cube shaped room where volume / surface area is size / 6. The absorption is
// the fraction of sound lost on each bounce, bare stone is lower and a
// furnished room is higher
#define ROOM_ABSORPTION     0.1
#define DECAY_PER_METER     (0.161 / (6.0 * ROOM_ABSORPTION))

struct slider {
    const char* label;
    const char* tooltip;
    double min;
    double max;
};

enum slider_index {
    SLIDER_DECAY_TIME,
    SLIDER_DAMPING,
    SLIDER_WET,

    SLIDER_COUNT,
};

static const struct slider sliders[SLIDER_COUNT] = {
    [SLIDER_DECAY_TIME] = {"Decay time", "Seconds for the tail to fade out. Bigger rooms ring for longer", 0.1, 8.0},
    [SLIDER_DAMPING] = {"Damping", "How quickly high frequencies fade. This also shortens the tail", 0.0, 0.99},
    [SLIDER_WET] = {"Wet", "Volume of the reverb", 0.0, 1.0},
};

// replaces the decay time slider when using the room size. It covers the same
// decay times so switching between them never changes the reverb
static const struct slider room_size_slider = {
    "Room size (m)",
    "Approximate width of the room in meters, used to calculate the decay time",
    0.1 / DECAY_PER_METER,
    8.0 / DECAY_PER_METER,
};

static struct {
    GtkWidget* window;
    GtkWidget* sound_list;
    GtkWidget* scales[SLIDER_COUNT];
    GtkWidget* decay_label;
    GtkWidget* use_room_size;
    GtkWidget* calculated_decay;
    GtkWidget* bypass;
    GtkWidget* stop;
    GtkWidget* status;
    bool was_playing;
} ui;

static bool is_using_room_size() {
    return gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(ui.use_room_size));
}

static reverb_params_t get_params() {
    double decay_time = gtk_range_get_value(GTK_RANGE(ui.scales[SLIDER_DECAY_TIME]));

    if (is_using_room_size()) {
        decay_time *= DECAY_PER_METER;
    }

    return (reverb_params_t){
        .decay_time = decay_time,
        .damping = gtk_range_get_value(GTK_RANGE(ui.scales[SLIDER_DAMPING])),
        .wet = gtk_range_get_value(GTK_RANGE(ui.scales[SLIDER_WET])),
    };
}

static void set_status(const char* format, ...) {
    va_list args;
    va_start(args, format);
    char* message = g_strdup_vprintf(format, args);
    va_end(args);
    gtk_label_set_text(GTK_LABEL(ui.status), message);
    g_free(message);
}

// starts the sliders on the values the game is using
static reverb_params_t read_game_params() {
    reverb_params_t result = {.decay_time = 1.2f, .damping = 0.1f, .wet = 0.4f};
    char* source;

    if (!g_file_get_contents(AUDIO_SOURCE, &source, NULL, NULL)) {
        return result;
    }

    char* start = strstr(source, "default_reverb = {");
    char* end = start ? strchr(start, '}') : NULL;

    if (end) {
        *end = '\0';

        const char* names[] = {".decay_time = ", ".damping = ", ".wet = "};
        float* values[] = {&result.decay_time, &result.damping, &result.wet};

        for (int i = 0; i < G_N_ELEMENTS(names); i += 1) {
            char* field = strstr(start, names[i]);

            if (field) {
                *values[i] = g_ascii_strtod(field + strlen(names[i]), NULL);
            }
        }
    }

    g_free(source);
    return result;
}

static void find_sounds(const char* directory, GPtrArray* result) {
    GDir* dir = g_dir_open(directory, 0, NULL);

    if (!dir) {
        return;
    }

    const char* name;

    while ((name = g_dir_read_name(dir))) {
        char* path = g_build_filename(directory, name, NULL);

        if (g_file_test(path, G_FILE_TEST_IS_DIR)) {
            find_sounds(path, result);
            g_free(path);
        } else if (g_str_has_suffix(name, ".wav")) {
            g_ptr_array_add(result, path);
        } else {
            g_free(path);
        }
    }

    g_dir_close(dir);
}

static int compare_paths(const void* a, const void* b) {
    return strcmp(*(const char**)a, *(const char**)b);
}

static void update_params() {
    reverb_params_t params = get_params();

    if (is_using_room_size()) {
        char* text = g_strdup_printf("Decay time: %.2f s", params.decay_time);
        gtk_label_set_text(GTK_LABEL(ui.calculated_decay), text);
        g_free(text);
    } else {
        gtk_label_set_text(GTK_LABEL(ui.calculated_decay), "");
    }

    if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(ui.bypass))) {
        params.wet = 0.0f;
    }

    player_set_params(&params);
}

static void on_room_size_toggled() {
    GtkWidget* scale = ui.scales[SLIDER_DECAY_TIME];
    bool use_room_size = is_using_room_size();
    const struct slider* slider = use_room_size ? &room_size_slider : &sliders[SLIDER_DECAY_TIME];
    double value = gtk_range_get_value(GTK_RANGE(scale));
    value = use_room_size ? value / DECAY_PER_METER : value * DECAY_PER_METER;

    // changing the range can clamp the old value, don't let the player hear that
    g_signal_handlers_block_by_func(scale, update_params, NULL);
    gtk_range_set_range(GTK_RANGE(scale), slider->min, slider->max);
    gtk_range_set_value(GTK_RANGE(scale), value);
    g_signal_handlers_unblock_by_func(scale, update_params, NULL);

    gtk_label_set_text(GTK_LABEL(ui.decay_label), slider->label);
    gtk_widget_set_tooltip_text(scale, slider->tooltip);
    update_params();
}

static void on_play() {
    GtkListBoxRow* row = gtk_list_box_get_selected_row(GTK_LIST_BOX(ui.sound_list));

    if (!row) {
        set_status("Select a sound first");
        return;
    }

    const char* path = g_object_get_data(G_OBJECT(row), PATH_KEY);
    const char* name = path + strlen(ASSETS_DIR "/");
    struct sound sound;
    const char* error = sound_load(&sound, path);

    if (error) {
        set_status("Can't play %s: %s", name, error);
        return;
    }

    player_play(&sound);
    set_status("Playing %s", name);
    gtk_widget_set_sensitive(ui.stop, true);
    ui.was_playing = true;
}

static void on_stop() {
    player_stop();
}

static void on_loop_toggled(GtkToggleButton* button) {
    player_set_loop(gtk_toggle_button_get_active(button));
}

static void on_copy() {
    reverb_params_t params = get_params();
    char decay_time[G_ASCII_DTOSTR_BUF_SIZE];
    char damping[G_ASCII_DTOSTR_BUF_SIZE];
    char wet[G_ASCII_DTOSTR_BUF_SIZE];

    char* text = g_strdup_printf(
        "    .decay_time = %sf,\n"
        "    .damping = %sf,\n"
        "    .wet = %sf,",
        g_ascii_formatd(decay_time, sizeof(decay_time), "%.2f", params.decay_time),
        g_ascii_formatd(damping, sizeof(damping), "%.2f", params.damping),
        g_ascii_formatd(wet, sizeof(wet), "%.2f", params.wet)
    );

    GtkClipboard* clipboard = gtk_clipboard_get(GDK_SELECTION_CLIPBOARD);
    gtk_clipboard_set_text(clipboard, text, -1);
    // lets the text outlive this program when the desktop supports it
    gtk_clipboard_store(clipboard);
    g_free(text);

    set_status("Copied, paste inside the braces of default_reverb in audio.c");
}

static gboolean on_tick(gpointer data) {
    bool is_playing = player_is_playing();

    if (ui.was_playing && !is_playing) {
        const char* error = player_get_error();

        if (error) {
            set_status("Playback failed: %s", error);
        } else {
            set_status("Stopped");
        }

        gtk_widget_set_sensitive(ui.stop, false);
    }

    ui.was_playing = is_playing;
    return G_SOURCE_CONTINUE;
}

static GtkWidget* build_sound_list() {
    ui.sound_list = gtk_list_box_new();
    gtk_list_box_set_activate_on_single_click(GTK_LIST_BOX(ui.sound_list), false);
    g_signal_connect(ui.sound_list, "row-activated", G_CALLBACK(on_play), NULL);

    GPtrArray* paths = g_ptr_array_new_with_free_func(g_free);
    find_sounds(ASSETS_DIR, paths);
    g_ptr_array_sort(paths, compare_paths);

    for (guint i = 0; i < paths->len; i += 1) {
        const char* path = g_ptr_array_index(paths, i);

        GtkWidget* label = gtk_label_new(path + strlen(ASSETS_DIR "/"));
        gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
        g_object_set(label, "margin", 6, NULL);

        GtkWidget* row = gtk_list_box_row_new();
        gtk_container_add(GTK_CONTAINER(row), label);
        g_object_set_data_full(G_OBJECT(row), PATH_KEY, g_strdup(path), g_free);
        gtk_container_add(GTK_CONTAINER(ui.sound_list), row);
    }

    g_ptr_array_free(paths, true);
    gtk_list_box_select_row(GTK_LIST_BOX(ui.sound_list), gtk_list_box_get_row_at_index(GTK_LIST_BOX(ui.sound_list), 0));

    GtkWidget* scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(scroll), GTK_SHADOW_IN);
    gtk_container_add(GTK_CONTAINER(scroll), ui.sound_list);
    return scroll;
}

static GtkWidget* build_sliders(const reverb_params_t* params) {
    double values[SLIDER_COUNT] = {
        [SLIDER_DECAY_TIME] = params->decay_time,
        [SLIDER_DAMPING] = params->damping,
        [SLIDER_WET] = params->wet,
    };

    GtkWidget* grid = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(grid), 12);

    for (int i = 0; i < SLIDER_COUNT; i += 1) {
        GtkWidget* label = gtk_label_new(sliders[i].label);
        gtk_label_set_xalign(GTK_LABEL(label), 0.0f);

        GtkWidget* scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, sliders[i].min, sliders[i].max, 0.01);
        gtk_scale_set_digits(GTK_SCALE(scale), 2);
        gtk_scale_set_value_pos(GTK_SCALE(scale), GTK_POS_RIGHT);
        gtk_widget_set_hexpand(scale, true);
        gtk_widget_set_tooltip_text(scale, sliders[i].tooltip);
        gtk_range_set_value(GTK_RANGE(scale), values[i]);
        ui.scales[i] = scale;

        if (i == SLIDER_DECAY_TIME) {
            ui.decay_label = label;
        }

        gtk_grid_attach(GTK_GRID(grid), label, 0, i, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), scale, 1, i, 1, 1);
    }

    ui.use_room_size = gtk_check_button_new_with_label("Use room size");
    gtk_widget_set_tooltip_text(ui.use_room_size, "Calculate the decay time from an approximate room size");
    g_signal_connect(ui.use_room_size, "toggled", G_CALLBACK(on_room_size_toggled), NULL);

    ui.calculated_decay = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(ui.calculated_decay), 0.0f);

    // goes right below the decay time
    gtk_grid_insert_row(GTK_GRID(grid), SLIDER_DECAY_TIME + 1);
    gtk_grid_attach(GTK_GRID(grid), ui.use_room_size, 0, SLIDER_DECAY_TIME + 1, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), ui.calculated_decay, 1, SLIDER_DECAY_TIME + 1, 1, 1);

    return grid;
}

static GtkWidget* build_buttons() {
    GtkWidget* play = gtk_button_new_with_label("Play");
    g_signal_connect(play, "clicked", G_CALLBACK(on_play), NULL);

    ui.stop = gtk_button_new_with_label("Stop");
    gtk_widget_set_sensitive(ui.stop, false);
    g_signal_connect(ui.stop, "clicked", G_CALLBACK(on_stop), NULL);

    GtkWidget* loop = gtk_check_button_new_with_label("Loop");
    g_signal_connect(loop, "toggled", G_CALLBACK(on_loop_toggled), NULL);

    ui.bypass = gtk_check_button_new_with_label("Bypass reverb");
    gtk_widget_set_tooltip_text(ui.bypass, "Hear the original sound. Doesn't change what is copied");
    g_signal_connect(ui.bypass, "toggled", G_CALLBACK(update_params), NULL);

    GtkWidget* copy = gtk_button_new_with_label("Copy to clipboard");
    g_signal_connect(copy, "clicked", G_CALLBACK(on_copy), NULL);

    GtkWidget* box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(box), play, false, false, 0);
    gtk_box_pack_start(GTK_BOX(box), ui.stop, false, false, 0);
    gtk_box_pack_start(GTK_BOX(box), loop, false, false, 0);
    gtk_box_pack_start(GTK_BOX(box), ui.bypass, false, false, 0);
    gtk_box_pack_end(GTK_BOX(box), copy, false, false, 0);
    return box;
}

int main(int argc, char** argv) {
    if (!gtk_init_check(&argc, &argv)) {
        fprintf(stderr, "could not open a window, is there a display available?\n");
        return 1;
    }

    reverb_params_t params = read_game_params();

    ui.window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(ui.window), "Reverb preview");
    gtk_window_set_default_size(GTK_WINDOW(ui.window), 560, 600);
    gtk_container_set_border_width(GTK_CONTAINER(ui.window), 12);
    g_signal_connect(ui.window, "destroy", G_CALLBACK(gtk_main_quit), NULL);

    ui.status = gtk_label_new("Select a sound and press play");
    gtk_label_set_xalign(GTK_LABEL(ui.status), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(ui.status), PANGO_ELLIPSIZE_END);

    GtkWidget* layout = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_box_pack_start(GTK_BOX(layout), build_sound_list(), true, true, 0);
    gtk_box_pack_start(GTK_BOX(layout), build_sliders(&params), false, false, 0);
    gtk_box_pack_start(GTK_BOX(layout), build_buttons(), false, false, 0);
    gtk_box_pack_start(GTK_BOX(layout), ui.status, false, false, 0);
    gtk_container_add(GTK_CONTAINER(ui.window), layout);

    params = get_params();
    const char* error = player_init(&params);

    if (error) {
        fprintf(stderr, "could not open audio output: %s\n", error);
        return 1;
    }

    for (int i = 0; i < SLIDER_COUNT; i += 1) {
        g_signal_connect(ui.scales[i], "value-changed", G_CALLBACK(update_params), NULL);
    }

    g_timeout_add(100, on_tick, NULL);
    gtk_widget_show_all(ui.window);
    gtk_main();

    player_destroy();
    return 0;
}
