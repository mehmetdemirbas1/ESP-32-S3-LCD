# Kod standardı

## Katman kuralları

```
src/app ──► src/lib/core ──► lvgl ──► src/port/api ◄── src/hw/{common,panels,esp32s3,sim} ◄── src/port/<kart>
```

| Katman | CMake hedefi | Görebildiği | Göremediği |
|---|---|---|---|
| `src/app/` | `application` | `lib_core`, `port_api`, LVGL (`lib/ui_core.h` üzerinden) | ESP-IDF, FreeRTOS, SDL başlıkları, `src/hw`, `src/port/<kart>` |
| `src/lib/core/` | `lib_core` | `port_api`, LVGL | ESP-IDF, FreeRTOS, SDL, `src/hw`, `src/app` |
| `src/lib/lvgl_conf/` | `lvgl` | LVGL kaynakları (`src/lib/lvgl`), `port_api` (assert, attr) | her şey |
| `src/port/api/` | `port_api` | yalnızca standart C | her şey |
| `src/hw/panels/` | `panels` | `port_api` | MCU başlıkları |
| `src/hw/common/` | `hw_common` | `port_api` | MCU başlıkları (host'ta test edilir) |
| `src/hw/esp32s3/` | `hw_esp32s3` | `port_api`, `hw_common`, ESP-IDF, FreeRTOS | `src/app`, `src/lib` |
| `src/hw/sim/` | `hw_sim` | `port_api`, `hw_common`, SDL3, `osal` | `src/app`, `src/lib` |
| `src/port/<kart>/` | ESP-IDF bileşeni / simülatör programı | hepsi | |

Kural CMake hedef bağımlılıklarıyla zorlanır: `application` ve `lib_core` hiçbir ESP-IDF, FreeRTOS veya SDL hedefine bağlanmaz; bu klasörlerde böyle bir başlık include etmek derleme hatası verir. Bu hedeflere platforma özgü bağımlılık eklenmez.

Her modül kendi klasöründe ve kendi `.c` / `.h` dosyalarında durur; bir katmanın açık başlıkları o katmanın `include/<ad>/` klasöründedir (`port/`, `lib/`, `app/`, `hw/`, `panels/`).

## Dil ve isimlendirme

- C11. Kod içi yorumlar ve tanımlayıcılar İngilizce; proje belgeleri Türkçe. Kaynaklar UTF-8.
- `src/app`, `src/lib`, `src/port/api`, `src/hw/panels`, `src/hw/common` iki derleyiciyle derlenir (xtensa-esp32s3-elf-gcc ve host GCC). Derleyiciye özgü sözdizimi doğrudan yazılmaz; gerekiyorsa `port/attr.h` içine makro eklenir.
- ESP-IDF derlemesi kendi kodumuzda `-Wall -Werror` uygular, üstüne `project_warnings` (`-Wextra -Wshadow -Wmissing-prototypes ...`). Simülatör derlemesinde `-DPROJECT_WERROR=ON` aynısını sağlar.
- Fonksiyon ve değişkenler `snake_case`; modül öneki zorunlu (`hal_display_init`, `log_write`).
- Tipler `_t` soneki ile (`panel_desc_t`); enum sabitleri ve makrolar `BÜYÜK_HARF` ve modül önekli (`STATUS_OK`, `CAN_MODE_LISTEN_ONLY`).
- Dosya kapsamındaki statikler `s_`, global sabit nesneler `g_` öneki alır.
- Include yolları katman adını taşır: `#include "app/app.h"`, `#include "lib/log.h"`, `#include "port/hal_display.h"`, `#include "hw/soft_display.h"`.

## Arayüz kalıbı

- Donanım aygıtları (ekran, arka ışık, seri, CAN) bir `ops` tablosu ve opak `ctx` içeren aygıt nesnesidir; çağrılar `hal_<aygıt>_<işlem>()` sarmalayıcıları üzerinden yapılır. Aygıt `NULL` ise sarmalayıcı `STATUS_NOT_SUPPORTED` döner.
- Zaman (`hal_time.h`) ve işletim sistemi (`osal.h`) doğası gereği tekildir; düz fonksiyon olarak tanımlanır, her port bir kez uygular.
- Uygulama donanıma yalnızca `board_t` üzerinden ulaşır (`port/board.h`).
- `src/hw` sürücüleri pin numarası içermez; pinler ve ayarlar sürücüye bir yapılandırma yapısıyla porttan verilir (`esp_rgb_panel_config_t` ...).

## Hata yönetimi

- Başarısız olabilen her fonksiyon `status_t` döner; çıktı değerleri işaretçi parametreyle verilir.
- Dönüş değeri bilerek yok sayılıyorsa `(void)` ile belirtilir.
- Kesme bağlamında çağrılabilen fonksiyonlar `_from_isr` soneki taşır.

## Bellek

- Çalışma zamanında `malloc` yok; nesneler statik veya başlangıçta bir kez ayrılır (ESP32-S3'te PSRAM tamponları `board_init()` içinde `heap_caps_calloc` ile).
- Uygulamanın çizdiği katman tamponu porttan `board_t.framebuffer` olarak gelir. Diğer büyük diziler `ATTR_LARGE_RAM` (`port/attr.h`) ile işaretlenir. RAM bütçesi `doc/ram_budget.md`.
- RAM katmanına CPU ile yazan kod değişen alanı bildirir: `gfx_*` ve `ui_core` bunu kendisi yapar; doğrudan piksel yazan kod `gfx_damage()` çağırır (`doc/display_layers.md`).
- LVGL nesneleri ekran kurulurken bir kez oluşturulur; çalışırken nesne oluşturulup silinmez.

## UI

- `lv_*` çağrıları yalnızca `ui` task'ından yapılır (`doc/lvgl.md`).
- LVGL'de siyah şeffaftır; ekran zemini siyah bırakılır.
- Sık hareket eden öğeler (ibre) yalnızca değişen alanı geçersiz kılacak şekilde yazılır (`ui_needle`).

## Task'lar ve kesmeler

- Task'lar, kuyruklar, mutex ve semaforlar başlangıçta bir kez oluşturulur, silinmez. Task planı ve yığın boyutları `doc/rtos.md` ve `src/app/app_config.h` içinde.
- `osal_start()`'tan önce oluşturulan task'lar `osal_start()`'a kadar çalışmaz (her portta). Bekleyen `osal` çağrıları yalnızca task içinden yapılır; öncesinde veya kesmeden çağrılırsa `STATUS_NOT_READY` döner.
- Kesme ile task arasında paylaşılan veri: `volatile` sayaç veya `osal` / FreeRTOS kuyruğu / semaforu.
- Simülatörde host kütüphanesi (SDL, stdio, dosya, malloc) yalnızca `src/hw/sim` içinden ve `sim_host_lock()` arasında çağrılır (`doc/rtos.md`).

## Proje düzeni

- Giriş sırası her portta aynıdır: `board_init()`, `osal_init()`, `app_init()`, `osal_start()` ve tek bir dosyadadır: `src/main.c` (ESP32-S3'te `app_main()` yalnızca `main()`i çağırır). Kart başlatma `board_init()` arkasındadır; `app_init()` yalnızca task oluşturur, aygıtlar task içinde başlatılır.
- Bir kartın her şeyi kendi port klasöründedir (`src/port/<kart>/`):
  - `board.c` aygıt tablosu ve sürücü yapılandırması, `board_pins.h` pin haritası (pinlerin atandığı tek yer), `board_config.h` ayarlanabilir değerler
  - ESP32-S3: `app_main.c` (yalnızca `main()` çağrısı); `hal_time_*.c`
  - ESP32-S3: `sdkconfig.defaults`, `sdkconfig.release`, `partitions.csv`, ESP-IDF bileşeni `CMakeLists.txt`
  - simülatör: `FreeRTOSConfig.h`, host yapıştırıcısı (`sim_host.c`)
- osal ortaktır: `src/port/common/osal_freertos.c`.
- Çevre birimi sürücüleri `src/hw/<platform>/` altında, her biri ayrı dosyada.
- Satıcı kodu (ESP-IDF) depoda değil, sistemde: `~/esp/esp-idf` (v6.1.1). `src/hw/vendor/` ileride depoya alınacak satıcı dosyaları içindir.
- Üçüncü parti kütüphaneler (FreeRTOS-Kernel, LVGL, SDL, Unity) `src/lib/` altına **git submodule** olarak eklenir; kaynakları depoya kopyalanmaz, sürüm bir etikete sabitlenir, içlerinde değişiklik yapılmaz.

## Derleme ve hata ayıklama

- CMake + Ninja, preset ile; çıktı `build/<preset>/` altında. `esp32s3-debug`, `esp32s3-release` (kart; önce `. ~/esp/esp-idf/export.sh`), `sim-debug`, `sim-release` (PC).
- Kart: `idf.py --preset esp32s3-debug build`, `... -p /dev/ttyACM0 flash monitor`. Doğrudan `cmake --preset esp32s3-debug` de çalışır; preset `LC_ALL=C.UTF-8` verir (Türkçe yerel ayarda Xtensa assembler'ı `I`/`ı` dönüşümü yüzünden yazmaç adlarını tanımaz).
- VS Code: `ide/vscode/ESP32-S3-LCD.code-workspace` açılır; görevler (`Sim: derle`, `Sim: testler`, `ESP32-S3: yükle + monitör` ...) ve "PC simulator (gdb)" hata ayıklama yapılandırması orada.

## Testler

- Donanımdan bağımsız her modülün (`src/lib/core`, `src/port/api`, `src/hw/panels`, `src/hw/common`) birim testi `test/test_<modül>.c` içindedir (Unity). Yeni modül testiyle birlikte gelir.
- Testler yalnızca PC'de çalışır: `ctest --preset sim-debug`.
- Bir değişiklikten sonra üçü de geçmeli: `esp32s3-debug` derlemesi, `sim-debug` derlemesi, `ctest --preset sim-debug`.
- UI değişiklikleri önce simülatörde denenir, sonra kartta ölçülür (`doc/simulator.md`, "Hedeften farkları").
