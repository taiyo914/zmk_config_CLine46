# ディープスリープを使うときだけ、キーでスリープから起きるための対策を組み込む
target_sources_ifdef(CONFIG_ZMK_SLEEP app PRIVATE src/sleep_wakeup.c)

# 計測用: snippets/cpu-usage-log を付けてビルドしたときだけ、CPU の使用率をログに出す処理を組み込む
target_sources_ifdef(CONFIG_THREAD_RUNTIME_STATS app PRIVATE src/cpu_usage_log.c)
