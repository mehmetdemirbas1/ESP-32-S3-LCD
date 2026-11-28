# Yapılacaklar (ESP32-S3)

Yalnızca yapılacaklar listesi: biten madde işaretlenir. Açıklamalar ilgili belgede, açık konular `doc/open_issues.md` içinde. STM32 sürümünün faz listesi: `doc/stm32_todo.md`.

## Altyapı

- [x] Klasör yapısı: `doc`, `src/{app,hw,lib,port}`, `tools`, `cmake`, `ide/vscode`
- [x] Kütüphaneler submodule: FreeRTOS-Kernel V11.3.3, LVGL v9.6.0, SDL 3.4.20, Unity v2.7.0
- [x] ESP-IDF v6.1.1 kurulumu (`~/esp/esp-idf`)
- [x] Tek CMake ağacı: ESP-IDF derlemesi ve PC simülatörü aynı kütüphane hedeflerini kullanır (`cmake/project.cmake`)
- [x] Preset'ler: `esp32s3-debug`, `esp32s3-release`, `sim-debug`, `sim-release`
- [x] VS Code çalışma alanı: görevler, simülatör hata ayıklama, clangd
- [x] Kullanıcıyı `uucp` grubuna ekle (seri port erişimi), OpenOCD udev kuralı (`tools/setup_linux_host.sh`)

## STM32'den taşıma

- [x] `app`, `lib` (log, gfx, ui_core, CAN, vehicle_data), panel tanımı, araçlar, testler
- [x] `hal_display` için yazılım katman birleştirici (`soft_display`) + birim testleri
- [x] `gfx` / `ui_core` değişen alan bildirimi (damage → `layer_invalidate`)
- [x] Ortak FreeRTOS osal (ESP-IDF + POSIX)
- [x] Simülatör: FreeRTOS POSIX portu + SDL3 + aynı birleştirici; dört ekran simülatörde doğrulandı
- [x] ESP32-S3 portu: RGB565 panel (esp_lcd, bounce buffer), TWAI (listen-only), konsol, kart tanımı (`doc/pinout.md`)

## Kartta doğrulama

- [x] Yükle, seri konsolda açılış logu (`board`, `display`, `screen`): 2026-11-28, panic yok, 24.5 fps, CPU %7–13
- [ ] `APP_SCREEN=0` test deseni: renk döngüsü + çubuklar (`src/app/bringup/display_test.h`); her ESP veri hattı doğru çubuğu yakıyor
- [ ] Görüntü kararlı değilse: PCLK kenarı (`BOARD_LCD_PCLK_ACTIVE_NEG`), piksel saati
- [ ] L/R, U/D yönü doğru
- [ ] `APP_SCREEN=1` iki katman demosu: kutu net, yırtılmasız
- [ ] Gösterge ekranı: yaylar, lambalar, rakamlar; `monitor` logu: fps, compose, cpu load, stack free min
- [ ] Piksel saatini adım adım yükselt; kayma görülene kadar, sonra bir adım geri
- [ ] Yığın boyutlarını ölç ve `app_config.h` / osal çarpanını düzelt; `doc/ram_budget.md` güncelle

## CAN

- [ ] Transceiver bağla, pinleri `board_pins.h` ve `doc/pinout.md`'ye işle
- [ ] Tezgah testi (`doc/can.md`)
- [ ] Araçta paralel dinleme ve kayıt (USB Serial/JTAG konsolu, `tools/can_record.py`)

## İyileştirmeler (karar bekliyor)

- [ ] UI katmanını RGB565 + color key yap (8-bit palet bantlanması kalkar; PSRAM yeterli)
- [ ] Arka ışık kontrolü (LEDC PWM) — sürücünün EN/PWM girişi bağlanırsa
- [ ] Çift çerçeve tamponu (yırtılma ölçülürse)
