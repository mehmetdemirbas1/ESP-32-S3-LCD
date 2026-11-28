# Todo — CAN Bus LCD Araç Gösterge Ekranı

Yalnızca yapılacaklar listesi. Proje sabitleri ve kurallar `CLAUDE.md`, donanım `docs/hardware.md`, açık konular ve riskler `docs/open_issues.md` içinde.

---

### Faz 0 — Planlama

- [x] Donanım ve mevcut proje incelemesi
- [x] Panel datasheet'inin okunması
- [x] Mimari kararların netleştirilmesi
- [x] `Todo.md` oluşturulması

---

## TUR 1 — Ekran

### Faz 1 — Proje altyapısı

- [x] `git init`, `.gitignore` kontrolü (`build/` hariç)
- [x] İlk commit
- [x] Klasör iskeletini oluştur (`CLAUDE.md`); `third_party/`, `tests/`, `tools/`, `Core/driver/ports/pc_sim/` kendi fazlarında eklenecek
- [x] Kök `CMakeLists.txt`: her katman için ayrı hedef (`app`, `lib_core`, `driver_api`, `driver_panels`, `driver_port`)
- [x] CMake ile bağımlılık kuralını zorla (app/lib/panels derleme komutlarında HAL include yolu olmadığı doğrulandı)
- [x] HSE 8 MHz bypass (ST-LINK MCO), PLLM=4 / PLLN=216 / PLLP=2 → 216 MHz; ayar `board_clock.c` içinde, `HSE_VALUE` `mcu/stm32f7xx_hal_conf.h` içinde
- [x] Saat değerleri CubeMX üretimiyle karşılaştırılarak doğrulandı (`RCC_HSE_BYPASS`, PLLM=4, PLLN=216); sonrasında CubeMX bırakıldı
- [x] Saat kartta doğrulandı: 20 s boyunca kartın ms sayacı PC saatiyle karşılaştırıldı, oran 1.001 (HSE gerçekten 8 MHz, SYSCLK 216 MHz)
- [x] Kod standardı: `docs/coding_standard.md`
- [x] Panel datasheet'ini `docs/` altına kopyala
- [x] CubeMX'ten çıkış: `.ioc`, `cmake/stm32cubemx/`, `Core/Src`, `Core/Inc` kaldırıldı; `Core/main.c` sade ve portlar için ortak
- [x] Kodumuz `Core/` altına taşındı; MCU başlangıç dosyaları, linker script ve `hal_conf` portun `mcu/` klasöründe
- [x] Saat ve pin ayarları `main`'den ayrıldı: `board_clock.c`, `board_pins.h`
- [x] CMake + Ninja preset'leri: `stm32-debug`, `stm32-release`; `PORT` değişkeniyle port seçimi (artımlı derleme: tek dosya değişince ~0.5 s)
- [x] VS Code `tasks.json` (derle, temizle) ve `launch.json`: tek yükleme yolu F5 "Build + Flash + Debug" (ST-LINK)
- [x] "Build + Flash + Debug" kartta denendi: yüklüyor, `main`'de ve breakpoint'lerde duruyor
- [x] Debug (`-Og -g3`) ve Release (`-O2 -g -DNDEBUG`) derleme bayrakları; preset'ler CMake Tools'tan seçilebilir
- [x] F5 tuşu: genel VS Code kısayolundaki F5 ezmesi kaldırıldı, F5 artık debug başlatıyor

### Faz 2 — Donanım hazırlığı

Sonuçlar `docs/hardware.md` ve `docs/wiring.md` içinde.

- [x] EK79001 ve EK73215BCGA datasheet'lerini bul (Rev 1.1; "confidential" damgalı olduğu için depoya konmadı, bağlantıları `docs/hardware.md` içinde)
- [x] VGH, VGL, AVDD, VCOM izin verilen aralıklarını çıkar
- [x] Güç açma / kapama sırasını çıkar
- [x] Porch, toplam satır/sütun ve DCLK min/typ/max tablosunu çıkar; panel tanımlayıcısına işle
- [x] Bias besleme çözümünü seç (öneri: TPS65150 tabanlı kart)
- [x] VCOM ayar yöntemi: trimpot, titreme en aza inene kadar
- [x] Besleme bütçesi: arka ışık ve bias harici 5 V / 2 A kaynaktan, Nucleo USB'den
- [x] Nucleo-144 üzerinde LTDC RGB888 pin haritası; `board_pins.h` içine yazıldı
- [x] Pin çakışmaları ve lehim köprüleri (SB182, SB160, SB120)
- [x] CAN1 (PD0/PD1), arka ışık (PD12/PD13) ve panel RES (PD11) pinleri
- [x] Strap pin seviyeleri: MODE, L/R, U/D, DITHB
- [x] `docs/wiring.md`: panel pini ↔ MCU pini ↔ morpho konnektör pini tablosu, kablolama kuralları
- [ ] Modüle özgü AVDD ve VCOM değerini HTDisplay'den (veya satıcıdan) iste
- [ ] Bias kartını temin et
- [ ] Eldeki arka ışık sürücüsünü doğrula: 200 mA sabit akım, en az 21 V çıkış, EN ve PWM girişi
- [ ] FPC breakout (50 pin, 0.5 mm) ve harici 5 V / 2 A kaynak temini
- [ ] SB182, SB160, SB120 lehim köprülerini aç
- [ ] Kablolamayı `docs/wiring.md`'ye göre yap

### Faz 3 — Platform arayüzleri

Başlıklar `Core/driver/api/include/driver/` altında.

- [x] `panel_desc.h`: çözünürlük, porch'lar, sync genişlikleri, polariteler, piksel saati aralığı, güç sırası gecikmeleri
- [x] `hal_display.h`: init/deinit, yetenek sorgusu, katman yapılandırma (tampon, format, pencere, alfa, color key), palet yükleme, tampon değiştirme, vsync bekleme, hata sayaçları
- [x] `hal_backlight.h`: aç/kapat, parlaklık (0–100)
- [x] `hal_time.h`: ms / µs zaman, gecikmeler (STM32 portu yazıldı: `Core/driver/ports/stm32f767zi_nucleo/hal_time_stm32.c`)
- [x] `hal_serial.h`: log ve veri akışı için bayt akışı
- [x] `hal_can.h`: init (bitrate, listen-only), filtre, zaman damgalı RX, durum/hata sayaçları; araca özgü hiçbir şey içermez
- [x] `osal.h`: task, mutex, semafor, kuyruk, gecikme, kritik bölge (yalnızca arayüz; port Faz 6'da)
- [x] `board.h`: port ile uygulama arasındaki tek teslim noktası (`board_t`)
- [x] Ortak `status_t` ve `status_str()`
- [x] `Core/driver/panels/ht0700ei02a.c` tanımlayıcısı (değerler EK79001 datasheet'inden)
- [x] `Core/lib/log`: seviyeli log (konsol aygıtı yokken sessiz)
- [x] `Core/app/`: `app_init()` ekranı ve arka ışığı `board_t` üzerinden başlatır; aygıtlar henüz `NULL` olduğu için şimdilik "desteklenmiyor" yoluna düşer
- [x] Arayüz incelemesi: hiçbir başlıkta MCU'ya özgü tip yok
- [x] `assert.h`: `ASSERT`, `STATIC_ASSERT`, hata kancası (uygulama kancada log basar, sonra `board_fatal()`)

### Faz 4 — STM32 port, ilk görüntü

Yazılım tarafı bitti ve panelsiz kartta doğrulandı; kalan maddeler panel ve bias kartı gerektiriyor.

- [x] `hal_serial` portu: USART3 / ST-LINK sanal seri port, kesmeli halka tampon (115200); log kartta doğrulandı
- [x] `hal_time` portu
- [x] PLLSAI ile piksel saati: hedefe en yakın N/R/bölücü otomatik seçiliyor (25 MHz ve 51.25 MHz kartta doğrulandı)
- [x] Panel tanımlayıcısı Faz 2 değerleriyle düzeltildi
- [x] `hal_display` portu: LTDC, panel tanımlayıcısından; iki katman, palet, color key, vsync
- [x] Panel RES sırası (bias rayları harici kartta, yazılım kontrol etmiyor)
- [x] `hal_backlight` portu: TIM4_CH2 PWM + EN
- [x] Test deseni: arka plan renk döngüsü + her veri hattını ayrı gösteren 32 çubuklu şerit (`Core/app/bringup/display_test.c`)
- [x] LTDC kare sayacı, FIFO underrun ve transfer error sayaçları; 5 saniyede bir loglanıyor (51.25 MHz'de 60.0 fps, 0 underrun)
- [x] HAL'e UART, LTDC ve TIM modülleri eklendi
- [ ] Panelde ilk görüntü: arka plan renkleri doğru mu
- [ ] Şerit desende 24 veri hattını doğrula (eksik / yer değiştirmiş çubuk)
- [ ] DCLK örnekleme kenarını doğrula (`data_valid_on_rising_edge`), LTDC kenar eşlemesini osiloskopla teyit et
- [ ] L/R, U/D yönünü doğrula
- [ ] Piksel saatini kademeli artır (`board_config.h`), kararlı üst sınırı kaydet, sonra 0 (panel tipik) yap
- [ ] Arka ışık EN / PWM'i sürücüyle dene, PWM frekansını sürücüye göre ayarla

### Faz 5 — Çift katmanlı framebuffer

- [x] RAM bütçe tablosu (`docs/ram_budget.md`): Katman 2, LVGL havuzu, çizim tamponu, FreeRTOS heap, task yığınları, `.data/.bss`
- [x] Katman 2 pencere boyutu ve konumunu kesinleştir
- [x] Linker script: Katman 2 için SRAM1'de ayrı bölüm; arka plan görseli için Flash'ta ayrı bölüm
- [x] `tools/`: PNG → L8 + palet (veya RGB565) C dizisi/ikili dönüştürücü
- [x] Katman 1'i Flash'tan gösteren yazılım (L8 / RGB565 derleme seçeneği)
- [x] Palet (CLUT) tasarımı: Katman 1 ve Katman 2 için ayrı paletler
- [x] Şeffaflık: color key ve AL44 yollarının ikisi de yazıldı
- [x] MPU bölgeleri ve I/D cache etkinleştirme; framebuffer bölgesi cache politikası
- [x] Tearing azaltma: vsync kesmesi ile çizim penceresi senkronu
- [x] İki katmanlı demo yazılımı (sabit arka plan + hareketli kutu)
- [ ] Kartta (panelsiz): demo açılıyor mu, 51.25 MHz'de L8 ve RGB565 için underrun ölç, Katman 1 formatını seç
- [ ] Panelde: iki katman, palet ve color key doğru mu; kutu yırtılmasız mı
- [ ] Panelde: color key ile AL44'ü karşılaştır, şeffaflık yöntemini kesinleştir

### Faz 6 — FreeRTOS + OSAL

- [x] FreeRTOS-Kernel'i `third_party/` altına git submodule olarak ekle, sürümü etikete sabitle
- [x] HAL timebase'i SysTick'ten bir TIM'e taşı
- [x] `FreeRTOSConfig.h`: heap şeması, tick hızı, yığın taşma kancası, öncelikler
- [x] `osal` FreeRTOS portu
- [x] Task planı ve öncelikler: UI, CAN RX, decode, log
- [x] Kesme öncelikleri ile FreeRTOS syscall sınırı uyumu
- [x] Yığın yüksek su işareti ve heap kullanımının logda raporlanması
- [ ] Kartta: scheduler ve log çalışıyor mu, zaman tabanı doğru mu (ms sayacı PC saatiyle)
- [ ] Kartta: yığın ve heap değerlerini ölç, `docs/ram_budget.md` tablosuna işle, yığın boyutlarını ayarla

### Faz 7 — LVGL

- [x] Spike: 8-bit paletli çıkış fizibilitesi (aday yollar: v9 L8/I8, v8 RGB332 + sabit CLUT)
- [x] Sürüm kararı; LVGL'i `third_party/lvgl` altına git submodule olarak ekle, sürümü etikete sabitle
- [x] `lv_conf.h`: renk derinliği, bellek havuzu, kullanılmayan widget'ları kapat
- [x] `ui_core`: kısmi render modu, küçük çizim tamponu, flush → `hal_display`
- [x] LVGL tick ve handler task'ı (`osal` üzerinden)
- [x] Font seçimi ve glif aralıkları, üretim betiği (`tools/make_fonts.py`)
- [x] Demo ekran: metin + hareketli ibre
- [x] FPS, CPU yükü ve RAM ölçümünün logda raporlanması
- [x] `python tools/make_fonts.py` çalıştır, üretilen fontlarla derle, font Flash kullanımını `docs/lvgl.md`'ye işle
- [ ] Kartta: demo çalışıyor mu; FPS, çizim süresi, CPU yükü, LVGL havuzu ve `ui` yığınını ölç, belgelere işle
- [ ] Panelde: şeffaf pikselin Katman 1'i gösterdiğini ve yazı kenarlarının görünümünü doğrula

### Faz 8 — PC simülatörü ve testler

- [x] Host derleme için CMake preset'i `sim-debug` (MSVC veya MinGW kararı), `PORT=pc_sim`
- [x] `launch.json`'a "PC Simulator" yapılandırması: F5 ile seçilip başlatılır
- [x] `Core/driver/ports/pc_sim`: `hal_display` SDL ile (çift katman + palet + color key taklidi)
- [x] `Core/driver/ports/pc_sim`: `osal`, `hal_time`, `hal_serial`, `hal_backlight` host karşılıkları
- [x] Aynı `app/` kodunun hedefte ve PC'de değişmeden derlendiğini doğrula
- [x] Unity'yi git submodule olarak ekle, CTest altyapısı
- [x] İlk birim testleri (yardımcı modüller, panel tanımlayıcı tutarlılığı)
- [ ] VS Code'da F5 "PC Simulator" ile pencereyi ve breakpoint'i dene

---

## TUR 2 — CAN ve gösterge

### Faz 9 — CAN altyapısı

- [ ] 3.3 V uyumlu CAN transceiver temini (ör. SN65HVD230 sınıfı)
- [x] `hal_can` STM32 portu: bxCAN, bit zamanlama hesabı (125/250/500 kbit/s)
- [x] Listen-only (silent) mod varsayılan; TX yolu derleme zamanında kapalı
- [x] Kabul filtreleri, RX kesmesi → kuyruk, taşma sayacı
- [x] Hata durumu: error passive, bus-off, sayaçlar
- [ ] Tezgah testi: ikinci CAN düğümü veya USB-CAN adaptörü ile
- [ ] Kartta transceiver olmadan loopback testi (`CAN_MODE_LOOPBACK`)
- [x] Sonlandırma direnci notu (araca bağlanırken eklenmez)

### Faz 10 — Log ve replay

- [x] Ham çerçeve log formatı (zaman damgası, ID, DLC, veri); mevcut bir formatla uyum (candump / ASC) değerlendir
- [x] PC'ye akış kanalı kararı: yüksek hızlı UART mı USB CDC mi (500 kbit/s tam yük hesabı)
- [x] `tools/`: PC kayıt aracı
- [x] `Core/driver/ports/pc_sim`: dosyadan `hal_can` replay (zamanlamalı)
- [x] Hedefte de replay/simüle kaynak seçeneği (araç olmadan tezgah testi)
- [ ] Kartta: konsol 2 Mbaud'da çerçeve logu, `can_record.py` ile kayıt, `log_dropped` ölçümü

### Faz 11 — Araç keşfi

- [x] Araç: Fiat Egea 1.3 Multijet, 2022. Erişim noktası: gösterge paneli soketi
- [x] Gösterge soketinin pin çıkışını bul (servis şeması / eLearn): CAN-H, CAN-L, sürekli +12 V, kontak +12 V, şase, varsa doğrudan kablolu sinyaller
- [ ] Soketteki CAN hattının türünü ve hızını doğrula (osiloskop ile): yüksek hızlı CAN mı, düşük hızlı / hataya dayanıklı CAN mı. Transceiver seçimi buna bağlı; hataya dayanıklı hat ise SN65HVD230 sınıfı çalışmaz
- [ ] Sokete göstergeyi sökmeden paralel girmek için ara kablo (T-harness) ve karşı konnektör temini
- [x] Göstergeye CAN dışında kablolu gelen sinyal var mı (yakıt şamandırası, yağ basıncı, fren hidroliği vb.); varsa ek giriş donanımı
- [ ] Orijinal göstergenin hatta gönderdiği mesajları kaydet (gösterge takılı ve sökülü iki kayıt karşılaştırılarak)
- [ ] Gösterge sökülünce aracın davranışını belirle: arıza kayıtları, body computer uyarıları, kilometre eşleşmesi, immobilizer etkisi
- [x] Topluluk DBC / açık kaynak mesaj veritabanı araştırması
- [ ] Sürüş kayıtları al, mesaj kimliklerini tersine mühendislikle çöz (hız, devir, sıcaklık, yakıt, vites, sinyaller, kapılar)
- [ ] Bulunan sinyalleri `docs/` altında belgeleyip tabloya dök
- [ ] Gövde sinyalleri BH-CAN'de çıkarsa CAN2 + ikinci transceiver

### Faz 12 — Sinyal katmanı

- [x] `can_decode`: tablo güdümlü çözücü (ID, başlangıç biti, uzunluk, endian, ölçek, ofset)
- [x] `vehicle_data`: birimli sinyaller, son güncelleme zamanı, zaman aşımı ile geçersizlik
- [x] Araç tanım tablosunun ayrı dosyada tutulması (başka araç = yeni tablo)
- [x] Birim testleri: bit çıkarma, endian, ölçekleme, zaman aşımı
- [x] Simüle veri üreteci (araç ve log olmadan UI geliştirme için)

### Faz 13 — Gösterge UI

- [x] Ekran tasarımı: hız, devir, motor sıcaklığı, yakıt, vites, uyarı lambaları, kilometre
- [x] Arka plan görselinin (Katman 1) hazırlanması, Katman 2 penceresine göre yerleşim
- [x] İbre çizim yöntemi: LVGL döndürme mi önceden render edilmiş sprite mı (CPU/RAM ölçümüyle)
- [x] Sinyal yumuşatma / ibre sönümleme
- [ ] Veri yok, zaman aşımı ve CAN hata durumlarının gösterimi
- [x] Açılış animasyonu (ibre süpürme)
- [ ] Arka ışık parlaklık mantığı (far sinyaline göre gece modu)
- [ ] Kartta / panelde: palet animasyonu (yaylar, lambalar) titremesiz mi, yeni RAM düzeni ve MPU açılıyor mu
- [ ] Yol bilgisayarı değerlerinin (tüketim, menzil, TRIP, saat) CAN'de karşılığını bul veya kartta hesapla

### Faz 14 — Araç entegrasyonu

- [ ] 12 V'tan besleme: regülatör, ters polarite ve yük boşalması (load dump) koruması
- [ ] Kontak açma/kapama davranışı, kapanışta güç sırası
- [ ] CAN hattına bağlantı kablosu ve konnektör
- [ ] Araç içi test, uzun süreli çalışma, sıcaklık gözlemi
- [ ] Mekanik montaj / kasa
