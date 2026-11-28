# Açık konular ve riskler

STM32 sürümünden kalan ve hâlâ geçerli olanlar korunmuş, STM32'ye özgü olanlar (LTDC, MPU, DTCM, ST-LINK) çıkarılmıştır. Numaralar yenidir.

## ESP32-S3 portu

| # | Konu | Etki | Ne zaman çözülür |
|---|---|---|---|
| 1 | ESP32-S3 portu derleniyor (debug + release) ama **kartta hiç çalıştırılmadı**. Simülatör aynı uygulamayı, LVGL'i ve aynı yazılım birleştiriciyi çalıştırıyor | Açılışta veya ilk karede beklenmeyen hata çıkabilir (panic → seri portta neden + backtrace) | Karta ilk yüklemede (`doc/todo.md`) |
| 2 | Piksel saati 21 MHz (panel tipik 51.2 MHz, 60 Hz için alt sınır 40.8 MHz). 24.6 Hz tazelemeyi panelin kabul edip etmediği, titreme olup olmadığı bilinmiyor | Titreme / görüntü yok; o zaman saat yükseltilir veya porch'lar kısaltılır (DE modunda th ≥ 1114, tv ≥ 610 → 21 MHz'de ~31 Hz) | İlk görüntüde |
| 3 | PSRAM bant genişliği: piksel saati yükseldikçe LCD_CAM ve CPU PSRAM'i paylaşır; bounce buffer yetişmezse görüntü kayar. ESP-IDF underrun sayacı vermiyor | Kayan / yırtılan görüntü | `BOARD_LCD_PCLK_HZ` adım adım yükseltilerek |
| 4 | DCLK örnekleme kenarı modülde bilinmiyor (IC varsayılanı düşen kenar; yazılım veriyi yükselen kenarda değiştiriyor) | Yanlış kenarda renklerde parlayan pikseller | İlk görüntüde; `BOARD_LCD_PCLK_ACTIVE_NEG 1` denenir |
| 5 | GPIO38 (PCLK) ESP32-S3-DevKitC-1 v1.1'de kart üstü RGB LED'in veri girişine de bağlı | LED rastgele yanar, PCLK hattı yüklenir | Kart sürümüne bakılır; gerekirse LED hattı kesilir veya PCLK GPIO40'a taşınır (`doc/wiring.md`) |
| 6 | CAN transceiver bağlanmadı; RX GPIO41 / TX GPIO42 öneri | CAN kaynağı `BOARD` seçilirse veri gelmez | Transceiver bağlanınca `board_pins.h` + `doc/pinout.md` güncellenir |
| 7 | TWAI sürücüsü (`esp_twai_can.c`) yalnızca derleniyor; tezgah testi yapılmadı | Bit zamanlama / filtre / kesme hatası araçta ilk denemede çıkar | Tezgah testi (`doc/can.md`) |
| 8 | ESP32-S3'te tek TWAI denetleyici var; gövde verisi (kapı, lamba, dış sıcaklık) büyük olasılıkla BH-CAN'de (125k) | İkinci hat için harici denetleyici (MCP2515, SPI) gerekir | Araç kayıtlarından sonra |
| 9 | Tek çerçeve tamponu; birleştirme VSYNC'ten sonra ~15 ms içinde UI penceresine varmazsa yırtılma | Büyük alan değişimlerinde (açılış, test deseni) bir kare yırtılabilir | Kartta `compose ... longest` ölçümüyle; gerekirse çift tampon |
| 10 | Task yığınları ESP32-S3'te Cortex-M ölçümlerinin 1.5 katı + 1 KB (`osal_freertos.c`); ölçülmedi | Fazla veya az yığın | Kartta `stack free min` değerleriyle |
| 11 | Arka ışık ESP32-S3'ten kontrol edilmiyor (sabit akım sürücüsü hep açık) | Açılışta görüntü gelmeden arka ışık yanar (beyaz/gri parlama); karartma yok | Sürücünün EN/PWM girişi bir GPIO'ya bağlanırsa `hal_backlight` (LEDC) yazılır |
| 12 | Kullanıcı Linux'ta `uucp` grubunda değil | Seri porta (`/dev/ttyACM0`) erişim reddedilir, yükleme yapılamaz | `sudo usermod -aG uucp $USER`, oturum yeniden açılır |

## Panel

| # | Konu | Etki | Ne zaman çözülür |
|---|---|---|---|
| 13 | VGH, VGL, AVDD, VCOM pinleri "harici bağlantı yapılmadı" (`doc/pinout.md`); kullanıcı görüntünün çalıştığını bildirdi. Datasheet bu rayları dışarıdan istiyor | Başka bir panel revizyonunda görüntü gelmeyebilir | Panel değişirse üretici dokümanıyla |
| 14 | Datasheet "preliminary" (V0), bazı değerler TBD | Akım tüketimi vb. ölçülerek bulunacak | Kartta |
| 15 | L/R ve U/D seviyeleri modül datasheet'inde yok; IC varsayılanları kullanıldı (L/R yüksek, U/D düşük) | Görüntü ayna / ters çıkabilir, strap değiştirilir | İlk görüntüde |
| 16 | Arka ışık sürücüsünün 19.2 V / 200 mA uygunluğu kullanıcı tarafından doğrulanacak | Yanlış akım LED ömrünü kısaltır | Kullanıcı |
| 17 | Güç sırasında adımlar arası süreler datasheet'te yok; yazılımdaki gecikmeler (reset 10 ms, video→arka ışık 200 ms) temkinli seçim | | Gerekirse ölçülerek |
| 18 | RGB565 bağlantıda her kanalın alt bitleri üst bitlerin kopyası; 65 536 renk | Yumuşak geçişlerde hafif bantlanma | Kabul edildi |

## UI

| # | Konu | Etki | Ne zaman çözülür |
|---|---|---|---|
| 19 | LVGL'de siyah = şeffaf; kenar yumuşatma siyaha doğru soluyor | Açık renkli arka planda yazı kenarında koyu hale; opak siyah çizilemez | Arka plan tasarımında dikkate alınır |
| 20 | UI paleti 6x6x6 küp + gri rampa (STM32'nin 8-bit katmanından); LVGL renkleri en yakın girişe yuvarlanıyor | Renk geçişlerinde bantlanma. ESP32-S3'te RAM sınırı olmadığından UI katmanı RGB565 + color key yapılabilir | Karar: UI tasarımı ilerlerken |
| 21 | Simülatör zamanlama, iki çekirdek, yığın sınırı ve PSRAM bant genişliğini modellemiyor (`doc/simulator.md`) | PC'de akıcı UI kartta yavaş kalabilir | Her UI değişikliği kartta da ölçülür |

## Araç (STM32 sürümünden, değişmedi)

| # | Konu | Etki | Ne zaman çözülür |
|---|---|---|---|
| 22 | Gösterge soketindeki pin çıkışı ve ağlar Tipo servis kılavuzundan bulundu (C-CAN 500k + BH-CAN 125k, ikisi de 120 Ω sonlandırmalı; `doc/vehicle_fiat_egea.md`), ama tek kaynak, model yılı belirsiz | Yanlış pine bağlanma | Araçta multimetre + osiloskopla |
| 23 | Orijinal gösterge sökülürse araç onun mesajlarını bekleyebilir; "asla TX yok" kararı ile çelişir. C-CAN hava yastığı modülüne gösterge soketi üzerinden geçiyor, BH-CAN'in bir sonlandırması göstergenin içinde | Arıza kayıtları, airbag iletişim hatası | Araç kayıtlarından sonra |
| 24 | Kilometre sayacı ve yasal zorunlu göstergeler orijinal göstergede; kilometrenin BCM'de mi IPC'de mi tutulduğu bilinmiyor | Tam değişim yasal / güvenlik sorunu doğurabilir | Araç kayıtlarından sonra |
| 25 | Açık karar: önce orijinal gösterge takılıyken paralel dinleme (önerilen), tam değişim sonraki adım | | |
| 26 | Egea için açık mesaj veritabanı yok; `g_vehicle_fiat_egea` tablosu boş | Gösterge araçta veri gösteremez | Kayıt ve tersine mühendislik |
| 27 | Uygulamanın varsayılan CAN kaynağı çerçeve üreteci ve demo tablosu (`APP_CAN_SOURCE_SIM`, `g_vehicle_demo`) | Araçta uydurma veri gösterir | Araca bağlanırken `app_config.h`: `APP_CAN_SOURCE_BOARD` + `g_vehicle_fiat_egea` |
| 28 | Yol bilgisayarı değerleri (tüketim, menzil, TRIP, yağ sıcaklığı, saat) CAN'de hazır bulunmayabilir | Kart hesaplamalı (TRIP'ler için kalıcı bellek: `storage` bölümü / NVS) | Araç kayıtlarından sonra |
