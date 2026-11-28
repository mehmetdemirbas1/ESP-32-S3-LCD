# src/hw

Donanım sürücüleri. Uygulama mantığı veya kütüphane kodu burada bulunmaz; pin numarası da yazılmaz (pinler ve ayarlar porttan bir yapılandırma yapısıyla gelir).

| Klasör | CMake hedefi | İçerik |
|---|---|---|
| `common/` | `hw_common` | Donanımdan bağımsız sürücü parçaları: yazılım katman birleştirici `soft_display` (kart ve simülatör ortak, birim testli) |
| `panels/` | `panels` | Panel tanımları (`panel_desc_t`): HT0700EI02A |
| `esp32s3/` | `hw_esp32s3` | ESP32-S3 sürücüleri (ESP-IDF): RGB panel (LCD_CAM + bounce buffer), TWAI, konsol |
| `sim/` | `hw_sim` | PC simülatörünün donanımı (SDL3): ekran, konsol, arka ışık, CAN log replay |
| `vendor/` | | Satıcı dosyaları (ESP-IDF depoda değil, sistemde) |
