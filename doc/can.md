# CAN

Araç hattı yalnızca **dinlenir**. CAN katmanı araçtan bağımsızdır; araca özgü her şey bir araç tablosundadır (`Core/app/vehicles/`). Araç tarafındaki bulgular: `docs/vehicle_fiat_egea.md`.

```
CAN kaynağı (hal_can_t)  ──►  can_rx task  ──►  can_decode + araç tablosu  ──►  vehicle_data  ──►  UI
  bxCAN (kart)                    │
  dosya replay (PC simülatörü)    └──►  can_log task  ──►  konsol (candump satırı)  ──►  tools/can_record.py
  çerçeve üreteci (lib)
  Flash replay (lib)
```

## Kaynak seçimi

`Core/app/app_config.h`:

| Ayar | Değer | Anlamı |
|---|---|---|
| `APP_CAN_SOURCE` | `APP_CAN_SOURCE_BOARD` | `board_t.can`: kartta bxCAN; simülatörde `SIM_CAN_REPLAY` ile verilen log dosyası |
| | `APP_CAN_SOURCE_SIM` (varsayılan) | Çerçeve üreteci: 60 s'lik sürüş döngüsü (hız, devir, vites, sıcaklık, sinyaller), araç tablosuyla kodlanır |
| | `APP_CAN_SOURCE_REPLAY` | Flash'a gömülü candump logu (`APP_CAN_REPLAY_LOG`, CMake), döngüsel |
| `APP_VEHICLE` | `g_vehicle_demo` | Üretecin kullandığı uydurma tablo (gerçek bir araç değil) |
| | `g_vehicle_fiat_egea` | Egea tablosu; mesajlar bulunana kadar boş (çerçeveler alınır ve loglanır, hiçbir şey çözülmez) |
| `APP_CAN_BITRATE` | `0` | 0: araç tablosundaki hız (Egea C-CAN 500 kbit/s) |
| `APP_CAN_LOG` | `0` | 1: her çerçeve konsola candump satırı olarak da yazılır |

Araca bağlanırken: `APP_CAN_SOURCE_BOARD`, `APP_VEHICLE g_vehicle_fiat_egea`, kayıt için `APP_CAN_LOG 1` ve hızlı konsol (aşağıda).

Bütün kaynaklar aynı `hal_can_t` arayüzündedir; uygulama farkı görmez. Yazılım kaynakları (`lib/can_source.h`) filtre ve gönderme desteklemez, her çerçeveyi verir.

## bxCAN sürücüsü

`Core/driver/ports/stm32f767zi_nucleo/hal_can_bxcan.c`. CAN1, PD0 (RX) / PD1 (TX), AF9. ST HAL CAN modülü kullanılmadı (depoda yok, `Drivers/` değiştirilmiyor); sürücü CMSIS register tanımlarıyla yazıldı.

### Hatta zarar vermeme

| Önlem | Nasıl |
|---|---|
| Dinleme modu varsayılan | `CAN_MODE_LISTEN_ONLY` = bxCAN silent modu: ACK yok, hata çerçevesi yok |
| TX pini denetleyiciye verilmez | Dinleme ve loopback modunda PD1 AF olarak değil, **GPIO çıkış, lojik 1 (resesif)** olarak kurulur. Register'a yanlış bir değer yazılsa bile hatta dominant bit çıkamaz |
| Normal mod derleme zamanında kapalı | `BOARD_CAN_TX_ENABLE 0` (`board_config.h`): `CAN_MODE_NORMAL` ile `init()` `STATUS_NOT_SUPPORTED` döner. 1 yapılması yalnızca tezgah ağı için; araçta asla |
| Loopback | Silent + loopback: gönderilen çerçeve alıcıya döner, pinlere hiçbir şey çıkmaz. Tezgahta transceiver olmadan sürücü testi için |

### Bit zamanlaması

`driver/can_timing.h` (donanımdan bağımsız, birim testli): denetleyici saatinden ve register sınırlarından prescaler / TSEG1 / TSEG2 / SJW seçer. Öncelik: bit hızı hatası en küçük, örnekleme noktası %87.5'e (CiA önerisi) en yakın, bit başına en çok tq. Hedefe ±%1.5 içindeki örnekleme noktaları eşit sayılır; böylece daha çok tq (daha büyük SJW, daha iyi yeniden senkron) kazanır: 50k'da tam %87.5 veren 8 tq yerine %88.9 veren 18 tq seçilir. %0.5'ten büyük hız hatası kabul edilmez.

CAN1 saati APB1 = 54 MHz:

| Bit hızı | Prescaler | tq/bit | TSEG1 | TSEG2 | SJW | Örnekleme |
|---|---|---|---|---|---|---|
| 50 kbit/s | 60 | 18 | 15 | 2 | 2 | %88.9 |
| 125 kbit/s | 24 | 18 | 15 | 2 | 2 | %88.9 |
| 250 kbit/s | 12 | 18 | 15 | 2 | 2 | %88.9 |
| 500 kbit/s | 6 | 18 | 15 | 2 | 2 | %88.9 |
| 1 Mbit/s | 3 | 18 | 15 | 2 | 2 | %88.9 |

Hepsi tam bölünüyor (hata 0). 18 tq ile %87.5'e en yakın nokta 16/18.

### Alım

- Tüm kabul edilen çerçeveler FIFO 0'a gider. `CAN1_RX0` kesmesi (öncelik 5, `BOARD_IRQ_PRIO_CAN`) çerçeveyi `hal_time_us()` ile damgalar ve `osal` kuyruğuna kopyalar (64 çerçeve, `BOARD_CAN_RX_QUEUE_LENGTH`). `receive()` bu kuyruktan okur.
- **Taşma sayacı (`rx_overruns`):** donanım FIFO'su doluyken gelen çerçeve (FOVR) ve kuyruk doluyken düşen çerçeve.
- **Filtre:** başlangıçta her şeyi kabul eden tek banka. İlk `set_filter()` çağrısı onu kaldırır; 14 banka (0–13), 32 bit maske modu, ID tipi (11/29 bit) her zaman karşılaştırılır. Uygulama şu an filtre kurmaz: tersine mühendislik için bütün trafik loglanır.
- **Hata durumu:** `get_status()` ESR'den durum (active / warning / passive / bus-off), TEC, REC okur. Bus-off olayları `CAN1_SCE` kesmesinde sayılır; otomatik bus-off kurtarma (ABOM) açık. Dinleme modunda TEC artmaz, bus-off olmaz; yanlış bit hızında **REC hızla yükselir ve durum `passive` olur**, `rx` 0 kalır. Bit hızı tahmini için bu yeterli bir işarettir.
- Hata ayıklayıcı çekirdeği durdurunca alım da durur (`DBF`).
- `start()`, denetleyicinin hatta 11 resesif bit görmesini bekler; RX pini pull-up'lı olduğu için transceiver takılı değilken de hemen tamamlanır. Hat sürekli dominant ise `STATUS_TIMEOUT` döner (kablolama / transceiver hatası).

`monitor` task'ı 5 saniyede bir yazar:

```
can: rx 50 frames/s (total 250) overrun=0 bus=active tec=0 rec=0 bus_off=0 log_dropped=0
```

## Çerçeve logu ve PC'ye akış

### Format: candump log

```
(0000000012.500042) can0 123#DEADBEEF
(0000000012.600000) can0 18FEF100#0102030405060708     29 bit ID: 8 hane
(0000000012.700000) can0 123#R                         remote çerçeve
```

Linux can-utils `candump -l` formatı. Seçilme nedeni: yaygın araçlar doğrudan okur (canplayer, cansniffer, python-can, SavvyCAN, Wireshark'a dönüştürücüler), satır tabanlı olduğu için log satırlarıyla aynı konsolda karışmadan taşınır, insan okuyabilir. ASC (Vector) daha az araçla açılır ve kendi başlığını ister; ikili format daha kısa ama hem araç desteği hem de log metniyle aynı kanalda çerçeveleme sorunu getirir. Biçimlendirici: `lib/can_log.h` (`printf` kullanmaz).

### Kanal: konsol UART'ı (ST-LINK sanal seri port), 2 Mbaud

500 kbit/s hatta en kötü durum: 8 baytlık 11 bit ID'li çerçeve, bit doldurma ile ~125 bit + 3 bit ara → **~4 000 çerçeve/s** (%100 yük). Bir candump satırı ~40 bayt = UART'ta 400 bit.

| Yük | Çerçeve/s | Gereken UART hızı | 115 200 | 921 600 | 2 000 000 |
|---|---|---|---|---|---|
| %30 (tipik C-CAN) | ~1 200 | ~0.5 Mbit/s | Yetmez | Yeter | Yeter |
| %60 | ~2 400 | ~1 Mbit/s | Yetmez | Sınırda | Yeter |
| %100 | ~4 000 | ~1.6 Mbit/s | Yetmez | Yetmez | Yeter |

Karar: **USART3 @ 2 Mbaud** (APB1 54 MHz / 27, tam). USB CDC (kartın kullanıcı USB'si, 12 Mbit/s) şimdilik gerekmiyor: USB yığını, ikinci kablo ve ek RAM ister. Ölçümde `log_dropped` artarsa ona geçilir. Açık nokta: ST-LINK/V2-1 sanal seri portunun 2 Mbaud'u taşıdığı kartta doğrulanmadı (`docs/open_issues.md`).

Kayıt için ayarlar: `APP_CAN_LOG 1`, `APP_CONSOLE_BAUDRATE 2000000u` (`app_config.h`); yoğun hatta `BOARD_CONSOLE_TX_BUFFER` 4096'ya çıkarılabilir. Çerçeveler `can_log` task'ında (düşük öncelik) yazılır; konsol yetişemezse çerçeve düşer ve `log_dropped` artar, alım ve çözme hiç beklemez.

### Kayıt ve replay

```
python tools/can_record.py COM5 --baud 2000000 -o surus1.log      # kart (pyserial gerekir)
<simülatör> | python tools/can_record.py - -o surus1.log            # simülatör çıktısı

set SIM_CAN_REPLAY=surus1.log        # simülatörde aynı logu gerçek zamanlı oynat
                                     # (APP_CAN_SOURCE_BOARD; SIM_CAN_REPLAY_LOOP=0: bir kez)

cmake --preset stm32-debug -DAPP_CAN_REPLAY_LOG=D:/loglar/surus1.log   # kartta Flash'tan oynat
                                     # (APP_CAN_SOURCE_REPLAY; ilk 4000 çerçeve, 24 B/çerçeve)
```

`can_record.py`, `(` ile başlayan satırları dosyaya, diğerlerini ekrana yazar. `tools/can_log2c.py` logu Flash tablosuna çevirir (derlemede otomatik). Depodaki `Core/app/assets/demo_drive.log` simülatörün çerçeve üretecinden kaydedildi (21 s, 1055 çerçeve, demo tablosu); Flash replay'in varsayılan girdisidir.

## Sinyal katmanı

- `lib/can_decode.h`: tablo güdümlü çözücü. Bit numaralandırma DBC ile aynı (Intel: LSB, Motorola: MSB, "sawtooth"), değerler bir `.dbc` dosyasından aynen kopyalanabilir. Ölçek, ofset, işaretli değer, "geçersiz" ham değeri, zaman aşımı. `can_decode_check()` tabloyu açılışta denetler (çakışan bit, taşan sinyal, sıfır ölçek, geçersiz ID); bozuk tabloda CAN tarafı hiç başlatılmaz.
- `lib/vehicle_data.h`: araçtan bağımsız sinyal kataloğu (hız, devir, sıcaklık, yakıt, vites, kilometre, lambalar ...) ve son değerler. Her değer zaman damgalı; zaman aşımını geçen değer `STATUS_TIMEOUT` döner, UI onu "--" gösterir.
- Yeni araç: `Core/app/vehicles/` altına yeni tablo, `vehicles.h`'a bildirim, `APP_VEHICLE`.

## Donanım notları

- **Transceiver:** 3.3 V beslemeli yüksek hızlı CAN transceiver (SN65HVD230 sınıfı). Egea'nın gösterge soketindeki iki hat da (C-CAN 500k, BH-CAN 125k) 120 Ω sonlandırmalı; bu yüksek hızlı (ISO 11898-2) hat demektir, hataya dayanıklı (ISO 11898-3, TJA1055) transceiver gerekmez. Osiloskopla teyit edilecek (`docs/vehicle_fiat_egea.md`).
- Dinleme modunda transceiver'ın `Rs` / `S` pini "yalnızca dinle" moduna alınabiliyorsa (SN65HVD230'da yok; SN65HVD231/TCAN1042'de standby/silent pinleri var) donanım düzeyinde ikinci bir güvence olur.
- **Sonlandırma direnci eklenmez.** Araç hattı iki ucunda zaten 120 Ω ile sonlandırılmıştır (60 Ω ölçülür). Üçüncü bir 120 Ω hattın empedansını düşürür (40 Ω) ve iletişimi bozabilir. Transceiver kartında 120 Ω varsa (çoğu modülde vardır, ör. "R2" / jumper) araçta **sökülür veya jumper açılır**. Tezgahta (iki düğümlü ağ) iki uçta da 120 Ω gerekir.
- Bağlantı: CAN-H, CAN-L ve **şase** (ortak referans). Stub kablo kısa tutulur (yüksek hızlı CAN için < 30 cm önerilir), bükümlü çift.
- Kartın USB'si PC'ye bağlıyken araç şasesi ile PC şasesi birleşir; dizüstü bataryadan çalıştırılması önerilir.

## Tezgah testi (yapılmadı)

1. Transceiver olmadan: `CAN_MODE_LOOPBACK` ile `hal_can_transmit()` → `receive()` (pinlere çıkmaz).
2. USB-CAN adaptörü veya ikinci düğüm + iki transceiver + iki uçta 120 Ω: adaptör 500 kbit/s'te gönderir, kart dinleme modunda alır. `rx` sayısı adaptörün gönderdiğiyle karşılaştırılır; dinleme modunda kart ACK vermediği için **ağda ACK veren en az bir başka düğüm olmalıdır** (yoksa gönderici hata çerçevesi üretir ve kart her çerçeveyi tekrar tekrar görür).
3. Yanlış bit hızında `bus=passive`, `rec` yüksek, `rx` 0 görülmeli.
4. Yük testi: adaptör %80+ yükte gönderirken `overrun` ve `log_dropped` sıfır kalmalı (log açıkken 2 Mbaud ile).
