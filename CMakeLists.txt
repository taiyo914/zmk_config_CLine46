# ディープスリープを使うときだけ、キーでスリープから起きるための対策を組み込む
target_sources_ifdef(CONFIG_ZMK_SLEEP app PRIVATE src/sleep_wakeup.c)

# D を文字として入力したあとも、押し続ければ削除レイヤーに入れるようにする。キーマップを処理する右手側にだけ組み込む
if ((NOT CONFIG_ZMK_SPLIT) OR CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
  target_sources(app PRIVATE src/behavior_letter_then_layer.c)
endif()

# 計測用: snippets/cpu-usage-log を付けてビルドしたときだけ、CPU の使用率をログに出す処理を組み込む
target_sources_ifdef(CONFIG_THREAD_RUNTIME_STATS app PRIVATE src/cpu_usage_log.c)
