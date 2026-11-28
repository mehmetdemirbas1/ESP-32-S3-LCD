# RTOS

Uygulama ve `lib` FreeRTOS'u görmez; yalnızca `port/osal.h` kullanır. İki port da FreeRTOS çalıştırır ve **aynı** osal kaynağını paylaşır: `src/port/common/osal_freertos.c`.

| | ESP32-S3 | PC simülatörü |
|---|---|---|
| Çekirdek | ESP-IDF v6.1.1'in FreeRTOS'u (SMP, iki çekirdek) | FreeRTOS-Kernel **V11.3.3**, `src/lib/FreeRTOS-Kernel` (submodule), POSIX portu |
| Yapılandırma | `sdkconfig` (`src/port/esp32s3_n16r8/sdkconfig.defaults`) | `src/port/pc_sim/FreeRTOSConfig.h` |
| Tick | 1000 Hz (`CONFIG_FREERTOS_HZ`) | 1000 Hz |
| Heap | ESP-IDF heap (dahili RAM; büyük tamponlar PSRAM) | `heap_4`, 1 MB statik dizi |
| Yığın boyutu birimi | bayt | bayt (osal çevirir); gerçek yığın host thread'inindir |

ESP-IDF'in içindeki FreeRTOS kullanıldığı için `src/lib/FreeRTOS-Kernel` kart derlemesine girmez; yalnızca simülatör onu derler. Böylece simülatör de gerçek bir FreeRTOS zamanlayıcısıyla (öncelikler, kesintisiz görev değiştirme, kuyruklar) çalışır.

## Başlangıç sırası

Her portta aynı sıra:

```
board_init()    kart: PSRAM'den katman tamponu, sürücü nesneleri (donanım henüz başlamaz)
osal_init()
app_init()      konsol + log, task'ları oluşturur
osal_start()    task'ları serbest bırakır
ui task         ekran + arka ışık başlatma, sonra kare döngüsü
```

- **ESP32-S3:** ESP-IDF zamanlayıcıyı `app_main()`'den önce başlatır. osal, `osal_start()`'tan önce oluşturulan task'ları bir başlama kapısında (event group) bekletir; `osal_start()` kapıyı açar ve `app_main()` döner (ESP-IDF ana task'ı siler). Böylece "osal_start()'tan önce hiçbir task çalışmaz" kuralı her portta geçerlidir.
- **Simülatör:** `osal_start()` = `vTaskStartScheduler()`, geri dönmez. Ekran "donanımı" da bir FreeRTOS task'ıdır (`display`, en yüksek öncelik, `src/hw/sim/sim_display_sdl.c`).

## Öncelik eşlemesi

| `osal_prio_t` | ESP32-S3 | Simülatör |
|---|---|---|
| `OSAL_PRIO_IDLE` | 1 | 0 |
| `OSAL_PRIO_LOW` | 2 | 1 |
| `OSAL_PRIO_NORMAL` | 5 | 2 |
| `OSAL_PRIO_HIGH` | 8 | 3 |
| `OSAL_PRIO_REALTIME` | 12 | 4 |

ESP-IDF'in kendi task'ları daha yüksektedir (esp_timer 22, ipc 24). Task'lar çekirdeğe sabitlenmez (`tskNO_AFFINITY`); SMP zamanlayıcı iki çekirdeği dengeler.

## Task planı

| Task | Öncelik | Yığın (`app_config.h`) | Tetikleyen | İş |
|---|---|---|---|---|
| `can_rx` | `OSAL_PRIO_HIGH` | 1.5 KB | CAN RX kuyruğu (TWAI kesmesi doldurur ve zaman damgalar) | Çerçeveyi çözüp `vehicle_data`'ya yazar, log açıksa `can_log` kuyruğuna verir |
| `ui` | `OSAL_PRIO_NORMAL` | 12 KB | VSYNC (karede bir) | Kirli alanları birleştirir (`wait_vsync` içinde), ekranı çizer; LVGL'i çağıran tek task (`doc/lvgl.md`) |
| `monitor` | `OSAL_PRIO_LOW` | 2 KB | 5 s periyot | fps, birleştirme, çizim süresi, CPU yükü, LVGL havuzu, CAN, yığın ve heap raporu |
| `can_log` | `OSAL_PRIO_LOW` | 1 KB | Ham çerçeve kuyruğu (64) | Çerçeveleri candump satırı olarak konsola yazar; yalnızca `APP_CAN_LOG 1` |

**Yığınlar ESP32-S3'te büyütülür:** `app_config.h`'taki değerler Cortex-M7'de ölçüldü. Xtensa kodu (register pencereleri, büyük çağrı çerçeveleri) ve ESP-IDF'in C kütüphanesi daha çok yığın ister; osal her task'a `1.5 x istenen + 1 KB` verir. Gerçek ihtiyaç `monitor` logundaki `stack free min` değerinden okunup ayarlanır.

## Kesmeler (ESP32-S3)

| Kesme | Ne yapar |
|---|---|
| LCD_CAM VSYNC (`on_vsync`) | kare sayacı, `ui` task'ının VSYNC semaforunu verir |
| LCD_CAM bounce buffer | ESP-IDF: PSRAM'deki çerçeve tamponundan dahili RAM'e kopyalar |
| TWAI RX (`on_rx_done`) | çerçeveyi alır, `hal_time_us()` zaman damgası, RX kuyruğuna gönderir |
| TWAI durum değişimi | bus-off sayacı |

ESP-IDF'te kesme öncelikleri sürücüler tarafından ayarlanır; Cortex-M'deki "RTOS çağırabilen en yüksek öncelik" kuralının karşılığı yoktur (FreeRTOS `FromISR` çağrıları her seviyede güvenli değildir ama ESP-IDF sürücülerinin varsayılan seviyeleri uygundur).

## Simülatörde FreeRTOS ve host kütüphaneleri

POSIX portunda her task bir pthread'dir ama aynı anda yalnızca biri çalışır. Bir task host kütüphanesinin (SDL, stdio, malloc) kilidini tutarken görev değiştirilirse sonraki task kilitlenebilir. Bu yüzden `src/hw/sim` içindeki her host çağrısı `sim_host_lock()` / `sim_host_unlock()` (FreeRTOS kritik bölgesi) arasındadır. Uygulama ve `lib` host kütüphanesi çağırmaz; LVGL kendi ayırıcısını ve `sprintf`'ini kullanır.

Simülatörde yığın ölçülmez (`stack free min 0 B`), CPU yükü yazılmaz (POSIX portunda mikrosaniyelik çalışma süresi saati yok).

## Ölçüm

`monitor` task'ı 5 saniyede bir loglar (simülatörden gerçek çıktı):

```
display: fps=62.4 underrun=0 xfer_err=0 vsync_timeout=0 draw_max=1751 us
compose: 342690 px/s, longest 3388 us
lvgl: pool 9936 of 45320 B used (max 16112), 26 areas / 189181 px per s
can: rx 80 frames/s (total 464) overrun=0 bus=active tec=0 rec=0 bus_off=0 log_dropped=0
task ui       stack free min 0 B
rtos heap: 1022496 of 1048576 B free
```

ESP32-S3'te ayrıca `cpu load` satırı (iki çekirdeğin ortalaması) ve gerçek `stack free min` değerleri gelir; `rtos heap` dahili RAM heap'idir. `underrun` ESP-IDF tarafından raporlanmaz (0); PSRAM yetişmezse görüntü kayar ve `CONFIG_LCD_RGB_RESTART_IN_VSYNC` bir sonraki karede düzeltir.
