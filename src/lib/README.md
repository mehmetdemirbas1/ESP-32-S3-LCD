# src/lib

Kütüphaneler.

- Dış kütüphaneler (LVGL, Unity vb.) **git submodule** olarak, bir etikete
  sabitlenerek eklenir ve değiştirilmez. Ayarları (`lv_conf.h` vb.) kütüphane
  klasörünün dışında tutulur.
- Projeye ait donanımdan bağımsız modüller (log, gfx, CAN çözücü ...) de burada yer alır.

Submodule eklemek:

```
git submodule add <url> src/lib/<ad>
git -C src/lib/<ad> checkout <etiket>
git add src/lib/<ad>
```

## Submodule'ler

| Klasör | Sürüm (etiket) | Kullanım |
|---|---|---|
| `FreeRTOS-Kernel` | V11.3.3 | PC simülatörü (POSIX portu). Kartta ESP-IDF'in kendi FreeRTOS'u kullanılır |
| `lvgl` | v9.6.0 | Grafik arayüz |
| `SDL` | release-3.4.20 | PC simülatörü penceresi |
| `Unity` | v2.7.0 | Birim testleri (PC) |

Sürümler STM32 projesiyle aynıdır.
