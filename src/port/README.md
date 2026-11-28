# src/port

Porting katmanı: `app` / `lib` ile `hw` arasındaki köprü.

- Kart tanımı (pin atamaları, saat, bellek ayarları) — pinler **yalnızca** burada atanır.
- OSAL (FreeRTOS sarmalayıcıları), LVGL ekran/giriş portu, log çıkışı vb.
- Ortak giriş noktası (`app_main`) burada bulunur.
