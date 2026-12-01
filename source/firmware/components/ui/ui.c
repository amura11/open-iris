#include "ui.h"
#include "display.h"
#include "lvgl.h"

// Brand palette, dark mode (see brand/brand-guide.md).
#define COLOR_BACKGROUND      lv_color_hex(0x1a1520)
#define COLOR_SURFACE         lv_color_hex(0x231b2e)
#define COLOR_BORDER          lv_color_hex(0x3a2f4d)
#define COLOR_PRIMARY         lv_color_hex(0xa07ee0)
#define COLOR_SECONDARY       lv_color_hex(0xc4a8f0)
#define COLOR_ACCENT          lv_color_hex(0xe8c14a)
#define COLOR_TEXT_PRIMARY    lv_color_hex(0xede8ff)
#define COLOR_TEXT_SECONDARY  lv_color_hex(0x7060a0)
#define COLOR_ON_PRIMARY      lv_color_hex(0x1a1520)

#define UI_LOCK_TIMEOUT_MS    1000
#define HEADER_HEIGHT         44
#define ROW_HEIGHT            44
#define EDGE_PADDING          10

static lv_obj_t *header_title       = NULL;
static lv_obj_t *header_activity    = NULL;
static lv_obj_t *emitter_dot        = NULL;
static lv_obj_t *button_list        = NULL;
static const iris_state_t *shown_state = NULL;
static uint16_t shown_selected_index = 0;

static lv_style_t row_style;
static lv_style_t row_selected_style;

static void init_styles(void)
{
    lv_style_init(&row_style);
    lv_style_set_bg_color(&row_style, COLOR_SURFACE);
    lv_style_set_bg_opa(&row_style, LV_OPA_COVER);
    lv_style_set_border_color(&row_style, COLOR_BORDER);
    lv_style_set_border_width(&row_style, 1);
    lv_style_set_radius(&row_style, 8);
    lv_style_set_text_color(&row_style, COLOR_TEXT_PRIMARY);
    lv_style_set_text_font(&row_style, &lv_font_montserrat_20);
    lv_style_set_pad_hor(&row_style, 12);
    lv_style_set_pad_ver(&row_style, 0);

    lv_style_init(&row_selected_style);
    lv_style_set_bg_color(&row_selected_style, COLOR_PRIMARY);
    lv_style_set_border_color(&row_selected_style, COLOR_SECONDARY);
    lv_style_set_text_color(&row_selected_style, COLOR_ON_PRIMARY);
}

static void reset_screen(void)
{
    lv_obj_t *screen = lv_screen_active();
    lv_obj_clean(screen);
    lv_obj_set_style_bg_color(screen, COLOR_BACKGROUND, 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);

    header_title    = NULL;
    header_activity = NULL;
    emitter_dot     = NULL;
    button_list     = NULL;
    shown_state     = NULL;
}

static lv_obj_t *create_wordmark(lv_obj_t *parent)
{
    lv_obj_t *wordmark = lv_obj_create(parent);
    lv_obj_remove_style_all(wordmark);
    lv_obj_set_size(wordmark, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(wordmark, LV_FLEX_FLOW_ROW);

    struct { const char *text; lv_color_t color; } segments[] = {
        { "Open", COLOR_TEXT_PRIMARY },
        { "IR",   COLOR_PRIMARY },
        { "is",   COLOR_SECONDARY },
    };

    for (size_t segment_index = 0; segment_index < sizeof(segments) / sizeof(segments[0]); segment_index++) {
        lv_obj_t *label = lv_label_create(wordmark);
        lv_label_set_text(label, segments[segment_index].text);
        lv_obj_set_style_text_font(label, &lv_font_unscii_16, 0);
        lv_obj_set_style_text_color(label, segments[segment_index].color, 0);
    }

    return wordmark;
}

void ui_init(void)
{
    if (!display_lock(UI_LOCK_TIMEOUT_MS)) {
        return;
    }

    init_styles();
    reset_screen();
    display_unlock();
}

void ui_show_message(const char *title, const char *detail)
{
    if (!display_lock(UI_LOCK_TIMEOUT_MS)) {
        return;
    }

    reset_screen();

    lv_obj_t *container = lv_obj_create(lv_screen_active());
    lv_obj_remove_style_all(container);
    lv_obj_set_size(container, lv_pct(100), lv_pct(100));
    lv_obj_set_style_pad_all(container, EDGE_PADDING * 2, 0);
    lv_obj_set_flex_flow(container, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(container, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(container, 8, 0);

    create_wordmark(container);

    lv_obj_t *tagline = lv_label_create(container);
    lv_label_set_text(tagline, "OPEN SOURCE UNIVERSAL REMOTE");
    lv_obj_set_style_text_font(tagline, &lv_font_unscii_8, 0);
    lv_obj_set_style_text_color(tagline, COLOR_TEXT_SECONDARY, 0);
    lv_obj_set_style_pad_bottom(tagline, 24, 0);

    lv_obj_t *title_label = lv_label_create(container);
    lv_label_set_text(title_label, title);
    lv_obj_set_style_text_font(title_label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(title_label, COLOR_TEXT_PRIMARY, 0);

    if (detail) {
        lv_obj_t *detail_label = lv_label_create(container);
        lv_label_set_text(detail_label, detail);
        lv_label_set_long_mode(detail_label, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(detail_label, lv_pct(100));
        lv_obj_set_style_text_align(detail_label, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_font(detail_label, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(detail_label, COLOR_TEXT_SECONDARY, 0);
    }

    display_unlock();
}

static void build_state_screen(const iris_state_t *state)
{
    reset_screen();
    lv_obj_t *screen = lv_screen_active();

    lv_obj_t *header = lv_obj_create(screen);
    lv_obj_remove_style_all(header);
    lv_obj_set_size(header, lv_pct(100), HEADER_HEIGHT);
    lv_obj_set_style_bg_color(header, COLOR_SURFACE, 0);
    lv_obj_set_style_bg_opa(header, LV_OPA_COVER, 0);
    lv_obj_set_style_border_side(header, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_color(header, COLOR_BORDER, 0);
    lv_obj_set_style_border_width(header, 1, 0);
    lv_obj_set_style_pad_hor(header, EDGE_PADDING, 0);

    header_title = lv_label_create(header);
    lv_label_set_long_mode(header_title, LV_LABEL_LONG_DOT);
    lv_obj_set_width(header_title, lv_pct(85));
    lv_obj_set_style_text_font(header_title, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(header_title, COLOR_TEXT_PRIMARY, 0);
    lv_obj_align(header_title, LV_ALIGN_LEFT_MID, 0, -6);
    lv_label_set_text(header_title, state->name);

    header_activity = lv_label_create(header);
    lv_label_set_long_mode(header_activity, LV_LABEL_LONG_DOT);
    lv_obj_set_width(header_activity, lv_pct(85));
    lv_obj_set_style_text_font(header_activity, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(header_activity, COLOR_ACCENT, 0);
    lv_obj_align(header_activity, LV_ALIGN_BOTTOM_LEFT, 0, -2);
    lv_label_set_text(header_activity, "");

    emitter_dot = lv_obj_create(header);
    lv_obj_remove_style_all(emitter_dot);
    lv_obj_set_size(emitter_dot, 10, 10);
    lv_obj_set_style_radius(emitter_dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(emitter_dot, COLOR_ACCENT, 0);
    lv_obj_set_style_bg_opa(emitter_dot, LV_OPA_COVER, 0);
    lv_obj_align(emitter_dot, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_add_flag(emitter_dot, LV_OBJ_FLAG_HIDDEN);

    button_list = lv_obj_create(screen);
    lv_obj_remove_style_all(button_list);
    lv_obj_set_size(button_list, lv_pct(100), lv_display_get_vertical_resolution(NULL) - HEADER_HEIGHT);
    lv_obj_align(button_list, LV_ALIGN_TOP_LEFT, 0, HEADER_HEIGHT);
    lv_obj_set_flex_flow(button_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(button_list, EDGE_PADDING, 0);
    lv_obj_set_style_pad_row(button_list, 6, 0);
    lv_obj_set_scroll_dir(button_list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(button_list, LV_SCROLLBAR_MODE_OFF);

    if (state->screen_button_count == 0) {
        lv_obj_t *empty_label = lv_label_create(button_list);
        lv_label_set_text(empty_label, "No screen buttons");
        lv_obj_set_style_text_font(empty_label, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(empty_label, COLOR_TEXT_SECONDARY, 0);
    }

    for (uint16_t button_index = 0; button_index < state->screen_button_count; button_index++) {
        const iris_screen_button_t *screen_button = &state->screen_buttons[button_index];

        lv_obj_t *row = lv_obj_create(button_list);
        lv_obj_remove_style_all(row);
        lv_obj_add_style(row, &row_style, 0);
        lv_obj_set_size(row, lv_pct(100), ROW_HEIGHT);
        lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t *label = lv_label_create(row);
        lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
        lv_obj_set_width(label, lv_pct(100));
        lv_label_set_text(label, screen_button->label);
        lv_obj_align(label, LV_ALIGN_LEFT_MID, 0, 0);

        // Unassigned buttons stay visible (the layout is the user's) but read as inert.
        if (screen_button->assignment_type == IRIS_ASSIGN_UNASSIGNED) {
            lv_obj_set_style_text_opa(label, LV_OPA_50, 0);
        }
    }

    shown_state = state;
}

static void apply_selection(uint16_t selected_index)
{
    if (!button_list || !shown_state || shown_state->screen_button_count == 0) {
        return;
    }

    if (shown_selected_index < shown_state->screen_button_count) {
        lv_obj_remove_style(lv_obj_get_child(button_list, shown_selected_index), &row_selected_style, 0);
    }

    if (selected_index < shown_state->screen_button_count) {
        lv_obj_t *selected_row = lv_obj_get_child(button_list, selected_index);
        lv_obj_add_style(selected_row, &row_selected_style, 0);
        lv_obj_scroll_to_view(selected_row, LV_ANIM_ON);
    }

    shown_selected_index = selected_index;
}

void ui_show_state(const iris_state_t *state, uint16_t selected_index, const iris_state_t *active_state)
{
    if (!state || !display_lock(UI_LOCK_TIMEOUT_MS)) {
        return;
    }

    if (state != shown_state) {
        build_state_screen(state);
        shown_selected_index = 0xFFFF;
    }

    if (active_state && active_state != state) {
        lv_label_set_text_fmt(header_activity, LV_SYMBOL_PLAY " %s", active_state->name);
        lv_obj_align(header_title, LV_ALIGN_LEFT_MID, 0, -6);
    } else {
        lv_label_set_text(header_activity, "");
        lv_obj_align(header_title, LV_ALIGN_LEFT_MID, 0, 0);
    }

    apply_selection(selected_index);
    display_unlock();
}

void ui_set_transmitting(bool transmitting)
{
    if (!display_lock(UI_LOCK_TIMEOUT_MS)) {
        return;
    }

    if (emitter_dot) {
        if (transmitting) {
            lv_obj_remove_flag(emitter_dot, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(emitter_dot, LV_OBJ_FLAG_HIDDEN);
        }
    }

    display_unlock();
}
