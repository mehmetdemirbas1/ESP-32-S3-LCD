# RAM bütçesi

STM32F767ZI: 512 KB RAM, harici RAM yok. Üç bellek adres olarak bitişiktir: DTCM (0x20000000, 128 KB), SRAM1 (0x20020000, 368 KB), SRAM2 (0x2007C000, 16 KB).

Linker script (`mcu/STM32F767xx_FLASH.ld`) bu 512 KB'ı belleğe göre değil **kullanıma göre** üçe böler:

| Bölge | Adres | Boyut | İçerik | Cache |
|---|---|---|---|---|
| `DTCM` | 0x20000000 | 128 KB | `.data`, `.bss` (FreeRTOS heap dahil), `.large_ram` (LVGL havuzu, çizim tamponu, renk tablosu), newlib heap, ana/kesme yığını | Yok (DTCM cache'lenmez, zaten hızlı) |
| `FRAMEBUF` | 0x20020000 | 384 KB | Katman 2 framebuffer'ı: SRAM1'in tamamı + SRAM2 | Kapalı (MPU bölge 1) |

`FRAMEBUF` RAM bloğunun üst 384 KB'ıdır. Tek MPU bölgesi örter: 0x20000000'dan 512 KB, en alttaki iki 64 KB alt bölge (= DTCM) kapalı. Boyutu değişirse `board.c` içindeki `FRAMEBUFFER_*` sabitleri ve linker script'teki `ASSERT` birlikte değişmeli (uyuşmazlıkta `board_init()` hata döner).

Önceki düzende framebuffer 256 KB (800 x 320 pencere), LVGL SRAM1'in alt 128 KB'ındaydı. Gösterge ekranı tam genişlikte 1024 x 384 pencere istediği için (`docs/display_layers.md`) LVGL tamponları DTCM'e taşındı ve havuz 64 KB'tan 48 KB'a indirildi (PC'de ölçülen tepe 16 KB, 64-bit işaretçilerle).

## Bütçe

"Şimdi" sütunu Debug derlemesinin map dosyasından; "Plan" henüz yazılmamış fazlar için ayrılan pay.

### DTCM (128 KB)

| Kalem | Şimdi | Plan | Not |
|---|---|---|---|
| FreeRTOS heap (`ucHeap`) | 32 768 B | 32 KB | `BOARD_RTOS_HEAP_BYTES`; tüm task yığınları, kuyruk, mutex, semafor buradan |
| `.data` + `.bss` (heap hariç) | 4 556 B | ~8 KB | Konsol halka tamponları 1 152 B, UI paleti 1 KB, LVGL ve sürücü durumları, `vehicle_data` ~0.3 KB, newlib |
| Ana / kesme yığını (MSP) | 2 048 B | 2 KB | `_Min_Stack_Size`; scheduler başladıktan sonra yalnızca kesmeler kullanır |
| newlib heap | 512 B | 0.5 KB | `malloc` kullanılmıyor; yalnızca linker kontrolü için |
| `.large_ram`: LVGL havuzu | 49 152 B | 48 KB | `LV_MEM_SIZE` |
| `.large_ram`: LVGL çizim tamponu + renk tablosu | 20 480 B | 20 KB | `ui_core` |
| **Toplam** | **113 068 B** | **~113 KB** | Debug map: `.data` 132 + `.bss` 40 740 + `.large_ram` 69 636 + heap/yığın 2 560 |
| Boş | ~18 KB | ~15 KB | |

### FreeRTOS heap'in içi (32 KB)

| Kalem | Boyut | Not |
|---|---|---|
| `ui` task yığını | 12 288 B | `APP_UI_TASK_STACK_BYTES`; LVGL çizimi için |
| `monitor` task yığını | 2 048 B | `APP_MONITOR_TASK_STACK_BYTES` |
| Idle task yığını | 512 B | `configMINIMAL_STACK_SIZE` |
| `can_rx` task yığını | 1 536 B | `APP_CAN_RX_TASK_STACK_BYTES` |
| CAN RX kuyruğu | ~1.6 KB | 64 x 24 B (`BOARD_CAN_RX_QUEUE_LENGTH`), bxCAN sürücüsü |
| TCB'ler, log mutex'i, vsync semaforu | ~0.8 KB | |
| **Kullanılan (hesap)** | **~18.8 KB** | Gerçek değer: `monitor` task'ının "rtos heap" satırı |
| `can_log` task'ı + kuyruğu (`APP_CAN_LOG 1` iken) | ~2.7 KB | 1 KB yığın + 64 x 24 B |
| Boş | ~11 KB (log açıkken ~8 KB) | |

Yığınların gerçek kullanımı kartta ölçülüp bu tabloya işlenecek (`task ... stack free min` log satırları).

### FRAMEBUF (384 KB)

| Kalem | Boyut | Not |
|---|---|---|
| Katman 2 penceresi, 1024 x 384, 8 bit | 393 216 B | `APP_UI_WINDOW_*` (`Core/app/app_config.h`); tamamı dolu |

## Katman 2 pencere boyutu

Tam ekran 8-bit framebuffer 1024 x 600 = 614 400 B ister, sığmaz. Katman 2 bu yüzden tek bir dikdörtgen penceredir.

**Seçilen: 1024 x 384, konum (0, 216)** = 393 216 B, `FRAMEBUF`'ın tamamı. Gösterge ekranının bütün sayısal değerleri aracın tavanının altında kalır (`docs/display_layers.md`); pencerenin üstünde kalan yaylar, lambalar ve kapı palet animasyonuyla değişir.

Seçim `app_config.h` içindeki dört sabittir ve `assets/cluster_layout.h` ile aynı olmalı (`cluster_screen.c` derlemede denetler).

Daha büyük pencere için yer yok: `FRAMEBUF` zaten SRAM1 + SRAM2'nin tamamı, DTCM'in kalanı ~18 KB. Tek yol piksel başına bit sayısını düşürmektir, LTDC 8 bitin altını desteklemez.

## Flash

| Kalem | Boyut | Not |
|---|---|---|
| Kod + sabitler, LVGL hariç | ~31 KB | Debug |
| LVGL kodu | ~125 KB | Debug; yalnızca kullanılan kısım bağlanır |
| Fontlar | 47.1 KB | Proje fontları (`docs/lvgl.md`); yerleşik LVGL fontlarıyla ~136 KB idi |
| CAN çözücü, kaynaklar, araç tabloları | ~6 KB | |
| Flash replay logu | 24 B / çerçeve | Yalnızca `APP_CAN_SOURCE_REPLAY`; demo logu 1055 çerçeve = 25 KB |
| Arka plan görseli, L8 | 614 400 B + 1 KB palet | `.bg_image` bölümü |
| Arka plan görseli, RGB565 | 1 228 800 B | `-DAPP_BG_FORMAT=rgb565`; Flash'ın %60'ı |
| Kullanılan (L8 arka plan) | 813 KB | Debug, gösterge ekranı ve CAN üreteç kaynağıyla |
| Toplam Flash | 2 048 KB | L8 arka planla ~1.2 MB boş |
