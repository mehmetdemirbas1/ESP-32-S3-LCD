# src/lib

Kütüphaneler.

| Klasör | Ne | Sürüm |
|---|---|---|
| `core/` | Projenin donanımdan bağımsız modülleri: log, gfx, ui_core (LVGL köprüsü, ibre, sönümleyici), CAN çözücü / log / yazılım kaynakları, vehicle_data. CMake hedefi `lib_core` | |
| `lvgl_conf/` | LVGL'in proje yapılandırması (`lv_conf.h`, `lv_port_defs.h`) ve derlemesi (CMake hedefi `lvgl`; kart ve simülatör aynı ayarla) | |
| `lvgl/` | submodule | v9.6.0 |
| `FreeRTOS-Kernel/` | submodule; yalnızca PC simülatörü (POSIX portu). Kartta ESP-IDF'in FreeRTOS'u kullanılır | V11.3.3 |
| `SDL/` | submodule; simülatör penceresi | release-3.4.20 |
| `Unity/` | submodule; birim testleri | v2.7.0 |

Sürümler STM32 projesiyle aynıdır. Dış kütüphaneler **git submodule** olarak, bir etikete sabitlenerek eklenir ve içlerinde değişiklik yapılmaz; ayarları kütüphane klasörünün dışında tutulur.

Submodule eklemek:

```
git submodule add <url> src/lib/<ad>
git -C src/lib/<ad> checkout <etiket>
git add src/lib/<ad>
```
