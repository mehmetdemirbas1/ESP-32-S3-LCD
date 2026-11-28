# RAM bütçesi (ESP32-S3 N16R8)

Değerler `esp32s3-debug` derlemesinden (`idf.py --preset esp32s3-debug size-components`, 2026-11-28). Kartta ölçülenler `monitor` logundan eklenecek.

STM32 sürümünde RAM en dar kaynaktı (512 KB, harici RAM yok; ekran iki katmana ve Flash'tan taranan arka plana bu yüzden bölündü). ESP32-S3'te 8 MB PSRAM olduğu için bu sınır kalktı; dar olan artık **dahili SRAM** ve **PSRAM bant genişliği**.

## Dahili RAM (DIRAM, uygulamaya 341 KB)

Derlemede kullanılan: 145 KB (`.bss` 88 KB, `.data` 14 KB, IRAM'de çalışan kod 43 KB). Boş: ~197 KB; task yığınları, FreeRTOS nesneleri, ESP-IDF sürücüleri ve bounce buffer'lar çalışma zamanında buradan ayrılır.

| Ne | Boyut | Yer |
|---|---|---|
| LVGL bellek havuzu (`LV_MEM_SIZE`) | 48 KB | `liblvgl` `.bss` |
| LVGL çizim tamponu (`ui_core`, RGB565 kısmi) | 16 KB | `liblib_core` `.bss` |
| RGB565 → palet tablosu (`ui_core`) | 4 KB | `liblib_core` `.bss` |
| Yazılım birleştirici durumu (`soft_display_t`: 2 palet + tablolar + sınır kutuları + satır tamponu) | 10.3 KB | `libhw_esp32s3` `.bss` |
| Bounce buffer'lar (2 x 1024 x 10 x 2 B) | 40 KB | çalışma zamanı, DMA'lı dahili RAM |
| Task yığınları (ui 19 KB, monitor 4 KB, can_rx 3.3 KB; `doc/rtos.md`) | ~27 KB | çalışma zamanı |
| CAN RX kuyruğu (64 x 24 B) | 1.5 KB | çalışma zamanı |

Büyük tamponlar (`ATTR_LARGE_RAM`) ESP32-S3'te dahili RAM'de kalır: LVGL havuzu ve çizim tamponu PSRAM'de belirgin şekilde yavaşlar (`src/port/api/include/port/attr.h`).

## PSRAM (8 MB)

| Ne | Boyut | Not |
|---|---|---|
| Çerçeve tamponu (RGB565, 1024 x 600) | 1.2 MB | esp_lcd ayırır; LCD_CAM tarar |
| `board_t.framebuffer` (UI katmanı, 1 B/piksel) | 600 KB | `board_init()`'te bir kez; şu an 384 KB'ı kullanılıyor (1024 x 384 pencere) |
| Uygulama kodu + salt okunur veri | ~1 MB | `CONFIG_SPIRAM_XIP_FROM_PSRAM`: açılışta Flash'tan kopyalanır |
| Boş | ~5 MB | |

## Flash (16 MB)

| Bölüm | Boyut | Kullanılan |
|---|---|---|
| `factory` (uygulama) | 8 MB | 1.0 MB (debug); arka plan görseli 600 KB, LVGL + fontlar ~170 KB |
| `storage` (FAT) | 7 MB | boş; ileride ayarlar / log için |
| `nvs`, `phy_init` | 28 KB | |

Bölüm tablosu: `src/port/esp32s3_n16r8/partitions.csv`.

## Bant genişliği

PSRAM (octal, 80 MHz) hem LCD_CAM taramasına hem CPU'ya hizmet eder. Tarama 21 MHz'de ~42 MB/s okur. Birleştirici kirli alan başına arka planı (PSRAM'deki XIP kopyası), UI katmanını (PSRAM) okuyup çerçeve tamponuna (PSRAM) yazar. Piksel saati yükseltilirken `monitor` logundaki `compose` süresi ve görüntüdeki kaymalar birlikte izlenir.
