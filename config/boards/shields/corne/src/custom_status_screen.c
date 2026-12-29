/*
 * Custom Corne central (left) OLED status screen, 128x32.
 *
 * Top row:    USB/Bluetooth output status          battery
 * Bottom row: active layer            GUI ALT CTL SFT
 *
 * Modifier labels invert while the matching hid modifier is active,
 * including home-row mods and the Hyper combo.
 */

#include <stdbool.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <lvgl.h>

#include <zmk/display.h>
#include <zmk/display/widgets/battery_status.h>
#include <zmk/display/widgets/layer_status.h>
#include <zmk/display/widgets/output_status.h>
#include <zmk/event_manager.h>
#include <zmk/events/keycode_state_changed.h>
#include <zmk/hid.h>
#include <dt-bindings/zmk/modifiers.h>

#define MOD_INDICATOR_COUNT 4

static const char *const mod_names[MOD_INDICATOR_COUNT] = {"GUI", "ALT", "CTL", "SFT"};
static const zmk_mod_flags_t mod_masks[MOD_INDICATOR_COUNT] = {
    MOD_LGUI | MOD_RGUI,
    MOD_LALT | MOD_RALT,
    MOD_LCTL | MOD_RCTL,
    MOD_LSFT | MOD_RSFT,
};

static lv_obj_t *mod_labels[MOD_INDICATOR_COUNT];

static struct zmk_widget_battery_status battery_widget;
static struct zmk_widget_output_status output_widget;
static struct zmk_widget_layer_status layer_widget;

static zmk_mod_flags_t current_modifiers(void) {
    struct zmk_hid_keyboard_report *report = zmk_hid_get_keyboard_report();
    return report != NULL ? report->body.modifiers : 0;
}

static void apply_mod_style(lv_obj_t *label, bool active) {
    if (active) {
        lv_obj_set_style_bg_opa(label, LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_set_style_bg_color(label, lv_color_white(), LV_PART_MAIN);
        lv_obj_set_style_text_color(label, lv_color_black(), LV_PART_MAIN);
    } else {
        lv_obj_set_style_bg_opa(label, LV_OPA_TRANSP, LV_PART_MAIN);
        lv_obj_set_style_text_color(label, lv_color_white(), LV_PART_MAIN);
    }
}

static void refresh_mod_indicators(void) {
    zmk_mod_flags_t mods = current_modifiers();

    for (int i = 0; i < MOD_INDICATOR_COUNT; i++) {
        if (mod_labels[i] == NULL) {
            continue;
        }
        apply_mod_style(mod_labels[i], (mods & mod_masks[i]) != 0);
    }
}

static void modifiers_work_cb(struct k_work *work) {
    ARG_UNUSED(work);
    refresh_mod_indicators();
}

K_WORK_DEFINE(modifiers_work, modifiers_work_cb);

static int modifiers_listener_cb(const zmk_event_t *eh) {
    ARG_UNUSED(eh);

    /* Read HID state on the display queue so hid_listener has already applied
     * the keycode event, including home-row hold modifiers. */
    if (zmk_display_is_initialized()) {
        k_work_submit_to_queue(zmk_display_work_q(), &modifiers_work);
    }

    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(corne_modifiers_status, modifiers_listener_cb);
ZMK_SUBSCRIPTION(corne_modifiers_status, zmk_keycode_state_changed);

lv_obj_t *zmk_display_status_screen(void) {
    lv_obj_t *screen = lv_obj_create(NULL);

    zmk_widget_output_status_init(&output_widget, screen);
    lv_obj_align(zmk_widget_output_status_obj(&output_widget), LV_ALIGN_TOP_LEFT, 0, 0);

    zmk_widget_battery_status_init(&battery_widget, screen);
    lv_obj_align(zmk_widget_battery_status_obj(&battery_widget), LV_ALIGN_TOP_RIGHT, 0, 0);

    zmk_widget_layer_status_init(&layer_widget, screen);
    lv_obj_set_style_text_font(zmk_widget_layer_status_obj(&layer_widget), &lv_font_montserrat_12,
                               LV_PART_MAIN);
    lv_obj_align(zmk_widget_layer_status_obj(&layer_widget), LV_ALIGN_BOTTOM_LEFT, 0, 0);

    /* Right-align GUI ALT CTL SFT on the bottom row. */
    for (int i = 0; i < MOD_INDICATOR_COUNT; i++) {
        lv_obj_t *label = lv_label_create(screen);
        lv_label_set_text(label, mod_names[i]);
        lv_obj_set_style_text_font(label, &lv_font_montserrat_12, LV_PART_MAIN);
        lv_obj_set_style_pad_hor(label, 1, LV_PART_MAIN);
        lv_obj_set_style_pad_ver(label, 0, LV_PART_MAIN);
        lv_obj_set_style_radius(label, 0, LV_PART_MAIN);
        lv_obj_align(label, LV_ALIGN_BOTTOM_RIGHT, -((MOD_INDICATOR_COUNT - 1 - i) * 24), 0);
        mod_labels[i] = label;
    }

    refresh_mod_indicators();
    return screen;
}
