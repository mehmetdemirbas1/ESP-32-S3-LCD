# src/port

Porting katmanı: `app` / `lib` ile `hw` arasındaki köprü.

| Klasör | İçerik |
|---|---|
| `api/` | Katmanlar arası arayüzler (`port/board.h`, `port/hal_*.h`, `port/osal.h`, `port/panel_desc.h`, `port/status.h`) ve küçük ortak yardımcılar (assert, CAN bit zamanlaması). Yalnızca standart C |
| `common/` | Ortak FreeRTOS osal (`osal_freertos.c`): ESP-IDF FreeRTOS ve FreeRTOS-Kernel POSIX portu |
| `esp32s3_n16r8/` | Kart: `app_main` (ortak `src/main.c`yi çağırır), `board_t`, **pinlerin atandığı tek yer** (`board_pins.h`), ayarlar (`board_config.h`), zaman, `sdkconfig.defaults`, bölüm tablosu. Projenin tek ESP-IDF bileşeni; geri kalan kütüphaneleri o derler |
| `pc_sim/` | PC simülatörü: `main`, `board_t`, `FreeRTOSConfig.h`, zaman, host yapıştırıcısı |

Giriş sırası her portta aynı: `board_init()` → `osal_init()` → `app_init()` → `osal_start()`.
