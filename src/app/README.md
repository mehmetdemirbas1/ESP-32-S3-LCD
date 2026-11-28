# src/app

Uygulama katmanı (CMake hedefi `application`). Donanımdan **tamamen bağımsızdır**:

- ESP-IDF, FreeRTOS, SDL veya `hw/` başlığı include edilmez (CMake bağımlılığı yok, derlenmez).
- Donanıma ve işletim sistemine yalnızca `board_t` ve `port/*.h` arayüzleri üzerinden ulaşılır.
- Aynı kod kartta ve PC simülatöründe değişmeden çalışır.

| | |
|---|---|
| `app.c`, `app_config.h` | task'lar (ui, monitor), ayarlar (ekran, CAN kaynağı, araç tablosu, yığınlar) |
| `display_layers.c` | iki ekran katmanının kurulumu (`doc/display_layers.md`) |
| `ui/` | gösterge ekranı |
| `bringup/` | test deseni, katman demosu, LVGL demosu |
| `can_rx.c`, `vehicles/` | CAN alımı ve araç tabloları (`doc/can.md`) |
| `assets/` | arka plan görseli ve yerleşimi (üretilmiş), demo CAN logu |
