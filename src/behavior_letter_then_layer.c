/*
 * 押すとすぐに文字を入力し、そのまま押し続けるとレイヤーに入るキー
 *
 * keymap の letter_layer（D を長押しで削除レイヤー）は、文章を打っている途中に D を押すと、その場で文字に決める。
 * 一度文字に決めると、D を離して押し直すまで削除レイヤーに入れず、D を押したまま J を打っても jjjj と入力され続ける。
 * そこで、文字に決めたあとも D を hold-ms の間押し続けていたら、レイヤーに入れるようにする。
 *
 * 1つの設定は、1つのキーにだけ割り当てる（押している間の状態を1つしか覚えられないため）
 */

#define DT_DRV_COMPAT zmk_behavior_letter_then_layer

#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <drivers/behavior.h>

#include <zmk/behavior.h>
#include <zmk/event_manager.h>
#include <zmk/events/keycode_state_changed.h>
#include <zmk/keymap.h>

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)

struct letter_then_layer_config {
    zmk_keymap_layer_id_t layer;
    int32_t hold_ms;
    int32_t repeat_ms;
};

struct letter_then_layer_data {
    const struct letter_then_layer_config *config;
    struct k_work_delayable enter_layer_work;
    uint32_t letter;
    int64_t pressed_at;
    bool letter_is_down;
    bool layer_is_on;
};

static void release_letter(struct letter_then_layer_data *data, int64_t timestamp) {
    if (data->letter_is_down) {
        data->letter_is_down = false;
        raise_zmk_keycode_state_changed_from_encoded(data->letter, false, timestamp);
    }
}

// 押し続けたままの文字を先に離すのは、PC のキーリピートで dddd と入力されないようにするため
static void enter_layer(struct k_work *work) {
    struct k_work_delayable *delayable = k_work_delayable_from_work(work);
    struct letter_then_layer_data *data =
        CONTAINER_OF(delayable, struct letter_then_layer_data, enter_layer_work);

    // キーを離すのと同時にここが呼ばれたときは、もう離しているのでレイヤーに入らない
    if (!data->letter_is_down) {
        return;
    }
    release_letter(data, k_uptime_get());
    data->layer_is_on = true;
    zmk_keymap_layer_activate(data->config->layer);
}

static int on_pressed(struct zmk_behavior_binding *binding,
                      struct zmk_behavior_binding_event event) {
    const struct device *dev = zmk_behavior_get_binding(binding->behavior_dev);
    const struct letter_then_layer_config *config = dev->config;
    struct letter_then_layer_data *data = dev->data;

    // 続けて2回押したときは、文字を連続で入力したいとみなしてレイヤーに入らない
    bool is_repeat = event.timestamp - data->pressed_at < config->repeat_ms;

    data->letter = binding->param1;
    data->pressed_at = event.timestamp;
    data->letter_is_down = true;
    raise_zmk_keycode_state_changed_from_encoded(data->letter, true, event.timestamp);

    if (!is_repeat) {
        int64_t remaining_ms = event.timestamp + config->hold_ms - k_uptime_get();
        k_work_schedule(&data->enter_layer_work, K_MSEC(MAX(remaining_ms, 0)));
    }
    return ZMK_BEHAVIOR_OPAQUE;
}

static int on_released(struct zmk_behavior_binding *binding,
                       struct zmk_behavior_binding_event event) {
    const struct device *dev = zmk_behavior_get_binding(binding->behavior_dev);
    struct letter_then_layer_data *data = dev->data;

    k_work_cancel_delayable(&data->enter_layer_work);
    release_letter(data, event.timestamp);
    if (data->layer_is_on) {
        data->layer_is_on = false;
        zmk_keymap_layer_deactivate(data->config->layer);
    }
    return ZMK_BEHAVIOR_OPAQUE;
}

static int init(const struct device *dev) {
    struct letter_then_layer_data *data = dev->data;
    data->config = dev->config;
    // 起動して最初に押したときに、続けて2回押したとみなさないようにする
    data->pressed_at = INT32_MIN;
    k_work_init_delayable(&data->enter_layer_work, enter_layer);
    return 0;
}

static const struct behavior_driver_api letter_then_layer_api = {
    .binding_pressed = on_pressed,
    .binding_released = on_released,
};

#define LETTER_THEN_LAYER_INST(n)                                                                  \
    static const struct letter_then_layer_config config_##n = {                                    \
        .layer = DT_INST_PROP(n, layer),                                                           \
        .hold_ms = DT_INST_PROP(n, hold_ms),                                                       \
        .repeat_ms = DT_INST_PROP(n, repeat_ms),                                                   \
    };                                                                                             \
    static struct letter_then_layer_data data_##n;                                                 \
    BEHAVIOR_DT_INST_DEFINE(n, init, NULL, &data_##n, &config_##n, POST_KERNEL,                    \
                            CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &letter_then_layer_api);

DT_INST_FOREACH_STATUS_OKAY(LETTER_THEN_LAYER_INST)

#endif
