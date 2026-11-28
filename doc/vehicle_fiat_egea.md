# Fiat Egea 2022: araç tarafı

Fiat Egea 1.3 Multijet 2022 = Avrupa'daki Fiat Tipo (proje 356), Tofaş Bursa üretimi. Erişim noktası: gösterge paneli (IPC) soketi.

Bu sayfa masa başı araştırmanın sonucudur (Kasım 2026). **Hiçbiri araçta doğrulanmadı.** Güven: **[Ç]** birden çok kaynak, **[T]** tek kaynak, **[Ç-Ç]** çıkarım.

Ana kaynak: ManualsLib'deki bir Fiat Tipo teknik / servis kılavuzu kopyası (model yılı yazmıyor, makyaj öncesi; 2022 Egea ve 7" TFT gösterge farklı olabilir).

## Gösterge soketi pin çıkışı [T]

Kaynak: https://manualslib.mx/manual/417778/Fiat-Tipo.html?page=214 (İspanyolcası `?page=437`, aynı belge).

| Pin | İşlev |
|---|---|
| 1 | Şase |
| 2 | KL30, sürekli +12 V (sigorta F53) |
| 3 | KL15, kontak +12 V (F37) |
| 5 / 6 | BH-CAN L / H |
| 7 | IPC ve CAF besleme referansı (F51) |
| 8 | IPC far seviye ayarı için KL15 (F51) |
| 11 / 13 | C-CAN L / H, "IN": teşhis soketinden (DLC) IPC'ye |
| 12 / 14 | C-CAN L / H, "OUT": IPC'den hava yastığı modülüne (ORC) |
| 15 / 16 | CAF+ / CAF−: far seviye ayar motoruna (LSS) komut ve şase |
| 4, 9, 10, 17, 18 | Boş |

- 18 pinli. Konnektör tipi / parça numarası ve kablo renkleri bulunamadı.
- Metin çıkarımında numara–işlev eşleşmesi açıkça verilmiyor: **pinler bağlanmadan önce ölçülerek doğrulanmalı** (KL30/KL15/şase multimetreyle, CAN çiftleri osiloskopla).
- **Göstergeye kablolu sensör girişi yok** (yakıt şamandırası, yağ basıncı, fren hidroliği, el freni): bütün gösterge verisi CAN'den geliyor. [T, pin listesinden]

## Ağlar [T]

Kaynak: aynı kılavuz, `?page=171`–`173`; ABD FCA bülteni aynı yapıyı tarif ediyor: https://static.nhtsa.gov/odi/tsbs/2020/MC-10175684-9999.pdf

| Ağ | Hız | Üzerindekiler | Sonlandırma |
|---|---|---|---|
| C-CAN (CAN-C1) | 500 kbit/s | BCM, IPC, ORC (airbag), ECM (motor), ABS, EPS, TCM/DCT, park sensörü | BCM ve ECM içinde 120 Ω |
| BH-CAN | 125 kbit/s | IPC, radyo/Uconnect, klima, BCM, ek ısıtıcı, telematik | BCM ve **IPC** içinde 120 Ω |

- Ağ geçidi: BCM (Delphi), C-CAN ↔ BH-CAN ↔ LIN. [T] https://manualslib.es/manual/417778/Fiat-Tipo.html?page=127
- **Fiziksel katman yüksek hızlı CAN (ISO 11898-2)** [Ç-Ç, güçlü]: iki ağın da uçlarında 120 Ω var (hataya dayanıklı ISO 11898-3 böyle sonlandırılmaz); MultiECUScan'in "125 kbps BH-CAN" adaptörü aracın OBD 3/11 pinlerini standart yüksek hızlı pinlere bağlıyor. Yani SN65HVD230 sınıfı transceiver iki hatta da çalışır; TJA1055 gerekmez. Eski Fiat'lardaki (Grande Punto, 500 dönemi) 50 kbit/s hataya dayanıklı B-CAN bu araçta yok.
- Sonuç: gösterge soketinde **iki hat birden** var: hız, devir, sıcaklık gibi motor verisi C-CAN'de (500k, ilk hedef); kapı, lamba, dış sıcaklık gibi gövde verisi büyük olasılıkla BH-CAN'de. Kartta tek CAN denetleyici kullanılıyor (CAN1); BH-CAN gerekirse CAN2 (aday pinler PB12/PB13 veya PB5/PB6; kart üstü çakışmalar kontrol edilecek) ve ikinci bir transceiver eklenir.

## Mesaj veritabanı

**Egea / Tipo için yayımlanmış bir DBC veya ID tablosu bulunamadı.** GitHub'da arama sonuçsuz; opendbc'de FCA küçük araç dosyası yok; iDoka listesi yalnızca Fiat 500/500L (eski mimari); fmntf/fiatcan Doblò 263 / Blue&Me dönemi. FiatForum'da bir Tipo 1.4 sahibi 8–10 mesaj çözdüğünü ama paylaşmadığını, Grande Punto ID'lerinin Tipo'ya "benzemediğini" yazmış: https://www.fiatforum.com/threads/obd2-broadcast-and-request-message-on-fiat-tipo-1-4-16v.508300

Mesajlar kendi kayıtlarımızdan çözülecek (Faz 11). Hipotez olarak denenebilecek en yakın açık tablo **Jeep Wrangler JL**'ye ait (Fiat değil, FCA). Tipo için doğrulanmamış:
https://docs.google.com/spreadsheets/d/16ypMADKinBBnH1pOY4-gMmVRjeR85fYplpV12aCHJC4

| Sinyal | ID | Ağ (JL) | Düzen |
|---|---|---|---|
| Motor devri | 0x322 | CAN-IHS | bayt 0–1, big endian |
| Araç hızı | 0x322 | CAN-IHS | bayt 2–3, mph × 200 |
| Motor devri | 0x0B5 | CAN-C | bayt 2–3 |
| Soğutma suyu | 0x127 | CAN-C | bayt 1, °C = değer − 40 |
| Yakıt seviyesi | 0x27A | CAN-C | bayt 1 (kaynağında da doğrulanmamış) |
| Kilometre | 0x3D2 | CAN-IHS | 3 bayt, 0.1 km |
| Sinyaller / farlar | 0x291 | CAN-C | bit alanları |
| Kapılar | 0x2FA | CAN-IHS | bayt 0 bit maskesi |
| Emniyet kemeri | 0x2F3 | CAN-IHS | bayt 0 |

JL'nin CAN-IHS'i de 125 kbit/s; bu, ortak bir FCA düzenine işaret olabilir ama kanıt değil. Kayıt alınınca bu ID'ler ilk bakılacak yerler.

## Çözme yöntemi (plan)

1. Kontak açık, motor kapalı, araç duruyor: 30 s kayıt (taban çizgisi, hangi ID'ler var, periyotları).
2. Tek tek eylem: sol sinyal, sağ sinyal, kısa/uzun far, kapı aç/kapa, el freni, emniyet kemeri; her eylem için ayrı kısa kayıt ve not edilmiş zaman.
3. Motor çalışırken rölanti → gaz (devir), sürüş (hız; GPS veya göstergeyle karşılaştırma), soğuk çalıştırmadan ısınma (sıcaklık).
4. Değişen baytlar `cansniffer` / SavvyCAN ile bulunur; ölçek ve ofset göstergedeki değerle iki noktadan hesaplanır.
5. Bulunan her sinyal `Core/app/vehicles/vehicle_fiat_egea.c`'ye, kaydın adıyla birlikte eklenir; replay ile (`SIM_CAN_REPLAY`) simülatörde doğrulanır.

## Orijinal gösterge sökülürse

- **İmmobilizer:** kod ECM ve BCM'de; IPC yalnızca lambayı BCM'nin isteğiyle yakar [T]. Motor göstergesiz çalışmalı [Ç-Ç]. https://manualslib.mx/manual/417778/Fiat-Tipo.html?page=153
- **Proxi:** kontak açılınca BCM modül yapılandırmasını PROXY dosyasıyla karşılaştırır, uyuşmazlıkta arıza kodu yazar; kod 3 kontak döngüsü sürerse IPC'ye kilometreyi yanıp söndürtür [T, aynı sayfa]. Gösterge yokken iletişim kaybı arıza kodları beklenir [Ç-Ç].
- **Kilometre:** nerede tutulduğu kesin bulunamadı. 500X için BCM'nin tuttuğu, Tipo için IPC'nin de tuttuğu yönünde birer kaynak var. Gösterge sökülüyken orijinal göstergenin kilometresi büyük olasılıkla ilerlemez [Ç-Ç]: yasal ve satış sorunu.
- **İki donanım riski** [Ç-Ç, pin ve sonlandırma bilgisinden]:
  1. C-CAN hava yastığı modülüne (ORC) gösterge soketi üzerinden gidiyor (pin 11/13 giriş, 12/14 çıkış). Köprü göstergenin içindeyse gösterge sökülünce **airbag modülü hattan kopar**. Sökülecekse 11–12 ve 13–14 köprülenmeli.
  2. BH-CAN'in iki sonlandırmasından biri göstergenin içinde. Gösterge yoksa o hatta 120 Ω eklenmeli.
  - Far seviye ayarı (CAF) da çalışmayabilir.
- **Öneri (açık konu #14):** orijinal gösterge takılı kalsın, kart sokete paralel bağlanıp yalnızca dinlesin. Bu durumda **kart hiçbir sonlandırma eklemez**.
