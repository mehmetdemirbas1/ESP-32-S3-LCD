# Bağlantı tablosu

Panel FPC (50 pin, 0.5 mm) ↔ NUCLEO-F767ZI. Yazılımdaki karşılığı `Core/driver/ports/stm32f767zi_nucleo/board_pins.h`; ikisi birlikte güncellenir.

Kaynaklar: panel pinleri HT0700EI02A datasheet'i sayfa 9; MCU pin işlevleri STM32F767ZITx (LQFP144) alternatif fonksiyon haritası; konnektör konumları ve lehim köprüleri UM1974 Rev 7 (Tablo 10, 11, 12, 21).

## Video sinyalleri

Morpho konnektörleri CN11 ve CN12, kartın iki yanındaki 2x35'lik başlıklardır.

| Panel pin | Sinyal | MCU pin | AF | Morpho | Not |
|---|---|---|---|---|---|
| 35 | R0 | PG13 | AF14 | CN11-68 | Ethernet PHY TXD0'a bağlı (SB182) |
| 34 | R1 | PA2 | AF14 | CN12-35 | Ethernet PHY MDIO'ya bağlı (SB160) |
| 33 | R2 | PC10 | AF14 | CN11-1 | |
| 32 | R3 | PB0 | AF9 | CN11-34 | LD1 yeşil LED'e bağlı (SB120) |
| 31 | R4 | PA5 | AF14 | CN12-11 | |
| 30 | R5 | PC0 | AF14 | CN11-38 | |
| 29 | R6 | PB1 | AF9 | CN12-24 | |
| 28 | R7 | PE15 | AF14 | CN12-53 | |
| 27 | G0 | PE5 | AF14 | CN11-50 | |
| 26 | G1 | PE6 | AF14 | CN11-62 | |
| 25 | G2 | PA6 | AF14 | CN12-13 | |
| 24 | G3 | PE11 | AF14 | CN12-56 | |
| 23 | G4 | PB10 | AF14 | CN12-25 | |
| 22 | G5 | PB11 | AF14 | CN12-18 | |
| 21 | G6 | PC7 | AF14 | CN12-19 | |
| 20 | G7 | PD3 | AF14 | CN11-40 | |
| 19 | B0 | PE4 | AF14 | CN11-48 | |
| 18 | B1 | PG12 | AF14 | CN11-65 | |
| 17 | B2 | PD6 | AF14 | CN11-43 | |
| 16 | B3 | PD10 | AF14 | CN12-65 | |
| 15 | B4 | PE12 | AF14 | CN12-49 | |
| 14 | B5 | PA3 | AF14 | CN12-37 | |
| 13 | B6 | PB8 | AF14 | CN12-3 | |
| 12 | B7 | PB9 | AF14 | CN12-5 | |
| 37 | DCLK | PE14 | AF14 | CN12-51 | En kısa kablo; yanına toprak dönüşü |
| 11 | HSYNC | PC6 | AF14 | CN12-4 | |
| 10 | VSYNC | PA4 | AF14 | CN11-32 | |
| 9 | DE | PE13 | AF14 | CN12-55 | |

Panel pin sırası datasheet'te "12-19: B7-B0" biçiminde verildiği için pin 12 = B7, pin 19 = B0 alındı (G ve R için de aynı). İlk görüntüde renk kanallarında bit sırası ters görünürse buradan düzeltilir.

24 bitin tamamı bağlanabiliyor; LQFP144'te R0, R1, R3, G2, G4, G5, G6, B5, B6, B7, HSYNC ve VSYNC için tek pin seçeneği var, bu yüzden aşağıdaki çakışmalar kaçınılmaz.

## Lehim köprüleri

| Köprü | Varsayılan | Etkilenen | Öneri |
|---|---|---|---|
| SB182 | ON | PG13 (R0) Ethernet PHY TXD0 girişine gider | Aç. Açılmazsa PHY girişi olduğu için çakışma olmaz ama hatta saplama kalır |
| SB160 | ON | PA2 (R1) Ethernet PHY MDIO'ya gider | Aç |
| SB120 | ON | PB0 (R3) LD1 LED'ine gider | Aç (LED yükü kenarı yavaşlatır; açılmazsa LD1 görüntüyle birlikte yanıp söner) |
| SB13 | ON | PA1: PHY 50 MHz saat çıkışı | Dokunma; PA1 kullanılmıyor |
| SB5, SB6 | ON | PD8/PD9 ST-LINK sanal seri port | Dokunma; konsol bunu kullanıyor |

Ethernet bu projede kullanılmıyor. USB OTG pinleri (PA8–PA12, PG6, PG7) haritada yok, köprülerine dokunulmaz.

İlk denemeler köprüler açılmadan da yapılabilir; görüntüde R0/R1/R3 kaynaklı bozulma olursa ilk bakılacak yer burasıdır.

## Panel kontrol ve sabit seviyeler

| Panel pin | Sinyal | Bağlantı | Not |
|---|---|---|---|
| 44 | RES | PD11 (CN12-45), GPIO çıkış | Aktif düşük. Darbe en az 50 µs; VDD geldikten en az 1 ms sonra bırakılır |
| 8 | MODE | 3.3 V | H = DE modu (HSYNC/VSYNC yine de sürülüyor) |
| 39 | L/R | 3.3 V | Sürücü IC'de "normalde yüksek". Görüntü yatay ters çıkarsa GND'ye al |
| 40 | U/D | GND | Sürücü IC'de "normalde düşük". Görüntü dikey ters çıkarsa 3.3 V'a al |
| 47 | DITHB | 3.3 V | Modül datasheet'i: normalde yüksek |
| 45, 49, 50 | NC | Boş | |

L/R ve U/D için modül datasheet'i seviye vermiyor; yukarıdaki değerler sürücü IC'nin varsayılanları, panelde denenerek kesinleşecek.

## Besleme

| Panel pin | Sinyal | Kaynak | Değer |
|---|---|---|---|
| 7 | VDD | Nucleo +3.3 V (CN11-16) | 3.3 V (2.3–3.6 V) |
| 5, 36, 38, 48 | GND | Nucleo GND + bias kartı GND + arka ışık GND | Hepsi ortak; dördü de bağlanır |
| 43 | AVDD | Bias kartı | 8–13.5 V aralığında, modüle özgü değer üreticiden doğrulanacak |
| 41 | VGH | Bias kartı | 7 V ile VGL+40 V arası |
| 42 | VGL | Bias kartı | −10 V ile −3 V arası; VGH−VGL 15–40 V |
| 6, 46 | VCOM | Bias kartı, trimpotla ayarlı | 1 V ile AVDD arası; titreme en aza inene kadar ayarlanır |
| 1, 2 | LEDA | Arka ışık sürücüsü + | 19.2 V tipik (16.8–20.4 V) |
| 3, 4 | LEDK | Arka ışık sürücüsü − | 200 mA sabit akım (180–220 mA) |

Ayrıntı ve güç sırası: `docs/hardware.md`.

## Arka ışık ve CAN

| Sinyal | MCU pin | AF | Morpho | Not |
|---|---|---|---|---|
| Arka ışık EN | PD12 | GPIO | CN12-43 | Sürücüde EN girişi varsa |
| Arka ışık PWM | PD13 | AF2 (TIM4_CH2) | CN12-41 | Sürücüde PWM/DIM girişi varsa |
| CAN1_RX | PD0 | AF9 | CN11-57 | Transceiver RXD |
| CAN1_TX | PD1 | AF9 | CN11-55 | Transceiver TXD (yalnızca dinlemede kullanılmaz) |
| Konsol TX | PD8 | AF7 (USART3) | ST-LINK | Kablolama gerekmez |
| Konsol RX | PD9 | AF7 (USART3) | ST-LINK | Kablolama gerekmez |

## Kablolama kuralları

- Jumper'lar olabildiğince kısa ve eşit boyda (hedef 10 cm altı). 51 MHz piksel saatinde uzun kablo görüntüyü bozar.
- DCLK'nın hemen yanından bir toprak kablosu götür; panelin dört GND pininin hepsini bağla.
- DCLK'ya seri 22–33 Ω direnç eklemek çınlamayı azaltır (breakout üzerinde yer varsa).
- Güç verilmeden önce lojik sinyaller sürülmez: panel VDD yokken LTDC çıkışları kapalı kalmalı.
- Önce düşük piksel saatiyle (yaklaşık 25 MHz, ~30 Hz) görüntü al, sonra kademeli artır.
