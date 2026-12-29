#include "report_test.h"

#include <string.h>

// the ids used by the game's fonts start at 1, see font_type_t
#define REPORT_FONT         100

#define REPORT_WIDTH        320
#define REPORT_HEIGHT       240
#define MARGIN_X            16
#define MARGIN_Y            16
#define LINE_HEIGHT         11
#define FONT_ASCENT         8

#define VIEW_HEIGHT         (REPORT_HEIGHT - MARGIN_Y * 2)
#define TEXT_WIDTH          (REPORT_WIDTH - MARGIN_X * 2 - 8)

#define MAX_REPORT_LINES    1024

#define STICK_DEADZONE      8
// pixels per frame for each unit the joystick is tilted
#define SCROLL_SPEED        0.1f

#define SCROLL_BAR_X        (REPORT_WIDTH - MARGIN_X - 3)
#define SCROLL_BAR_WIDTH    3
#define MIN_SCROLL_BAR      8

struct report_line {
    const char* text;
    uint16_t length;
    uint16_t style;
};

static struct report_line report_lines[MAX_REPORT_LINES];
static int report_line_count;

static rdpq_font_t* report_font;

static color_t report_colors[] = {
    [TEST_REPORT_NORMAL] = {0xFF, 0xFF, 0xFF, 0xFF},
    [TEST_REPORT_PASS] = {0x60, 0xFF, 0x60, 0xFF},
    [TEST_REPORT_FAIL] = {0xFF, 0x70, 0x70, 0xFF},
};

static int report_columns() {
    // the font is monospace so any character works
    rdpq_font_gmetrics_t metrics;
    bool did_find = rdpq_font_get_glyph_metrics(report_font, 'A', &metrics);
    assertf(did_find && metrics.xadvance > 0.0f, "could not measure the report font");
    return TEXT_WIDTH / metrics.xadvance;
}

static void report_font_init() {
    if (report_font) {
        return;
    }

    report_font = rdpq_font_load_builtin(FONT_BUILTIN_DEBUG_MONO);

    for (int i = 0; i < sizeof(report_colors) / sizeof(*report_colors); i += 1) {
        rdpq_font_style(report_font, i, &(rdpq_fontstyle_t){
            .color = report_colors[i],
            .outline_color = {0, 0, 0, 0xFF},
        });
    }

    rdpq_text_register_font(REPORT_FONT, report_font);
}

static void report_add_line(const char* text, int length, test_report_style_t style) {
    if (report_line_count == MAX_REPORT_LINES) {
        return;
    }

    report_lines[report_line_count] = (struct report_line){text, length, style};
    report_line_count += 1;
}

void test_report_add(const char* text, test_report_style_t style) {
    report_font_init();
    int columns = report_columns();

    while (true) {
        int length = strcspn(text, "\n");

        while (length > columns) {
            // break on the last space that fits, or in the middle of the word
            // if there isn't one
            int wrap = columns;
            while (wrap > 0 && text[wrap] != ' ') {
                wrap -= 1;
            }

            // don't leave a line with nothing but the indent on it
            if (strspn(text, " ") >= wrap) {
                wrap = columns;
            }

            report_add_line(text, wrap, style);
            text += wrap;
            length -= wrap;

            while (length > 0 && *text == ' ') {
                text += 1;
                length -= 1;
            }
        }

        report_add_line(text, length, style);
        text += length;

        // a newline at the end of text doesn't start another line
        if (text[0] == '\0' || text[1] == '\0') {
            return;
        }

        text += 1;
    }
}

static void report_render_line(struct report_line* line, int y) {
    // rdpq_text_print() treats ^ and $ as escape codes and
    // those can show up in test messages, so build the line from a span
    rdpq_paragraph_builder_begin(&(rdpq_textparms_t){}, REPORT_FONT, NULL);
    rdpq_paragraph_builder_style(line->style);
    rdpq_paragraph_builder_span(line->text, line->length);
    rdpq_paragraph_t* paragraph = rdpq_paragraph_builder_end();
    rdpq_paragraph_render(paragraph, MARGIN_X, y + FONT_ASCENT);
    rdpq_paragraph_free(paragraph);
}

static void report_render(int scroll, int max_scroll) {
    rdpq_attach_clear(display_get(), NULL);
    rdpq_set_scissor(0, MARGIN_Y, REPORT_WIDTH, MARGIN_Y + VIEW_HEIGHT);

    for (int i = scroll / LINE_HEIGHT; i < report_line_count; i += 1) {
        int y = i * LINE_HEIGHT - scroll;

        if (y >= VIEW_HEIGHT) {
            break;
        }

        if (report_lines[i].length) {
            report_render_line(&report_lines[i], MARGIN_Y + y);
        }
    }

    if (max_scroll > 0) {
        int bar_height = VIEW_HEIGHT * VIEW_HEIGHT / (max_scroll + VIEW_HEIGHT);
        if (bar_height < MIN_SCROLL_BAR) {
            bar_height = MIN_SCROLL_BAR;
        }
        int bar_y = MARGIN_Y + (VIEW_HEIGHT - bar_height) * scroll / max_scroll;

        rdpq_set_mode_fill(RGBA32(0x80, 0x80, 0x80, 0xFF));
        rdpq_fill_rectangle(SCROLL_BAR_X, bar_y, SCROLL_BAR_X + SCROLL_BAR_WIDTH, bar_y + bar_height);
    }

    rdpq_detach_show();
}

void test_report_show() {
    report_font_init();
    display_init(RESOLUTION_320x240, DEPTH_16_BPP, 2, GAMMA_NONE, FILTERS_RESAMPLE);

    int max_scroll = report_line_count * LINE_HEIGHT - VIEW_HEIGHT;
    if (max_scroll < 0) {
        max_scroll = 0;
    }

    float scroll = 0.0f;

    while (true) {
        joypad_poll();
        int stick = joypad_get_inputs(JOYPAD_PORT_1).stick_y;

        if (stick > STICK_DEADZONE || stick < -STICK_DEADZONE) {
            scroll -= stick * SCROLL_SPEED;
        }

        if (scroll < 0.0f) {
            scroll = 0.0f;
        } else if (scroll > max_scroll) {
            scroll = max_scroll;
        }

        report_render(scroll, max_scroll);
    }
}
