/*
 * キーを押したときにディープスリープから起きられるように、スリープに入る直前にキー読み取りのピンを設定し直す
 *
 * CLine46 の基板では、キーを押していなくても、D7 をオンにすると D6 と割り込みピン（D1）がオンになる。
 * ZMK のキー読み取り（charlieplex）は、キーが全部離されると D2〜D7 を全部オンにして、D1 がオンになるのを待つ。
 * ところがこの基板では次の2つが起きて、キーを押してもスリープから起きられない。
 * - RC(5,4)（D7 → D6）が、キーを押していないのにいつも押下状態として検出されるので、キーが全部離された状態にならない。
 *   そのため、D1 で待つ準備がされないままスリープに入る
 * - 仮に D2〜D7 を全部オンにしても、D1 が最初からオンなので、キーを押しても変化が起きない
 * そこでスリープに入る直前に、D7 だけオフにして D2〜D6 をオンにし、D1 がオンになったら起きるようにする。
 * D7 から電気を流すキー（左手: R・D・X・Xの下のキー、右手: P・L・,・Nの下のキー）では起きられない。
 */

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/gpio.h>

#include <zmk/event_manager.h>
#include <zmk/events/activity_state_changed.h>

#define KSCAN_NODE DT_NODELABEL(kscan0)

#if DT_NODE_HAS_STATUS(KSCAN_NODE, okay) && DT_NODE_HAS_PROP(KSCAN_NODE, interrupt_gpios)

// kscan0 の gpios の何番目が D7 か（0 から数える）
#define D7_LINE_INDEX 5

static const struct gpio_dt_spec lines[] = {
    DT_FOREACH_PROP_ELEM_SEP(KSCAN_NODE, gpios, GPIO_DT_SPEC_GET_BY_IDX, (, ))};

static const struct gpio_dt_spec interrupt_pin = GPIO_DT_SPEC_GET(KSCAN_NODE, interrupt_gpios);

BUILD_ASSERT(ARRAY_SIZE(lines) > D7_LINE_INDEX, "kscan0 の gpios に D7 がない");

// D7 以外のピンをオンにして、D1 がオンになったらスリープから起きるようにする
static void prepare_pins_for_wakeup(void) {
    for (int i = 0; i < ARRAY_SIZE(lines); i++) {
        if (i == D7_LINE_INDEX) {
            gpio_pin_configure_dt(&lines[i], GPIO_INPUT | GPIO_PULL_DOWN);
        } else {
            gpio_pin_configure_dt(&lines[i], GPIO_OUTPUT_ACTIVE);
        }
    }

    gpio_pin_configure_dt(&interrupt_pin, GPIO_INPUT);
    gpio_pin_interrupt_configure_dt(&interrupt_pin, GPIO_INT_LEVEL_ACTIVE);
}

// スリープに入るときに、ピンを設定し直す
// ZMK はこのイベントを出したあと、同じ処理の中で電源を切るので、キー読み取りの処理に設定を上書きされずにスリープに入る
static int sleep_wakeup_listener(const zmk_event_t *eh) {
    const struct zmk_activity_state_changed *ev = as_zmk_activity_state_changed(eh);
    if (ev != NULL && ev->state == ZMK_ACTIVITY_SLEEP) {
        prepare_pins_for_wakeup();
    }
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(cline46_sleep_wakeup, sleep_wakeup_listener);
ZMK_SUBSCRIPTION(cline46_sleep_wakeup, zmk_activity_state_changed);

#endif
