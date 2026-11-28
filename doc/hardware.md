# Donanım

Kart ve panel bilgileri. Panel değerleri HT0700EI02A datasheet'inden (V0 preliminary, 2019-12-23, `doc/HT0700EI02A.pdf`). Bağlantılar: `doc/pinout.md` (kullanıcının kablolaması), özet ve gerekçeler: `doc/wiring.md`.

Bu proje aynı göstergenin STM32F767 (Nucleo-F767ZI) sürümünden taşındı; o sürümün Faz notları `doc/stm32_todo.md` içinde.

## Kart: ESP32-S3-WROOM-1 N16R8

| Özellik | Değer |
|---|---|
| MCU | ESP32-S3, çift çekirdek Xtensa LX7, 240 MHz |
| Dahili RAM | 512 KB SRAM (ESP-IDF'ten sonra uygulamaya ~340 KB DIRAM) |
| PSRAM | 8 MB octal (OPI), 80 MHz; GPIO35–37 modülün içinde kullanılıyor |
| Flash | 16 MB quad (QIO), 80 MHz |
| Ekran çevre birimi | LCD_CAM, paralel RGB (en fazla 16 veri hattı ile RGB565). **Katman, palet, color key yok**: tek bir çerçeve tamponu tarar |
| CAN | TWAI (klasik CAN 2.0), harici transceiver gerekir |
| Konsol | UART0 (geliştirme kartının USB-UART köprüsü) + dahili USB Serial/JTAG (GPIO19/20) |

### Ekran yolu

LCD_CAM, PSRAM'deki 1024 x 600 RGB565 çerçeve tamponunu (1.2 MB) DMA ile tarar. İki "bounce buffer" (dahili RAM, 2 x 10 satır) kullanılır: DMA PSRAM yerine bunları okur, CPU bunları PSRAM'den kesme içinde doldurur. Bu sayede PSRAM bant genişliği CPU ile paylaşılırken görüntü kaymaz.

STM32'deki LTDC'nin donanımda yaptığı iki katmanlı birleştirme (paletler, color key, palet animasyonu) burada yazılımdadır: `src/hw/common/soft_display.c`. Ayrıntı: `doc/display_layers.md`.

Piksel saati: `BOARD_LCD_PCLK_HZ` (`src/port/esp32s3_n16r8/board_config.h`), varsayılan **21 MHz** → 1344 x 635 toplamla ~24.6 Hz tazeleme. Panelin tipik değeri 51.2 MHz (60 Hz); PSRAM'den 16 bit pikselle ESP32-S3'ün güvenli aralığı ~20 MHz civarı. Adım adım yükseltilir (`doc/open_issues.md`).

### Veri hatları: RGB565 → panelin RGB888 girişi

ESP32-S3 16 veri hattı sürer (R5 G6 B5). Panelin her kanalı 8 bit; her kanalın üst bitleri ESP hattına, alt bitleri aynı hatların kopyasına bağlı (RGB565 → RGB888 bit çoğaltma, kablolamada yapıldı). Örnek: R4 (GPIO21) → panel R7 ve R2. Böylece siyah 0x00, beyaz tam 0xFF olur. Tablo: `doc/pinout.md`.

### Sabit bağlı panel pinleri

| Pin | Bağlantı | Anlamı |
|---|---|---|
| MODE | 10 kΩ → 3.3 V | DE modu (sürücü yalnızca DE'ye bakar; HSYNC/VSYNC yine de sürülür) |
| L/R | 10 kΩ → 3.3 V | Yatay tarama yönü (IC varsayılanı) |
| U/D | 10 kΩ → GND | Dikey tarama yönü |
| DITHB | 10 kΩ → 3.3 V | Dithering kapalı |
| RES | GPIO39 + 10 kΩ → 3.3 V | Aktif düşük; yazılım açılışta darbe verir (`power_seq.reset_pulse_ms`) |

### Arka ışık

200 mA sabit akım LED sürücüsü, **sürekli açık**: ESP32-S3'ten kontrol edilmiyor (`board_t.backlight = NULL`; uygulama bunu loglar). Parlaklık kontrolü istenirse sürücünün EN/PWM girişi boş bir GPIO'ya (ör. GPIO40) bağlanıp LEDC ile bir `hal_backlight` sürücüsü yazılır.

## Panel: HT0700EI02A (HTDisplay, datasheet V0 preliminary, 2019-12-23)

| Özellik | Değer |
|---|---|
| Boyut / tip | 7.0", IPS, normalde beyaz |
| Çözünürlük | 1024 x 600 |
| Arayüz | Paralel RGB 24-bit (R/G/B 8'er bit + DCLK, HSYNC, VSYNC, DE) |
| Sürücü IC | EK79001HN + EK73215BCGA |
| Konnektör | 50 pin, 0.5 mm FPC |
| Dokunmatik | Yok |
| Başlatma dizisi | Yok (SPI/I2C yok); strap pinleri ile ayarlanır |
| Strap / kontrol pinleri | MODE (DE/SYNC seçimi), L/R, U/D, DITHB (normalde yüksek), RES (aktif düşük) |
| Lojik besleme | VDD 3.3 V (2.3–3.6 V) |
| Dışarıdan istenen raylar | VGH, VGL, AVDD, VCOM (değerleri modül datasheet'inde **yok**) |
| Arka ışık | 30 LED, 200 mA (180–220) / 19.2 V (16.8–20.4), yaklaşık 3.8 W |
| Zamanlama | DCLK periyodu min 14 ns, setup/hold 5 ns, RST darbe min 50 ns. Porch tablosu **yok** |
| Parlaklık | min 1000 cd/m² |

FPC pin tablosu (datasheet sayfa 9):

| Pin | Sinyal | Pin | Sinyal |
|---|---|---|---|
| 1-2 | LEDA | 37 | DCLK |
| 3-4 | LEDK | 38 | GND |
| 5 | GND | 39 | L/R |
| 6 | VCOM | 40 | U/D |
| 7 | VDD | 41 | VGH |
| 8 | MODE | 42 | VGL |
| 9 | DE | 43 | AVDD |
| 10 | VSYNC | 44 | RES |
| 11 | HSYNC | 45 | NC |
| 12-19 | B7-B0 | 46 | VCOM |
| 20-27 | G7-G0 | 47 | DITHB |
| 28-35 | R7-R0 | 48 | GND |
| 36 | GND | 49-50 | NC |

## Sürücü IC'lerden çıkan değerler

Modül datasheet'inde olmayan değerler sürücü IC datasheet'lerinden alındı: Fitipower EK79001 Rev 1.1 (2013-08-28) ve EK73215BCGA Rev 1.1 (2013-05-30). Bu belgeler "confidential" damgalı olduğu için depoya konmadı; dağıtıcı sayfalarında açık duruyor:

- https://orientdisplay.com/controller-datasheets/fitipower/ek79001-lcd-controller-datasheet/
- https://orientdisplay.com/controller-datasheets/fitipower/ek73215bcga-lcd-controller-datasheet/

Bunlar IC'nin sınırlarıdır. Modülün kendi çalışma noktası (özellikle AVDD ve VCOM) panel üreticisine özgüdür ve HTDisplay'den doğrulanmalıdır.

### Zamanlama (EK79001, bölüm 6.8.2, 1024x600)

| Parametre | Min | Tipik | Maks | Birim |
|---|---|---|---|---|
| DCLK (DE modu, 60 Hz) | 40.8 | 51.2 | 67.2 | MHz |
| DCLK (HV modu, 60 Hz) | 44.9 | 51.2 | 63 | MHz |
| Yatay toplam (th) | 1114 | 1344 | 1400 | DCLK |
| HSYNC darbe genişliği | 1 | - | 140 | DCLK |
| HSYNC back porch (darbe dahil) | 160 | 160 | 160 | DCLK |
| HSYNC front porch | 16 | 160 | 216 | DCLK |
| Dikey toplam (tv) | 610 | 635 | 800 | satır |
| VSYNC darbe genişliği | 1 | - | 20 | satır |
| VSYNC back porch (darbe dahil) | 23 | 23 | 23 | satır |
| VSYNC front porch | 1 | 12 | 127 | satır |
| DCLK periyodu | 14 | - | - | ns |
| Veri / sync / DE setup ve hold | 5 | - | - | ns |
| RSTB darbe genişliği | 50 | - | - | µs |

- HSYNC ve VSYNC negatif polarite, DE aktif yüksek.
- MODE: H = DE modu, L = HSYNC/VSYNC modu.
- Örnekleme kenarı: IC varsayılanı (DCLKPOL = 0) veriyi DCLK'nın **düşen** kenarında alır. Bu pin modül konnektöründe yok; modülde nasıl bağlandığı bilinmiyor, panelde denenecek.
- Reset: aktif düşük, VDD'den en az 1 ms sonra bırakılmalı.
- Modül datasheet'i RST darbesini 50 ns veriyor, IC datasheet'i 50 µs; IC değeri esas alındı.
- Yazılımdaki karşılığı: `src/hw/panels/ht0700ei02a.c`.

### Besleme aralıkları

| Ray | Min | Maks | Kaynak |
|---|---|---|---|
| VDD (lojik) | 2.3 V | 3.6 V | EK79001, tipik 3.3 V |
| AVDD (analog) | 8 V | 13.5 V | EK79001 |
| VGH | 7 V | VGL + 40 V | EK73215 |
| VGL | −10 V | −3 V | EK73215 (VCC 2.3–3.6 V için) |
| VGH − VGL | 15 V | 40 V | EK73215 |
| VCOM | 1 V | AVDD | EK79001 VCOM tampon girişi |

Akımlar: EK79001 lojik tipik 15 mA (maks 25), analog tipik 10 mA (yüksüz); EK73215 VGH/VGL her biri 250 µA altı. Panel yükü bunlara eklenir; bias kartı için AVDD'de 100 mA, VGH/VGL'de 10 mA kapasite fazlasıyla yeter.

Benzer 7" 1024x600 panellerde sık görülen çalışma noktası AVDD ≈ 9.6–10.4 V, VGH ≈ 18 V, VGL ≈ −6 V, VCOM ≈ 3–4 V'tur. Bu değerler bu modülün datasheet'inden **değildir**; başlangıç noktası olarak kullanılabilir ama HTDisplay'den teyit edilmeden kesin sayılmaz.

### Güç sırası (EK79001, bölüm 6.2)

Datasheet sırayı çizimle veriyor, adımlar arası süre vermiyor.

- **Açılış:** VDD → reset bırak → AVDD → VGL → VGH → VCOM → video sinyalleri → birkaç kare sonra arka ışık.
- **Kapanış:** arka ışık → video durur → VGL / VGH → AVDD → VDD. (Kapanıştaki VGL, VGH, AVDD sırası çizimden okundu, çözünürlük düşük.)
- VDD yükselme süresi en fazla 20 ms.
- Lojik besleme yokken giriş sinyali uygulanmaz (modül datasheet'i 10.14).

## Bias besleme çözümü

Gereken: tek girişten (3.3 V veya 5 V) AVDD, VGH, VGL ve ayarlanabilir VCOM üreten, raylara sıralama uygulayan bir kart.

Öneri: TFT bias için tasarlanmış tek entegreli bir kart, örneğin **TPS65150** tabanlı (boost ile AVDD, yük pompalarıyla VGH ve VGL, VCOM tamponu, dahili sıralama; giriş 1.8–6 V). Ayrı ayrı boost modülleriyle kurmak mümkün ama sıralamayı elle çözmek gerekir.

- VCOM bir trimpotla ayarlanır: gri bir test görüntüsünde titreme en aza inene kadar çevrilir.
- `doc/pinout.md` bu pinleri (VGH, VGL, AVDD, VCOM) "harici bağlantı yapılmadı" olarak kaydeder ve kullanıcı görüntünün çalıştığını bildirdi; kullanılan modül revizyonunda bu raylar muhtemelen panel üzerinde üretiliyor. Başka bir panel revizyonunda ayrıca doğrulanmalı (`doc/open_issues.md`).

## Arka ışık

- Yük: 30 LED, 200 mA sabit akım, 19.2 V tipik (16.8–20.4 V), yaklaşık 3.8 W.
- Sürücüden beklenen: en az 21 V çıkabilen, 200 mA'e ayarlı sabit akım boost; tercihen EN ve PWM/DIM girişli.
- Eldeki sürücünün modeli bilinmiyor; akım ayarı ve EN/PWM girişleri kullanıcı tarafından doğrulanacak.

## Besleme bütçesi

| Tüketici | Yaklaşık | Not |
|---|---|---|
| Arka ışık | 5 V'ta 0.9–1 A | 3.8 W çıkış, %80–85 verim |
| Bias kartı (gerekirse) | 5 V'ta 0.1 A altı | |
| Panel lojik (VDD 3.3 V) | 30 mA altı | Geliştirme kartının 3.3 V regülatöründen |
| ESP32-S3 + PSRAM | 3.3 V'ta 100–250 mA | Wi-Fi kapalı; Wi-Fi açılırsa tepe 500 mA |

- Arka ışık sürücüsü harici 5 V kaynaktan (en az 2 A) beslenir, USB'den değil.
- Tüm toprakların ortak olması şart (`doc/pinout.md`: panel GND'leri ESP32-S3 ile ortak).
