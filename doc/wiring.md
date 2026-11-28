# Kablolama

Ayrıntılı ve tek doğru kaynak: `doc/pinout.md` (FPC adaptör numaraları dahil, kullanıcı bağladı ve kontrol etti). Yazılımdaki karşılığı **yalnızca** `src/port/esp32s3_n16r8/board_pins.h`; GPIO numarası başka hiçbir dosyada yazılmaz.

## ESP32-S3 GPIO özeti

| GPIO | İşlev | Not |
|---:|---|---|
| 1 | HSYNC | |
| 2 | VSYNC | |
| 4–8 | DATA0–4 = B0–B4 → panel B3–B7 (+ kopyalar B0–B2) | |
| 9–14 | DATA5–10 = G0–G5 → panel G2–G7 (+ kopyalar G0–G1) | |
| 15–18, 21 | DATA11–15 = R0–R4 → panel R3–R7 (+ kopyalar R0–R2) | |
| 38 | PCLK / DCLK | DevKitC-1 v1.1'de kart üstü RGB LED de GPIO38'de (aşağıda) |
| 39 | Panel RES (aktif düşük) | 10 kΩ pull-up ile |
| 47 | DE | |
| 41 / 42 | CAN RX / TX **(önerilen, henüz bağlanmadı)** | `doc/open_issues.md` |
| 19 / 20 | USB D− / D+ | Dahili USB Serial/JTAG: yükleme + konsol |
| 43 / 44 | UART0 TX / RX | USB-UART köprüsü: yükleme + konsol |
| 35–37 | Octal PSRAM | Modül içinde; kullanılamaz |
| 0, 3, 45, 46 | Strapping pinleri | Boş bırakıldı |

Boş kalan ve güvenle kullanılabilecek pinler: 40, 41, 42, 48 (DevKitC-1 v1.0'da GPIO48 kart üstü RGB LED'dir).

## Kontrol edilecek noktalar

- **GPIO38 ve kart üstü LED:** ESP32-S3-DevKitC-1 v1.1'de WS2812 RGB LED'in veri girişi GPIO38'dedir. PCLK bu LED'e de gider: LED rastgele renk yanıp sönebilir ve hat biraz yüklenir. Görüntüde sorun olursa LED'in veri hattı kesilir veya PCLK başka bir pine (ör. GPIO40) taşınır (`board_pins.h` + kablo).
- **Ortak toprak:** panel GND'leri (FPC 50, 19, 17, 7), LED sürücüsü ve ESP32-S3 aynı toprakta.
- **Veri hattı uzunluğu:** 21 MHz piksel saatinde kısa ve eşit uzunlukta kablo önemlidir; uzun jumper kablolarda kayma veya parlayan pikseller görülürse önce `BOARD_LCD_PCLK_HZ` düşürülür, sonra PCLK kenarı denenir (`BOARD_LCD_PCLK_ACTIVE_NEG`).

## CAN

Transceiver (ör. SN65HVD230 veya TJA1051T/3, 3.3 V lojik) henüz bağlanmadı. Önerilen bağlantı:

| Transceiver | ESP32-S3 |
|---|---|
| RXD | GPIO41 (`BOARD_CAN_RX_GPIO`) |
| TXD | GPIO42 (`BOARD_CAN_TX_GPIO`), **araçta bağlanmaz** veya transceiver sessiz (S/Rs) moda alınır |
| VCC | 3.3 V |
| GND | ortak toprak |

Yazılım hattı yalnızca dinler: `BOARD_CAN_TX_ENABLE 0` iken TX pini TWAI denetleyicisine hiç bağlanmaz. Araçta sonlandırma direnci eklenmez (`doc/can.md`).
