# src/app

Uygulama katmanı. Donanımdan **tamamen bağımsızdır**:

- ESP-IDF, FreeRTOS, `driver/*`, `esp_*` veya `hw/` başlığı include edilmez.
- Donanıma ve işletim sistemine yalnızca `port/` arayüzleri üzerinden ulaşılır.
- Aynı kod PC simülatöründe de derlenebilmelidir.
