# ESP32-S3 LCD Gösterge Ekranı

CAN bus araç gösterge ekranının STM32F767 sürümünden ESP32-S3-WROOM-1 **N16R8** (16 MB Flash, 8 MB octal PSRAM) üzerine taşınması. Panel: HT0700EI02A, 7" 1024 x 600, RGB565 bağlantı (`doc/pinout.md`).

Aynı uygulama iki yerde çalışır:

- **Kart:** ESP-IDF v6.1.1 (FreeRTOS SMP), LCD_CAM RGB arayüzü, TWAI (CAN).
- **PC simülatörü:** FreeRTOS-Kernel POSIX portu + SDL3 penceresi; panel ve kart olmadan UI geliştirme ve birim testleri.

![Simülatörde gösterge ekranı](doc/img/cluster_sim.png)

## Klasör yapısı

```
doc/              belgeler (Türkçe): donanım, pinout, kablolama, katmanlar, RTOS, CAN, LVGL, simülatör
src/
  app/            uygulama: donanımdan tamamen bağımsız (ekranlar, CAN alımı, araç tabloları)
  lib/
    core/         donanımdan bağımsız modüller: log, gfx, ui_core (LVGL köprüsü), CAN çözücü, vehicle_data
    lvgl_conf/    LVGL'in proje yapılandırması (lv_conf.h) ve derlemesi
    FreeRTOS-Kernel/ lvgl/ SDL/ Unity/    git submodule'leri
  hw/
    common/       yazılım katman birleştirici (soft_display): kart ve simülatör ortak
    panels/       panel tanımları (HT0700EI02A zamanlaması)
    esp32s3/      ESP32-S3 sürücüleri: RGB panel, TWAI, konsol
    sim/          simüle donanım: SDL ekranı, stdout, CAN log replay
    vendor/       satıcı dosyaları (ESP-IDF sistemde: ~/esp/esp-idf)
  port/
    api/          katmanlar arası arayüzler: board, hal_*, osal, panel_desc, status
    common/       ortak FreeRTOS osal
    esp32s3_n16r8/  kart: pinler, ayarlar, app_main, sdkconfig, bölüm tablosu
    pc_sim/       simülatör: board, FreeRTOSConfig.h, host yapıştırıcısı
  main.c          ortak giriş: board_init → osal_init → app_init → osal_start
test/             birim testleri (Unity + CTest, PC'de)
tools/            görsel → C, font üretimi, gösterge arka planı, CAN kayıt / dönüştürme
cmake/            ortak CMake ayarları (cmake/project.cmake)
ide/vscode/       VS Code çalışma alanı (görevler, hata ayıklama)
```

Katman kuralı: `app → lib → port/api ← hw ← port/<kart>`. `src/app` ve `src/lib` ESP-IDF, FreeRTOS veya SDL başlığı göremez (CMake buna izin vermez); donanıma yalnızca `board_t` ve `port/*.h` arayüzleri üzerinden ulaşılır. Pinler yalnızca `src/port/esp32s3_n16r8/board_pins.h` içinde atanır. Ayrıntı: `doc/coding_standard.md`.

## Kurulum

```
git submodule update --init --recursive
```

ESP-IDF v6.1.1 `~/esp/esp-idf` altında kurulu. Her terminalde bir kez:

```
. ~/esp/esp-idf/export.sh      # bash/zsh
source ~/esp/esp-idf/export.fish  # fish
```

## Derleme

PC simülatörü ve testler:

```
cmake --preset sim-debug
cmake --build --preset sim-debug
ctest --preset sim-debug
build/sim-debug/src/port/pc_sim/esp32s3_lcd_sim
```

ESP32-S3:

```
idf.py --preset esp32s3-debug build
idf.py --preset esp32s3-debug -p /dev/ttyACM0 flash monitor
idf.py --preset esp32s3-release build          # -O2, NDEBUG
```

Doğrudan `cmake --preset esp32s3-debug && cmake --build --preset esp32s3-debug` de çalışır (preset `LC_ALL=C.UTF-8` verir: Türkçe yerel ayarda Xtensa assembler'ı yazmaç adlarını tanımaz).

Gösterilen ekran derlemede seçilebilir: `-DAPP_SCREEN=0` test deseni, `1` katman demosu, `2` LVGL demosu, `3` gösterge (varsayılan, `src/app/app_config.h`).

VS Code: `ide/vscode/ESP32-S3-LCD.code-workspace` dosyasını açın. Görevler: `Sim: derle / testler / çalıştır`, `ESP32-S3: derle / yükle + monitör / menuconfig`. Hata ayıklama: "PC simulator (gdb)".

ESP-IDF eklentisi (v2.x) kurulumu `~/.espressif/tools/eim_idf.json` dosyasından ve `~/.espressif/tools/activate_idf_v6.1.1.sh` betiğinden okur (ikisi de depo dışında, bu makinede elle oluşturuldu; betik `LC_ALL=C.UTF-8` de verir). Durum çubuğundaki proje yapılandırması `CMakePresets.json`'daki `esp32s3-debug` / `esp32s3-release`'tir. Seri port için kullanıcı `uucp` grubunda olmalı; QEMU düğmesi için `libslirp` paketi gerekir.

GitHub: `origin` = https://github.com/mehmetdemirbas1/ESP-32-S3-LCD (git kimlik bilgisini `gh` verir).

## Durum

Simülatörde dört ekran da çalışıyor, 11 birim testi geçiyor. ESP32-S3 firmware'i derleniyor (debug ve release) ama **kartta henüz çalıştırılmadı**. Sıradaki adımlar `doc/todo.md`, açık konular `doc/open_issues.md`.
