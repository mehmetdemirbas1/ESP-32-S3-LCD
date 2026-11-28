# HT0700EI02A ↔ ESP32-S3 RGB565 Bağlantı Şeması

**Panel:** HT0700EI02A, 1024 × 600, 50-pin FPC  
**Denetleyici:** ESP32-S3 (önceki bağlantı planı: ESP32-S3-WROOM-1 N16R8)  
**Görüntü arayüzü:** RGB565 (ESP32-S3, 16 bit) → panel RGB girişleri  
**Durum:** Kullanıcı bağlantıları tamamladığını, kontrol ettiğini ve çalıştığını bildirdi.  

## FPC adaptör numaralandırması

Bu belgedeki **FPC** sütunu panelin değil, kullanılan FPC dönüştürücü kartının üzerinde yazan numarayı ifade eder:

- Panel P1 = adaptör FPC 54
- Panel P50 = adaptör FPC 5
- **FPC adaptör pini = 55 − panel pin numarası**

## Tüm bağlantılar

| FPC (adaptör) | Panel pini | Panel sinyali | ESP32-S3 / Diğer bağlantı |
|---:|---:|---|---|
| 54 | P1 | LEDA | Sabit akımlı LED sürücüsü (+) |
| 53 | P2 | LEDA | Sabit akımlı LED sürücüsü (+) |
| 52 | P3 | LEDK | Sabit akımlı LED sürücüsü (−) |
| 51 | P4 | LEDK | Sabit akımlı LED sürücüsü (−) |
| 50 | P5 | GND | Ortak GND |
| 49 | P6 | VCOM | Bağlantı yapılmadı (mevcut düzene göre) |
| 48 | P7 | VDD | 3.3 V panel lojik beslemesi |
| 47 | P8 | MODE | 3.3 V'a 10 kΩ pull-up |
| 46 | P9 | DE | GPIO47 |
| 45 | P10 | VSYNC | GPIO2 |
| 44 | P11 | HSYNC | GPIO1 |
| 43 | P12 | B7 | GPIO8 (DATA4) |
| 42 | P13 | B6 | GPIO7 (DATA3) |
| 41 | P14 | B5 | GPIO6 (DATA2) |
| 40 | P15 | B4 | GPIO5 (DATA1) |
| 39 | P16 | B3 | GPIO4 (DATA0) |
| 38 | P17 | B2 | GPIO8 (DATA4 kopyası) |
| 37 | P18 | B1 | GPIO7 (DATA3 kopyası) |
| 36 | P19 | B0 | GPIO6 (DATA2 kopyası) |
| 35 | P20 | G7 | GPIO14 (DATA10) |
| 34 | P21 | G6 | GPIO13 (DATA9) |
| 33 | P22 | G5 | GPIO12 (DATA8) |
| 32 | P23 | G4 | GPIO11 (DATA7) |
| 31 | P24 | G3 | GPIO10 (DATA6) |
| 30 | P25 | G2 | GPIO9 (DATA5) |
| 29 | P26 | G1 | GPIO14 (DATA10 kopyası) |
| 28 | P27 | G0 | GPIO13 (DATA9 kopyası) |
| 27 | P28 | R7 | GPIO21 (DATA15) |
| 26 | P29 | R6 | GPIO18 (DATA14) |
| 25 | P30 | R5 | GPIO17 (DATA13) |
| 24 | P31 | R4 | GPIO16 (DATA12) |
| 23 | P32 | R3 | GPIO15 (DATA11) |
| 22 | P33 | R2 | GPIO21 (DATA15 kopyası) |
| 21 | P34 | R1 | GPIO18 (DATA14 kopyası) |
| 20 | P35 | R0 | GPIO17 (DATA13 kopyası) |
| 19 | P36 | GND | Ortak GND |
| 18 | P37 | DCLK / PCLK | GPIO38 |
| 17 | P38 | GND | Ortak GND |
| 16 | P39 | L/R | 3.3 V'a 10 kΩ pull-up |
| 15 | P40 | U/D | GND'ye 10 kΩ pull-down |
| 14 | P41 | VGH | Harici bağlantı yapılmadı (mevcut düzene göre) |
| 13 | P42 | VGL | Harici bağlantı yapılmadı (mevcut düzene göre) |
| 12 | P43 | AVDD | Harici bağlantı yapılmadı (mevcut düzene göre) |
| 11 | P44 | RES | GPIO39; aynı hatta 3.3 V'a 10 kΩ pull-up |
| 10 | P45 | NC | Bağlantı yok |
| 9 | P46 | VCOM | Harici bağlantı yapılmadı (mevcut düzene göre) |
| 8 | P47 | DITHB | 3.3 V'a 10 kΩ pull-up |
| 7 | P48 | GND | Ortak GND |
| 6 | P49 | NC | Bağlantı yok |
| 5 | P50 | NC | Bağlantı yok |

> **Not:** VGH, VGL, AVDD ve VCOM satırları önceki bağlantı planını kayıt altına alır. Bu pinlerin harici besleme gereksinimi panelin kesin üretici dokümanıyla ayrıca doğrulanmalıdır; başka bir panel revizyonuna otomatik uygulanmamalıdır.

## ESP32-S3 GPIO → RGB565 veri sıralaması

| ESP GPIO | ESP RGB565 veri biti | Panel veri hattı / hatları | FPC adaptör pini / pinleri |
|---:|---|---|---|
| GPIO4 | DATA0 / B0 | B3 | 39 |
| GPIO5 | DATA1 / B1 | B4 | 40 |
| GPIO6 | DATA2 / B2 | B5, B0 | 41, 36 |
| GPIO7 | DATA3 / B3 | B6, B1 | 42, 37 |
| GPIO8 | DATA4 / B4 | B7, B2 | 43, 38 |
| GPIO9 | DATA5 / G0 | G2 | 30 |
| GPIO10 | DATA6 / G1 | G3 | 31 |
| GPIO11 | DATA7 / G2 | G4 | 32 |
| GPIO12 | DATA8 / G3 | G5 | 33 |
| GPIO13 | DATA9 / G4 | G6, G0 | 34, 28 |
| GPIO14 | DATA10 / G5 | G7, G1 | 35, 29 |
| GPIO15 | DATA11 / R0 | R3 | 23 |
| GPIO16 | DATA12 / R1 | R4 | 24 |
| GPIO17 | DATA13 / R2 | R5, R0 | 25, 20 |
| GPIO18 | DATA14 / R3 | R6, R1 | 26, 21 |
| GPIO21 | DATA15 / R4 | R7, R2 | 27, 22 |

**Önemli:** Bir GPIO'nun birden fazla panel renk girişine bağlanması RGB565 → RGB888 bit çoğaltması içindir. Bunlar farklı ESP GPIO'ları değil, aynı sinyalin fiziksel olarak dallandırılmış bağlantılarıdır.

## Kontrol / güç bağlantıları — kısa özet

| İşlev | FPC adaptör | Bağlantı |
|---|---|---|
| DE | 46 | GPIO47 |
| VSYNC | 45 | GPIO2 |
| HSYNC | 44 | GPIO1 |
| PCLK / DCLK | 18 | GPIO38 |
| RESET | 11 | GPIO39 + 10 kΩ pull-up → 3.3 V |
| MODE | 47 | 10 kΩ pull-up → 3.3 V |
| L/R | 16 | 10 kΩ pull-up → 3.3 V |
| U/D | 15 | 10 kΩ pull-down → GND |
| DITHB | 8 | 10 kΩ pull-up → 3.3 V |
| Panel VDD | 48 | Regüle 3.3 V |
| Panel GND | 50, 19, 17, 7 | ESP32-S3 ile ortak GND |
| LEDA (+) | 54, 53 | LED sabit akım sürücüsü (+) |
| LEDK (−) | 52, 51 | LED sabit akım sürücüsü (−) |

### RESET hattı (FPC 11, panel P44)

```text
                +3.3 V
                   |
                 [10 kΩ]
                   |
ESP32-S3 GPIO39 ---+--- FPC 11 (Panel P44 / RES)
```

10 kΩ direnç GPIO39 ile RES arasına **seri değil**, ortak düğümden 3.3 V'a **pull-up** olarak bağlanır. RES aktif düşüktür (LOW = reset).

## LED arka aydınlatma

- LED sürücüsü: **200 mA sabit akım (CC)** hedefi.
- LED dizisinin tipik çalışma gerilimi: yaklaşık **19.2 V** (LED akımı ve sıcaklıkla değişir).
- 19 V sabit voltaj kaynağı, akım sınırlaması olmayan bir çıkışsa LED uçlarına doğrudan bağlanmamalıdır.

## ESP-IDF RGB veri GPIO dizisi

```c
.data_gpio_nums = {
    4,  5,  6,  7,
    8,  9, 10, 11,
   12, 13, 14, 15,
   16, 17, 18, 21
},
.pclk_gpio_num  = 38,
.hsync_gpio_num = 1,
.vsync_gpio_num = 2,
.de_gpio_num    = 47,
```

> Bu yalnızca sinyal pin eşleşmesidir. PCLK frekansı, sync polariteleri, porch/senkronizasyon zamanlamaları ve reset sırası ayrıca panel zamanlama verilerine göre ayarlanmalıdır. PSRAM'li ESP32-S3 sürümü ve gerçek geliştirme kartı üzerinde GPIO erişilebilirliği kontrol edilmelidir.
