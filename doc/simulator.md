# PC simülatörü ve birim testleri

Aynı `src/app`, `src/lib`, LVGL ve yazılım katman birleştiricisi (`src/hw/common/soft_display.c`) Linux PC'de derlenir; yalnızca port (`src/port/pc_sim`) ve simüle edilen donanım (`src/hw/sim`) farklıdır. Panel ve kart olmadan UI geliştirmek ve test etmek için.

## Çalıştırma

VS Code (`ide/vscode/ESP32-S3-LCD.code-workspace`): görev **Sim: çalıştır**, hata ayıklayıcıyla **Run and Debug → PC simulator (gdb)**. Log çıktısı terminaldedir.

Komut satırı:

```
cmake --preset sim-debug
cmake --build --preset sim-debug
build/sim-debug/src/port/pc_sim/esp32s3_lcd_sim
ctest --preset sim-debug
```

İlk derleme SDL ve LVGL'i derlediği için bir-iki dakika sürer; sonrakiler artımlıdır.

## Araç zinciri

| | |
|---|---|
| Derleyici | Host GCC (Linux), Ninja |
| RTOS | FreeRTOS-Kernel **V11.3.3** POSIX portu, `src/lib/FreeRTOS-Kernel` (submodule), `heap_4` |
| Pencere | SDL **3.4.20**, `src/lib/SDL` (submodule), kaynaktan statik derlenir; yazılım renderer (GPU sürücüsü gerekmez) |
| Test çatısı | Unity **v2.7.0**, `src/lib/Unity` (submodule) + CTest |
| Hata ayıklayıcı | gdb (`cppdbg`); FreeRTOS POSIX portunun SIGUSR1/SIGALRM sinyalleri yapılandırmada yok sayılır |

Gerekli sistem paketleri (Arch/CachyOS'ta kurulu): X11 veya Wayland geliştirme başlıkları (`libx11`, `libxext`, `libxrandr`, `libxcursor`, `libxi`, `wayland`, `libxkbcommon`, `libdecor`).

## Simülatör neyi nasıl taklit eder

| Arayüz | PC karşılığı | Dosya |
|---|---|---|
| `hal_display` | Kartla aynı `soft_display` birleştiricisi + RGB565 çerçeve tamponunu 60 Hz'de gösteren SDL penceresi | `src/hw/sim/sim_display_sdl.c` |
| `hal_backlight` | Pencerenin parlaklığı; arka ışık açılmadan ekran karanlıktır (kartta arka ışık kontrolü yok, hep açık) | `src/hw/sim/sim_backlight.c` |
| `hal_serial` (konsol) | stdout; giriş yok | `src/hw/sim/sim_serial_stdio.c` |
| `hal_can` | candump log dosyası, gerçek zamanlı replay (`SIM_CAN_REPLAY`) | `src/hw/sim/sim_can_replay.c` |
| `hal_time` | `CLOCK_MONOTONIC` | `src/port/pc_sim/hal_time_posix.c` |
| `osal` | Kartla aynı kaynak, FreeRTOS POSIX portu üzerinde | `src/port/common/osal_freertos.c` |
| `board_t.framebuffer` | 600 KB statik dizi (kartla aynı boyut) | `src/port/pc_sim/board.c` |

Thread modeli: her osal task'ı bir host thread'idir ama FreeRTOS aynı anda yalnızca birini çalıştırır (tek çekirdekli MCU gibi). Ekran "donanımı" en yüksek öncelikli `display` task'ıdır: 16 ms'de bir pencere olaylarını işler, çerçeve tamponunu pencereye kopyalar ve VSYNC semaforunu verir. Host kütüphanesi çağrıları kritik bölge içindedir (`doc/rtos.md`).

### Hedeften farkları

- **Zamanlama ve performans:** PC çok hızlıdır. Çizim ve birleştirme süresi, FPS, CPU yükü yalnızca kartta anlamlıdır. Simülatör 62.5 Hz VSYNC üretir; kart 21 MHz piksel saatinde ~24.6 Hz.
- **Çekirdek sayısı:** simülatör tek çekirdek, ESP32-S3 iki çekirdek (SMP). İki çekirdekte gerçekten paralel çalışan task'lar arasındaki veri yarışı simülatörde görünmeyebilir.
- **Bellek:** yığın sınırı yok (host thread yığını); `monitor` 0 yazar. Heap FreeRTOS `heap_4`'tür.
- **Modellenmeyenler:** piksel saati, porch'lar, PSRAM bant genişliği, panelin renk / bakış açısı özellikleri.

### Otomatik çalıştırma

Ayarlar ortam değişkenleriyle verilir:

| Değişken | Etki |
|---|---|
| `SIM_EXIT_AFTER_MS=<n>` | n ms sonra kendiliğinden kapanır |
| `SIM_SCREENSHOT=<dosya.bmp>` | Kapanırken çerçeve tamponunu BMP olarak kaydeder |
| `SIM_CAN_REPLAY=<dosya.log>` | CAN hattı = bu candump logu, kayıttaki zamanlamayla; `APP_CAN_SOURCE_BOARD` ile kullanılır (`doc/can.md`) |
| `SIM_CAN_REPLAY_LOOP=0` | Logu bir kez oynatır (varsayılan: başa döner) |
| `SDL_VIDEODRIVER=dummy` | Pencere açmadan çalışır (SDL'in kendi değişkeni) |

Örnek (pencere açmadan 5 saniye çalıştır, görüntüyü kaydet):

```
SDL_VIDEODRIVER=dummy SIM_EXIT_AFTER_MS=5000 SIM_SCREENSHOT=out.bmp \
    build/sim-debug/src/port/pc_sim/esp32s3_lcd_sim
```

Gösterilen ekran derlemede seçilebilir: `cmake --preset sim-debug -DAPP_SCREEN=0` (0 test deseni, 1 katman demosu, 2 LVGL demosu, 3 gösterge; boş = `app_config.h`).

## Birim testleri

`test/` altında, yalnızca PC'de derlenir. Her test dosyası ayrı bir çalıştırılabilirdir ve yalnızca test ettiği modülü bağlar; modülün porttan beklediği fonksiyonlar `test/support/stubs.c` içindedir (elle ilerletilen saat; `osal_delay_ms` saati ilerletir, kritik bölgeler boştur; `board_fatal`).

| Test | Kapsam |
|---|---|
| `status` | Her durum kodunun ayrı adı, bilinmeyen kod |
| `panel_desc` | HT0700EI02A zamanlamasının EK79001 sınırları içinde olması, 60 Hz, polariteler, güç sırası alt sınırları |
| `gfx` | Dikdörtgen doldurma ve kırpma (tampon dışına yazmama), çerçeve, palet kuralları (yalnızca indeks 0 siyah), renk küpü, gri rampa, değişen alan bildirimi (damage) ve taşmasız kırpma |
| `ui_core` | Gerçek LVGL ile: boş ekran tamamen şeffaf, renklerin palete eşlenmesi, koyu = şeffaf, ibre hareketinde kalıntı kalmaması, değişmeyen ekranın yeniden çizilmemesi, her flush alanının damage olarak bildirilmesi |
| `can_timing` | STM32 bxCAN sınırlarıyla 54 MHz'de (genel algoritma testi; ESP32-S3'te TWAI zamanlamasını ESP-IDF hesaplar) 50k–1M bit hızlarının tam çıkması, 500k = 6 x 18 tq, örnekleme noktası seçimi, imkansız hız ve hatalı argümanlar |
| `can_decode` | Intel / Motorola bit çıkarma (DBC numaralandırması), 64 bit sinyal, ölçek / ofset / işaret, "geçersiz" değeri, kısa çerçeve, kodlama gidiş-dönüş ve diğer bitlerin korunması, tablo denetimi (çakışma, ID aralığı), `vehicle_data`'ya yazma |
| `can_log` | candump satırı: 11 / 29 bit, boş ve remote çerçeve, en uzun satırın sığması, hatalı girdi |
| `can_source` | Flash replay: göreli zamanlama, zaman aşımı, döngü; üreteç: sürüş döngüsünün makullüğü, üretilen çerçevelerin çözülünce profile eşit olması, geride kalan tüketiciye eski periyotların yığılmaması |
| `vehicle_data` | Hiç gelmemiş / taze / bayat değer, zaman aşımı 0, geçersiz kılma, katalogdaki her sinyalin adı |
| `soft_display` | Yazılım birleştirici: arka plan rengi, L8 palet, color key, AL44 alfa, RGB565 katmanı, yalnızca bildirilen alanın yeniden çizilmesi, palet animasyonunun yalnızca girişin kullanıldığı yeri çizmesi, kirli liste taşınca birleşme, hatalı argümanlar |
| `damper` | İbre sönümleme: ilk değerde atlama, kare hızından bağımsız adım cevabı, aşmama |

Yeni test eklemek: `test/test_<ad>.c` yaz, `test/CMakeLists.txt` içine `add_unit_test(<ad> LIBS <kütüphane>)` satırı ekle. VS Code'da "Sim: testler" görevi derleyip çalıştırır.
