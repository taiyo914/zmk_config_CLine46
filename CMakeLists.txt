# ディープスリープを使うときだけ、キーでスリープから起きるための対策を組み込む
target_sources_ifdef(CONFIG_ZMK_SLEEP app PRIVATE src/sleep_wakeup.c)
