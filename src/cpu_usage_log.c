/*
 * 計測用: CPU が動いていた時間の割合を、10秒ごとに USB のログに出す
 *
 * キーの読み取りがどれくらい CPU を使っているかを調べるためのもの。
 * snippets/cpu-usage-log を付けてビルドしたときだけ組み込まれる。
 */

#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/timing/timing.h>

LOG_MODULE_REGISTER(cpu_usage_log, LOG_LEVEL_INF);

#define REPORT_INTERVAL K_SECONDS(10)

struct usage_snapshot {
    int64_t uptime_ms;
    // 待機中（idle スレッド）以外の処理で CPU が動いていた時間
    uint64_t busy_cycles;
    // キーの読み取りなどを実行するスレッド（system work queue）が CPU を使っていた時間
    uint64_t work_queue_cycles;
};

static struct usage_snapshot previous;

static void report_cpu_usage(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(report_work, report_cpu_usage);

// 今の時刻と、ここまでに CPU を使った時間を記録する
static struct usage_snapshot take_snapshot(void) {
    k_thread_runtime_stats_t all;
    k_thread_runtime_stats_t work_queue;

    k_thread_runtime_stats_all_get(&all);
    k_thread_runtime_stats_get(&k_sys_work_q.thread, &work_queue);

    return (struct usage_snapshot){
        .uptime_ms = k_uptime_get(),
        .busy_cycles = all.total_cycles,
        .work_queue_cycles = work_queue.execution_cycles,
    };
}

// elapsed_ms のうち cycles の分だけ CPU が動いていた割合を、0.01% 単位で返す
static uint32_t to_hundredths_of_percent(uint64_t cycles, int64_t elapsed_ms) {
    uint64_t elapsed_cycles = timing_freq_get() * elapsed_ms / 1000;
    return (uint32_t)(cycles * 10000 / elapsed_cycles);
}

// 前回からの CPU の使用率をログに出して、次の回を予約する
static void report_cpu_usage(struct k_work *work) {
    struct usage_snapshot now = take_snapshot();
    int64_t elapsed_ms = now.uptime_ms - previous.uptime_ms;
    uint32_t busy = to_hundredths_of_percent(now.busy_cycles - previous.busy_cycles, elapsed_ms);
    uint32_t work_queue = to_hundredths_of_percent(
        now.work_queue_cycles - previous.work_queue_cycles, elapsed_ms);

    LOG_INF("CPU busy: %u.%02u%% (system work queue: %u.%02u%%)", busy / 100, busy % 100,
            work_queue / 100, work_queue % 100);

    previous = now;
    k_work_schedule(&report_work, REPORT_INTERVAL);
}

// 起動したら記録を始める
static int start_cpu_usage_log(void) {
    previous = take_snapshot();
    k_work_schedule(&report_work, REPORT_INTERVAL);
    return 0;
}

SYS_INIT(start_cpu_usage_log, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
