# CAN

Araç hattı yalnızca **dinlenir**. CAN katmanı araçtan bağımsızdır; araca özgü her şey bir araç tablosundadır (`src/app/vehicles/`). Araç tarafındaki bulgular: `doc/vehicle_fiat_egea.md`.

```
CAN kaynağı (hal_can_t)  ──►  can_rx task  ──►  can_decode + araç tablosu  ──►  vehicle_data  ──►  UI
  TWAI (kart)                     │
  dosya replay (PC simülatörü)    └──►  can_log task  ──►  konsol (candump satırı)  ──►  tools/can_record.py
  çerçeve üreteci (lib)
  Flash replay (lib)
```

## Kaynak seçimi

`src/app/app_config.h`:

| Ayar | Değer | Anlamı |
|---|---|---|
| `APP_CAN_SOURCE` | `APP_CAN_SOURCE_BOARD` | `board_t.can`: kartta TWAI; simülatörde `SIM_CAN_REPLAY` ile verilen log dosyası |
| | `APP_CAN_SOURCE_SIM` (varsayılan) | Çerçeve üreteci: 60 s'lik sürüş döngüsü (hız, devir, vites, sıcaklık, sinyaller), araç tablosuyla kodlanır |
| | `APP_CAN_SOURCE_REPLAY` | Flash'a gömülü candump logu (`APP_CAN_REPLAY_LOG`, CMake), döngüsel |
| `APP_VEHICLE` | `g_vehicle_demo` | Üretecin kullandığı uydurma tablo (gerçek bir araç değil) |
| | `g_vehicle_fiat_egea` | Egea tablosu; mesajlar bulunana kadar boş (çerçeveler alınır ve loglanır, hiçbir şey çözülmez) |
| `APP_CAN_BITRATE` | `0` | 0: araç tablosundaki hız (Egea C-CAN 500 kbit/s) |
| `APP_CAN_LOG` | `0` | 1: her çerçeve konsola candump satırı olarak da yazılır |

Araca bağlanırken: `APP_CAN_SOURCE_BOARD`, `APP_VEHICLE g_vehicle_fiat_egea`, kayıt için `APP_CAN_LOG 1` ve hızlı konsol (aşağıda).

Bütün kaynaklar aynı `hal_can_t` arayüzündedir; uygulama farkı görmez. Yazılım kaynakları (`lib/can_source.h`) filtre ve gönderme desteklemez, her çerçeveyi verir.

## TWAI sürücüsü (ESP32-S3)

`src/hw/esp32s3/esp_twai_can.c`, ESP-IDF'in yeni TWAI sürücüsü (`esp_driver_twai`, `twai_new_node_onchip`). Pinler `board_pins.h`: RX GPIO41, TX GPIO42 (**önerilen, henüz bağlanmadı**, `doc/wiring.md`).

| Konu | Karar |
|---|---|
| Dinleme modu varsayılan | `CAN_MODE_LISTEN_ONLY` = TWAI listen-only: ACK yok, hata çerçevesi yok |
| TX yolu | `BOARD_CAN_TX_ENABLE 0`: TX pini denetleyiciye hiç bağlanmaz (`GPIO_NUM_NC`), `NORMAL` ve `LOOPBACK` modları `STATUS_NOT_SUPPORTED` döner |
| Bit zamanlaması | ESP-IDF hesaplar: istenen hız + örnekleme noktası %87.5 (`sp_permill`). `port/can_timing.h` STM32 bxCAN için yazılmıştı; genel algoritma olarak duruyor ve testli |
| Alım | `on_rx_done` kesmesi çerçeveyi alır, `hal_time_us()` ile zaman damgalar, 64'lük kuyruğa yazar; kuyruk doluysa `rx_overruns` artar |
| Filtre | Tek maske filtresi (`set_filter` indeks 0, `start()`'tan önce); filtre yoksa her çerçeve geçer |
| Durum | `twai_node_get_info`: hata durumu, TEC/REC; bus-off olayları sayılır |

STM32 sürümündeki bxCAN sürücüsünün notları (CMSIS ile yazılmıştı) bu depoda yok; kaynak projede `Core/driver/ports/stm32f767zi_nucleo/hal_can_bxcan.c`.

### Hatta zarar vermeme

| Önlem | Nasıl |
|---|---|
| Dinleme modu varsayılan | `CAN_MODE_LISTEN_ONLY` = TWAI listen-only: ACK yok, hata çerçevesi yok |
| TX pini denetleyiciye verilmez | `BOARD_CAN_TX_ENABLE 0` iken TX `GPIO_NUM_NC`: TWAI'nin TX sinyali hiçbir pine yönlendirilmez. Yazılım hatası olsa bile hatta dominant bit çıkamaz |
| Normal mod derleme zamanında kapalı | `BOARD_CAN_TX_ENABLE 0` (`board_config.h`): `CAN_MODE_NORMAL` ve `CAN_MODE_LOOPBACK` ile `init()` `STATUS_NOT_SUPPORTED` döner. 1 yapılması yalnızca tezgah ağı için; araçta asla |
| Transceiver | Mümkünse sessiz (silent / standby) pini olan transceiver, araçta sessiz moda bağlanır; TXD bağlanmaz |

## Çerçeve logu ve PC'ye akış

### Format: candump log

```
(0000000012.500042) can0 123#DEADBEEF
(0000000012.600000) can0 18FEF100#0102030405060708     29 bit ID: 8 hane
(0000000012.700000) can0 123#R                         remote çerçeve
```

Linux can-utils `candump -l` formatı. Seçilme nedeni: yaygın araçlar doğrudan okur (canplayer, cansniffer, python-can, SavvyCAN, Wireshark'a dönüştürücüler), satır tabanlı olduğu için log satırlarıyla aynı konsolda karışmadan taşınır, insan okuyabilir. ASC (Vector) daha az araçla açılır ve kendi başlığını ister; ikili format daha kısa ama hem araç desteği hem de log metniyle aynı kanalda çerçeveleme sorunu getirir. Biçimlendirici: `lib/can_log.h` (`printf` kullanmaz).

### Kanal: konsol (STM32 sürümünden; ESP32-S3 için aşağıdaki nota bakın)

500 kbit/s hatta en kötü durum: 8 baytlık 11 bit ID'li çerçeve, bit doldurma ile ~125 bit + 3 bit ara → **~4 000 çerçeve/s** (%100 yük). Bir candump satırı ~40 bayt = UART'ta 400 bit.

| Yük | Çerçeve/s | Gereken UART hızı | 115 200 | 921 600 | 2 000 000 |
|---|---|---|---|---|---|
| %30 (tipik C-CAN) | ~1 200 | ~0.5 Mbit/s | Yetmez | Yeter | Yeter |
| %60 | ~2 400 | ~1 Mbit/s | Yetmez | Sınırda | Yeter |
| %100 | ~4 000 | ~1.6 Mbit/s | Yetmez | Yetmez | Yeter |

ESP32-S3: konsol ESP-IDF'in stdout'udur; UART0 (USB-UART köprüsü, `CONFIG_ESP_CONSOLE_UART_BAUDRATE`, varsayılan 115200) ve ikincil olarak dahili USB Serial/JTAG (USB 1.1 tam hız, baud ayarı yok, yoğun CAN logu için tercih edilir). `APP_CONSOLE_BAUDRATE` ESP32-S3'te etkisizdir; UART hızı `idf.py --preset esp32s3-debug menuconfig` ile değiştirilir. Yoğun hatta `log_dropped` artarsa USB Serial/JTAG portu kullanılır.

Kayıt için ayar: `APP_CAN_LOG 1` (`app_config.h`); kayıt dahili USB Serial/JTAG portundan alınır (`/dev/ttyACM*`). Çerçeveler `can_log` task'ında (düşük öncelik) yazılır; konsol yetişemezse çerçeve düşer ve `log_dropped` artar, alım ve çözme hiç beklemez.

### Kayıt ve replay

```
python tools/can_record.py /dev/ttyACM0 -o surus1.log           # kart (pyserial gerekir)
<simülatör> | python tools/can_record.py - -o surus1.log            # simülatör çıktısı

SIM_CAN_REPLAY=surus1.log <simülatör>  # simülatörde aynı logu gerçek zamanlı oynat
                                       # (APP_CAN_SOURCE_BOARD; SIM_CAN_REPLAY_LOOP=0: bir kez)

idf.py --preset esp32s3-debug -DAPP_CAN_REPLAY_LOG=$HOME/loglar/surus1.log build   # kartta Flash'tan oynat
                                       # (APP_CAN_SOURCE_REPLAY; ilk 4000 çerçeve, 24 B/çerçeve)
```

`can_record.py`, `(` ile başlayan satırları dosyaya, diğerlerini ekrana yazar. `tools/can_log2c.py` logu Flash tablosuna çevirir (derlemede otomatik). Depodaki `src/app/assets/demo_drive.log` simülatörün çerçeve üretecinden kaydedildi (21 s, 1055 çerçeve, demo tablosu); Flash replay'in varsayılan girdisidir.

## Sinyal katmanı

- `lib/can_decode.h`: tablo güdümlü çözücü. Bit numaralandırma DBC ile aynı (Intel: LSB, Motorola: MSB, "sawtooth"), değerler bir `.dbc` dosyasından aynen kopyalanabilir. Ölçek, ofset, işaretli değer, "geçersiz" ham değeri, zaman aşımı. `can_decode_check()` tabloyu açılışta denetler (çakışan bit, taşan sinyal, sıfır ölçek, geçersiz ID); bozuk tabloda CAN tarafı hiç başlatılmaz.
- `lib/vehicle_data.h`: araçtan bağımsız sinyal kataloğu (hız, devir, sıcaklık, yakıt, vites, kilometre, lambalar ...) ve son değerler. Her değer zaman damgalı; zaman aşımını geçen değer `STATUS_TIMEOUT` döner, UI onu "--" gösterir.
- Yeni araç: `src/app/vehicles/` altına yeni tablo, `vehicles.h`'a bildirim, `APP_VEHICLE`.

## Donanım notları

- **Transceiver:** 3.3 V beslemeli yüksek hızlı CAN transceiver (SN65HVD230 sınıfı). Egea'nın gösterge soketindeki iki hat da (C-CAN 500k, BH-CAN 125k) 120 Ω sonlandırmalı; bu yüksek hızlı (ISO 11898-2) hat demektir, hataya dayanıklı (ISO 11898-3, TJA1055) transceiver gerekmez. Osiloskopla teyit edilecek (`doc/vehicle_fiat_egea.md`).
- Dinleme modunda transceiver'ın `Rs` / `S` pini "yalnızca dinle" moduna alınabiliyorsa (SN65HVD230'da yok; SN65HVD231/TCAN1042'de standby/silent pinleri var) donanım düzeyinde ikinci bir güvence olur.
- **Sonlandırma direnci eklenmez.** Araç hattı iki ucunda zaten 120 Ω ile sonlandırılmıştır (60 Ω ölçülür). Üçüncü bir 120 Ω hattın empedansını düşürür (40 Ω) ve iletişimi bozabilir. Transceiver kartında 120 Ω varsa (çoğu modülde vardır, ör. "R2" / jumper) araçta **sökülür veya jumper açılır**. Tezgahta (iki düğümlü ağ) iki uçta da 120 Ω gerekir.
- Bağlantı: CAN-H, CAN-L ve **şase** (ortak referans). Stub kablo kısa tutulur (yüksek hızlı CAN için < 30 cm önerilir), bükümlü çift.
- **Transceiver pinleri:** RXD → GPIO41, TXD → GPIO42 (önerilen, `doc/wiring.md`).
- Kartın USB'si PC'ye bağlıyken araç şasesi ile PC şasesi birleşir; dizüstü bataryadan çalıştırılması önerilir.

## Tezgah testi (yapılmadı)

1. Transceiver olmadan: geçici olarak `BOARD_CAN_TX_ENABLE 1` + `CAN_MODE_LOOPBACK` (TWAI self-test + loopback) ile `hal_can_transmit()` → `receive()`. TWAI loopback'te TX pini sürülür: hatta bağlıyken yapılmaz.
2. USB-CAN adaptörü veya ikinci düğüm + iki transceiver + iki uçta 120 Ω: adaptör 500 kbit/s'te gönderir, kart dinleme modunda alır. `rx` sayısı adaptörün gönderdiğiyle karşılaştırılır; dinleme modunda kart ACK vermediği için **ağda ACK veren en az bir başka düğüm olmalıdır** (yoksa gönderici hata çerçevesi üretir ve kart her çerçeveyi tekrar tekrar görür).
3. Yanlış bit hızında `bus=passive`, `rec` yüksek, `rx` 0 görülmeli.
4. Yük testi: adaptör %80+ yükte gönderirken `overrun` ve `log_dropped` sıfır kalmalı (log açıkken USB Serial/JTAG konsolu ile).
