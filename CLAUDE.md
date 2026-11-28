# ESP32-S3 LCD Gösterge Ekranı

CAN bus araç gösterge ekranının STM32F767 sürümünden (kaynak: `/mnt/data/Stm32_VSCode_1/Can_bus_LCD_Car_Screen`) ESP32-S3-WROOM-1 N16R8'e taşınması. Uygulama, LVGL ve katman birleştirici PC simülatöründe çalışıyor ve testli; ESP32-S3 firmware'i derleniyor ama kartta henüz çalıştırılmadı. Sıradaki iş kartta doğrulama (`doc/todo.md`).

## Donanım sabitleri

- **MCU:** ESP32-S3, 2 x LX7 240 MHz, dahili SRAM 512 KB, PSRAM 8 MB octal 80 MHz (GPIO35–37 dolu), Flash 16 MB QIO.
- **Panel:** HT0700EI02A, 7" IPS, 1024x600, RGB565 bağlı (panelin alt bitleri üst bitlerin kopyası), dokunmatik yok, başlatma dizisi yok. MODE/L/R/DITHB pull-up, U/D pull-down. Arka ışık: sabit akım sürücüsü, sürekli açık (GPIO yok).
- **Ekran yolu:** LCD_CAM, PSRAM'de tek RGB565 çerçeve tamponu, bounce buffer 10 satır, PCLK 21 MHz (~24.6 Hz). Katman/palet donanımı yok: `src/hw/common/soft_display.c` yazılımla birleştirir. Ayrıntı: `doc/display_layers.md`.
- **Pinler:** `doc/pinout.md` (kullanıcı bağladı, tek doğru kaynak). PCLK 38, HSYNC 1, VSYNC 2, DE 47, RES 39, DATA0–15 = 4–18, 21. CAN önerisi RX 41 / TX 42 (bağlanmadı). Kod: yalnızca `src/port/esp32s3_n16r8/board_pins.h`.
- **Araç:** Fiat Egea 1.3 Multijet 2022, CAN yalnızca dinleme (`doc/vehicle_fiat_egea.md`, `doc/can.md`).

## Yapı

```
src/app/                  uygulama (hedef "application"): app.c, app_config.h, ui/, bringup/, vehicles/, assets/
src/lib/core/             lib_core: log, gfx, ui_core (+fonts), can, vehicle
src/lib/lvgl_conf/        lvgl hedefi: lv_conf.h, lv_port_defs.h
src/lib/{FreeRTOS-Kernel,lvgl,SDL,Unity}   submodule (V11.3.3, v9.6.0, 3.4.20, v2.7.0)
src/port/api/             port_api: board.h, hal_*.h, osal.h, panel_desc.h, status.h
src/port/common/          osal_freertos.c (ESP-IDF + POSIX ortak)
src/port/esp32s3_n16r8/   tek ESP-IDF bileşeni: app_main, board, pins, config, sdkconfig.defaults/.release, partitions.csv
src/port/pc_sim/          simülatör: board, FreeRTOSConfig.h, sim_host.c
src/main.c                ortak giriş (ESP: app_main → main)
src/hw/common/            soft_display (katman birleştirici)
src/hw/panels/            ht0700ei02a.c
src/hw/esp32s3/           esp_rgb_panel, esp_twai_can, esp_console
src/hw/sim/               SDL ekranı, stdout, arka ışık, CAN log replay
test/                     Unity + CTest (yalnızca PC)
cmake/project.cmake       ortak kütüphaneler; iki derleme de bunu kullanır
ide/vscode/               çalışma alanı (görevler, gdb)
```

Katman kuralı: `application → lib_core → lvgl → port_api ← hw_* ← port/<kart>`. `src/app` ve `src/lib` ESP-IDF, FreeRTOS, SDL başlığı include etmez (CMake bağımlılığı yok). Uygulama donanıma yalnızca `board_t` üzerinden ulaşır.

## Derleme

```
cmake --preset sim-debug && cmake --build --preset sim-debug && ctest --preset sim-debug
. ~/esp/esp-idf/export.sh
idf.py --preset esp32s3-debug build          # veya cmake --preset esp32s3-debug + cmake --build
idf.py --preset esp32s3-debug -p /dev/ttyACM0 flash monitor
```

- Bir değişiklikten sonra üçü de geçmeli: `esp32s3-debug` derlemesi, `sim-debug` derlemesi, `ctest --preset sim-debug`.
- ESP-IDF v6.1.1 `~/esp/esp-idf`. ESP derlemesi kendi kodumuzda `-Werror` uygular.
- Türkçe yerel ayar: doğrudan cmake/ninja ile ESP derlemesi `LC_ALL=C.UTF-8` ister (preset veriyor; yoksa Xtensa assembler "unknown opcode rsr.INTENABLE" verir).
- IDF'in preset desteği `inherits` ve `${sourceDir}` tanımıyor: preset'ler düz, `binaryDir` göreli.
- `app` hedef adı ESP-IDF'e ait; uygulama hedefi `application`.
- Simülatör: `build/sim-debug/src/port/pc_sim/esp32s3_lcd_sim`; `SDL_VIDEODRIVER=dummy SIM_EXIT_AFTER_MS=5000 SIM_SCREENSHOT=x.bmp` ile penceresiz. Ekran seçimi `-DAPP_SCREEN=0..3`.

## Çalışma kuralları

- **Commit atma.** Commit'leri kullanıcı atar (Türkçe Conventional Commits, `ide/vscode` içindeki talimatlar).
- Dış kütüphaneler `src/lib/` altına git submodule, etikete sabitlenmiş; içlerinde değişiklik yok.
- C11. Kod ve kod içi yorumlar İngilizce, belgeler Türkçe (`doc/`). Kurallar: `doc/coding_standard.md`.
- Çalışma zamanında `malloc` yok; RTOS nesneleri başlangıçta bir kez. PSRAM tamponları `board_init()`'te bir kez.
- RAM katmanına CPU ile yazan kod değişen alanı bildirir (`gfx_*`/`ui_core` kendisi yapar; doğrudan yazan `gfx_damage()`).
- LVGL: `lv_*` yalnızca `ui` task'ından. Siyah = şeffaf (8-bit UI paleti, `doc/lvgl.md`).
- Simülatörde host kütüphanesi çağrıları yalnızca `src/hw/sim` içinde ve `sim_host_lock()` arasında (FreeRTOS POSIX portu, `doc/rtos.md`).
- CAN hattına asla yazılmaz: `BOARD_CAN_TX_ENABLE 0`, uygulama yalnızca `CAN_MODE_LISTEN_ONLY`, araçta sonlandırma direnci eklenmez.
- `doc/todo.md` yalnızca yapılacaklar listesidir; açık konular `doc/open_issues.md`.
