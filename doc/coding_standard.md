# Kod standardı

## Katman kuralları

| Katman | Görebildiği | Göremediği |
|---|---|---|
| `Core/app/` | `Core/lib/`, `Core/driver/api/`, LVGL (`lib/ui_core.h` üzerinden) | MCU başlıkları, portlar, paneller, RTOS başlıkları |
| `Core/lib/` | `Core/driver/api/`, LVGL | MCU başlıkları, portlar, paneller, `Core/app/` |
| `Core/driver/api/` | yalnızca standart C | her şey |
| `Core/driver/panels/` | `Core/driver/api/` | MCU başlıkları |
| `Core/driver/ports/<kart>/` | `Core/driver/api/`, `Core/driver/panels/`, MCU HAL, RTOS | `Core/app/`, `Core/lib/` |

Kural CMake hedef bağımlılıklarıyla zorlanır: `app` ve `lib_core` hedefleri `stm32_hal` hedefine bağlanmaz, bu yüzden bu klasörlerde bir STM32 başlığı include etmek derleme hatası verir. Bu hedeflere MCU'ya özgü bir bağımlılık eklenmez.

Her modül kendi klasöründe ve kendi `.c` / `.h` dosyalarında durur; bir katmanın açık başlıkları o katmanın `include/<katman>/` klasöründedir.

## Dil ve isimlendirme

- C11. Kod içi yorumlar ve tanımlayıcılar İngilizce; proje belgeleri Türkçe.
- `Core/app`, `Core/lib`, `Core/driver/api` ve `Core/driver/panels` iki derleyiciyle derlenir (arm-none-eabi-gcc ve MSVC). Buralarda derleyiciye özgü sözdizimi (`__attribute__`, `__asm`, GCC ifadeleri) doğrudan yazılmaz; gerekiyorsa `driver/attr.h` içine makro eklenir. Kaynaklar UTF-8'dir.
- Fonksiyon ve değişkenler `snake_case`; modül öneki zorunlu (`hal_display_init`, `log_write`).
- Tipler `_t` soneki ile (`panel_desc_t`); enum sabitleri ve makrolar `BÜYÜK_HARF` ve modül önekli (`STATUS_OK`, `CAN_MODE_LISTEN_ONLY`).
- Dosya kapsamındaki statikler `s_`, global sabit nesneler `g_` öneki alır.
- Include yolları katman adını taşır: `#include "app/app.h"`, `#include "lib/log.h"`, `#include "driver/hal_display.h"`.

## Arayüz kalıbı

- Donanım aygıtları (ekran, arka ışık, seri, CAN) bir `ops` tablosu ve opak `ctx` içeren aygıt nesnesidir; çağrılar `hal_<aygıt>_<işlem>()` sarmalayıcıları üzerinden yapılır. Aygıt `NULL` ise sarmalayıcı `STATUS_NOT_SUPPORTED` döner.
- Zaman (`hal_time.h`) ve işletim sistemi (`osal.h`) doğası gereği tekildir; düz fonksiyon olarak tanımlanır, her port bir kez uygular.
- Uygulama donanıma yalnızca `board_t` üzerinden ulaşır (`driver/board.h`).

## Hata yönetimi

- Başarısız olabilen her fonksiyon `status_t` döner; çıktı değerleri işaretçi parametreyle verilir.
- Dönüş değeri bilerek yok sayılıyorsa `(void)` ile belirtilir.
- Kesme bağlamında çağrılabilen fonksiyonlar `_from_isr` soneki taşır.

## Bellek

- Çalışma zamanında `malloc` yok; nesneler statik veya başlangıçta bir kez ayrılır.
- Büyük tamponlar linker bölümüyle yerleştirilir: framebuffer porttan `board_t.framebuffer` olarak gelir; diğer büyük diziler `ATTR_LARGE_RAM` (`driver/attr.h`) ile işaretlenir (sıfırlanmaz, başlangıç değeri verilemez). RAM bütçesi `docs/ram_budget.md` içinde izlenir.
- LVGL nesneleri ekran kurulurken bir kez oluşturulur; çalışırken nesne oluşturulup silinmez.

## UI

- `lv_*` çağrıları yalnızca `ui` task'ından yapılır (`docs/lvgl.md`).
- LVGL'de siyah şeffaftır; ekran zemini siyah bırakılır.
- Sık hareket eden öğeler (ibre) yalnızca değişen alanı geçersiz kılacak şekilde yazılır (`ui_needle`).

## Task'lar ve kesmeler

- Task'lar, kuyruklar, mutex ve semaforlar başlangıçta bir kez oluşturulur, silinmez. Task planı ve yığın boyutları `docs/rtos.md` ve `Core/app/app_config.h` içinde.
- Bekleyen `osal` çağrıları yalnızca task içinden yapılır; scheduler başlamadan veya kesmeden çağrılırsa `STATUS_NOT_READY` döner.
- RTOS çağıran kesmenin önceliği sayısal olarak `BOARD_IRQ_PRIO_RTOS_SYSCALL_MAX` (5) veya daha büyük olmalıdır; daha yüksek öncelikli kesmeler RTOS'a dokunmaz.
- Kesme ile task arasında paylaşılan veri: tek yazarlı halka tampon, `volatile` sayaç veya `osal` kuyruğu / semaforu.

## Proje düzeni

- CubeMX kullanılmaz; `.ioc` yoktur. Saat, pin ve çevre birimi ayarları elle, portun içinde yazılır.
- `Core/main.c` tüm portlar için ortaktır ve yalnızca `board_init()`, `osal_init()`, `app_init()`, `osal_start()` çağırır. Kart başlatma `board_init()` arkasındadır; `app_init()` yalnızca task oluşturur, aygıtlar task içinde başlatılır.
- Bir portun her şeyi kendi klasöründedir (`Core/driver/ports/<kart>/`):
  - `board.c` kart başlatma ve aygıt tablosu, `board_clock.c` saat ağacı, `board_pins.h` pin haritası (pinlerin atandığı tek yer)
  - `mcu/` başlangıç kodu, kesme vektörleri, linker script, `stm32f7xx_hal_conf.h`
  - her çevre birimi sürücüsü ayrı dosyada (`hal_time_stm32.c`, `hal_display_ltdc.c`, ileride `hal_can_bxcan.c` ...)
  - `osal_freertos.c` ve `FreeRTOSConfig.h`: `osal.h` uygulaması; FreeRTOS başlıkları yalnızca portta görünür
  - `board_config.h` ayarlanabilir değerler ve kesme öncelikleri
- `Drivers/` ST'nin HAL ve CMSIS kodudur (satıcı kodu, değiştirilmez). Yeni bir HAL modülü gerektiğinde port `CMakeLists.txt` dosyasına kaynağı eklenir ve `hal_conf.h` içinde etkinleştirilir.
- Üçüncü parti kütüphaneler (FreeRTOS, LVGL, Unity) `third_party/` altına **git submodule** olarak eklenir; kaynakları depoya kopyalanmaz, sürüm bir etikete sabitlenir.

## Derleme ve hata ayıklama

- CMake + Ninja, preset ile: `cmake --preset stm32-debug` ardından `cmake --build --preset stm32-debug`. Çıktı `build/<preset>/` altındadır.
- Port seçimi `PORT` CMake değişkeniyle yapılır; her port için ayrı preset vardır: `stm32-debug`, `stm32-release` (kart), `sim-debug` (PC simülatörü + testler, MSVC).
- VS Code: `Ctrl+Shift+B` derler, `F5` seçili yapılandırmayı çalıştırır (`.vscode/launch.json`): "Build + Flash + Debug" (kart) veya "PC Simulator". Araç yolları `STM32CLT_PATH` ortam değişkeninden alınır.

## Testler

- Donanımdan bağımsız her modülün (`Core/lib`, `Core/driver/api`, `Core/driver/panels`) birim testi `tests/test_<modül>.c` içindedir (Unity). Yeni modül testiyle birlikte gelir.
- Testler yalnızca PC'de çalışır: `ctest --preset sim-debug`. Bir değişiklik teslim edilmeden önce hem hedef derlemesi hem testler geçmelidir.
- UI değişiklikleri önce simülatörde denenir, sonra kartta ölçülür (`docs/simulator.md`, "Hedeften farkları").
