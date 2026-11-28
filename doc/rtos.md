# RTOS

FreeRTOS-Kernel **V11.3.3**, `third_party/FreeRTOS-Kernel` altında git submodule. Depoyu yeni klonlayan için: `git submodule update --init`.

Uygulama ve `lib` FreeRTOS'u görmez; yalnızca `driver/osal.h` kullanır. FreeRTOS başlıkları yalnızca portta include edilir (`osal_freertos.c`, `hal_time_stm32.c`).

## Yapılandırma

`Core/driver/ports/stm32f767zi_nucleo/FreeRTOSConfig.h`

| Ayar | Değer | Neden |
|---|---|---|
| Port | `GCC/ARM_CM7/r0p1` | Tüm Cortex-M7 revizyonlarında doğru çalışan sürüm |
| Tick | 1000 Hz, SysTick | 1 ms çözünürlük; `osal` süreleri doğrudan ms |
| Heap | `heap_1`, 32 KB (`BOARD_RTOS_HEAP_BYTES`) | Yalnızca ayırır, geri vermez: nesneler başlangıçta bir kez oluşturulur ("çalışma zamanında malloc yok" kuralı) |
| Öncelik sayısı | 5 | `osal_prio_t` seviyeleriyle birebir |
| Yığın taşma kontrolü | Yöntem 2 | Taşmada konsola task adı yazılır, `board_fatal()` |
| Heap bitince | `vApplicationMallocFailedHook` | Konsola mesaj, `board_fatal()` |
| `configASSERT` | `assert_fail()` | Release'de de açık |
| Yazılım zamanlayıcıları | Kapalı | Gerekince açılır (ek task + yığın) |
| Çalışma süresi istatistiği | Açık, saat `hal_time_us()` | Idle task süresinden CPU yükü hesaplanır (`osal_idle_time_us()`) |

## Zaman tabanları

- **SysTick** FreeRTOS'a aittir.
- **HAL tick** (1 ms) TIM6'dadır (`hal_time_stm32.c`, `HAL_InitTick` ezildi). Sayaç mikrosaniye sayar; `hal_time_us()` doğrudan buradan okunur.
- `hal_delay_ms()`: task içinden çağrılınca uyur (`vTaskDelay`), scheduler başlamadan veya kesmeden çağrılınca meşgul bekler.

## Başlangıç sırası

```
main()
  board_init()    MPU, cache, HAL, saat
  osal_init()
  app_init()      konsol + log, task'ları oluşturur (donanım başlatma yok)
  osal_start()    scheduler; geri dönmez
ui task           ekran + arka ışık başlatma, sonra kare döngüsü
```

Dikkat: ilk FreeRTOS nesnesi oluşturulduktan sonra `osal_start()`'a kadar RTOS'un yönettiği kesmeler (öncelik 5–15) maskeli kalır. Bu aralıkta kesme bekleyen iş yapılmaz; donanım başlatma bu yüzden task içindedir. HAL tick (öncelik 2) bundan etkilenmez.

## Task planı

| Task | Öncelik | Yığın | Tetikleyen | İş | Durum |
|---|---|---|---|---|---|
| `can_rx` | `OSAL_PRIO_HIGH` | 1.5 KB | CAN RX kuyruğu (ISR doldurur ve zaman damgalar) | Çerçeveyi alır, tabloya göre çözüp `vehicle_data`'ya yazar, log açıksa `can_log` kuyruğuna verir | Var (`Core/app/can_rx.c`) |
| `ui` | `OSAL_PRIO_NORMAL` | 12 KB | Vsync semaforu (karede bir) | Ekranı çizer; LVGL'i çağıran tek task (`docs/lvgl.md`) | Var |
| `monitor` | `OSAL_PRIO_LOW` | 2 KB | 5 s periyot | fps, underrun, çizim süresi, CPU yükü, LVGL havuzu, yığın ve heap raporu | Var |
| `can_log` | `OSAL_PRIO_LOW` | 1 KB | Ham çerçeve kuyruğu (64) | Çerçeveleri candump satırı olarak konsola yazar; yalnızca `APP_CAN_LOG 1` iken oluşturulur | Var |
| Idle | `OSAL_PRIO_IDLE` | 512 B | | FreeRTOS | Var |

Gerekçe: CAN alımı veri kaybetmemek için en üstte; tanılama ve PC'ye akış kimseyi geciktirmeyecek şekilde altta. `OSAL_PRIO_REALTIME` boş bırakıldı.

Çözme ayrı bir `decode` task'ı olarak planlanmıştı; `can_rx` içine alındı. Tablo araması ve bit çıkarma çerçeve başına birkaç mikrosaniye sürer (500 kbit/s tam yükte ~4 000 çerçeve/s), ayrı task bir kuyruk ve yığın daha isterdi. Çözme ağırlaşırsa ayrılır.

Yığın ve öncelik sabitleri `Core/app/app_config.h` içinde.

## Kesme öncelikleri

4 bit, alt öncelik yok (0 en yüksek). Sabitler `board_config.h` içinde.

| Öncelik | Kesme | RTOS çağırabilir mi |
|---|---|---|
| 0–1 | boş | Hayır |
| 2 | TIM6: HAL tick | Hayır |
| 3–4 | boş | Hayır |
| 5 | LTDC satır / hata (vsync semaforu) | Evet |
| 5 | CAN1 RX FIFO 0, CAN1 SCE (kuyruğa gönderir) | Evet |
| 6 | USART3 konsol | Evet (şu an çağırmıyor) |
| 15 | SysTick, PendSV (çekirdek) | |

Kural: `osal_*_from_isr` çağıran bir kesmenin önceliği sayısal olarak **5 veya daha büyük** olmalı (`BOARD_IRQ_PRIO_RTOS_SYSCALL_MAX`). 0–4 arası kesmeler kritik bölgelerde bile gecikmez ama RTOS'a dokunamaz. Kuralı çiğneyen kesmede FreeRTOS assert verir.

## Ölçüm

`monitor` task'ı 5 saniyede bir loglar:

```
display: fps=59.9 underrun=0 xfer_err=0 vsync_timeout=0 draw_max=1800 us
cpu load: 12.5 %
lvgl: pool 3672 of 63840 B used (max 5992), 170 areas / 810000 px per s
can: rx 50 frames/s (total 250) overrun=0 bus=active tec=0 rec=0 bus_off=0 log_dropped=0
task ui       stack free min 7000 B
task monitor  stack free min 1100 B
task IDLE     stack free min 380 B
rtos heap: 25400 of 32768 B free
```

(Değerler örnektir.) `stack free min` task'ın bugüne kadar hiç kullanmadığı yığın miktarıdır; 256 B'ın altına inen task'ın yığını büyütülür, bolca boş kalan küçültülür. Ölçülen değerler `docs/ram_budget.md` tablosuna işlenir. Hata ayıklayıcıda task listesi için `launch.json` içinde `"rtos": "FreeRTOS"` açık (Cortex-Debug, XRTOS görünümü).
