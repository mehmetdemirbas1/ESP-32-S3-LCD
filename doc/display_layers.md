# Ekran katmanları

Uygulama ekranı iki katmanla çizer (STM32 sürümünden gelen model, `port/hal_display.h`). ESP32-S3'ün ekran çevre biriminde (LCD_CAM) katman yoktur; katmanları yazılım birleştirici `src/hw/common/soft_display.c` PSRAM'deki RGB565 çerçeve tamponunda birleştirir. PC simülatörü de **aynı** birleştiriciyi kullanır, bu yüzden simülatördeki görüntü paneldekiyle aynıdır (RGB565 renkleri dahil).

| | Katman 1 (alt) | Katman 2 (üst) |
|---|---|---|
| `hal_display` katman no | 0 (`APP_LAYER_BACKGROUND`) | 1 (`APP_LAYER_UI`) |
| İçerik | Sabit arka plan görseli; yalnızca rengi değişen öğeler (palet animasyonu) | Çalışma zamanında çizilen her şey (LVGL) |
| Bellek | Flash (açılışta PSRAM'e kopyalanır, `CONFIG_SPIRAM_XIP_FROM_PSRAM`) | PSRAM, `board_t.framebuffer` (600 KB ayrıldı) |
| Boyut | 1024 x 600 (tam ekran) | 1024 x 384 pencere, konum (0, 216) |
| Format | L8 + 256 renk palet (seçenek: RGB565) | L8 + color key (seçenek: AL44) |

## Yazılım birleştirici (soft_display)

LTDC her karede katmanları donanımda birleştiriyordu. Burada her karede tam ekranı (614 400 piksel) yeniden hesaplamak hem CPU'yu hem PSRAM bant genişliğini yerdi; bunun yerine yalnızca **değişen alanlar** yeniden birleştirilir:

| Değişiklik | Yeniden çizilen alan |
|---|---|
| UI katmanına çizim (LVGL flush, `gfx_*`) | Çizilen dikdörtgen: `gfx_surface8_t.damage` → `hal_display_layer_invalidate()` |
| Palet animasyonu (`layer_update_palette`) | Yalnızca değişen palet girişlerinin kullanıldığı yer: birleştirici, taradığı her paletli katman için palet girişi başına sınır kutusu tutar |
| Katman ayarı, aç/kapa, tampon, tam palet, arka plan rengi | Katman penceresi veya tüm ekran |

Kirli alanlar en fazla 24 dikdörtgenlik bir listede toplanır (değen dikdörtgenler birleşir) ve her karede bir kez, `hal_display_wait_vsync()` içinde, VSYNC'ten hemen sonra birleştirilir. Birleştirme satır satır yapılır: satır önce arka plan rengiyle dolar, katmanlar sırayla üstüne yazılır (palet → RGB565 tablo araması, color key, alfa), satır çerçeve tamponuna kopyalanır.

Ölçüm: `monitor` logunda `compose: <px/s>, longest <µs>` satırı. Simülatörde gösterge ekranı ~340 000 px/s birleştiriyor (yaylar + değişen rakamlar).

Kurallar:

- RAM katmanına CPU ile çizen kod değişikliği bildirmelidir: `gfx_*` fonksiyonları ve `ui_core` bunu kendiliğinden yapar (`display_layers.c` UI yüzeyine damage geri çağrısını bağlar). Doğrudan `pixels[]` yazan kod `gfx_damage()` çağırır.
- Bildirilmeyen değişiklik ekrana çıkmaz (bilerek: test `test_only_invalidated_area_is_redrawn`).
- Color key palet aramasından **sonra** karşılaştırılır (LTDC'deki belirsizlik burada yok).

Uygulama ayarları `src/app/app_config.h` içinde. İki katmanı kuran ortak kod `src/app/display_layers.c`; Katman 2'ye LVGL ile çizim `doc/lvgl.md` içinde.

## Katman 1: Flash'taki arka plan

Görsel derleme sırasında PNG'den üretilir:

```
src/app/assets/background.png  --tools/img2c.py-->  build/<preset>/src/app/generated/bg_image_<format>.c
```

- Kaynak PNG: CMake değişkeni `APP_BG_IMAGE` (varsayılan `src/app/assets/background.png`).
- Format: CMake değişkeni `APP_BG_FORMAT`, `l8` (varsayılan) veya `rgb565`. Örnek: `cmake --preset sim-debug -DAPP_BG_FORMAT=rgb565`.
- Üretilen dosya `g_bg_image` (`gfx_image_t`) tanımlar; uygulama formatı buradan okur, kod değişmez.
- PNG gösterge ekranının arka planıdır ve `tools/make_cluster_background.py` ile üretilir (aşağıda "Gösterge ekranı"). Paletli bir PNG olduğu için `img2c.py` indeksleri ve paleti aynen alır. Eski yer tutucu görselin betiği (`tools/make_demo_background.py`) duruyor ama kullanılmıyor.

Format seçimi: L8 614 KB, RGB565 1.2 MB Flash ister. ESP32-S3'te arka plan birleştirici tarafından okunduğu için (DMA değil) iki format da çalışır; L8 hem yer hem okuma bant genişliği açısından daha iyidir ve palet animasyonu yalnızca L8'de vardır. Varsayılan L8.

### img2c.py

```
python tools/img2c.py girdi.png -o cikti.c --name g_bg_image [--format l8|rgb565] [--section .bg_image]
python tools/img2c.py girdi.png --binary cikti.bin
```

- Yalnızca Python standart kütüphanesi; 8-bit gri, RGB, RGBA veya paletli PNG (interlace yok).
- L8: paletli PNG olduğu gibi alınır; en fazla 256 renkli görselin renkleri korunur; daha fazlası median cut ile 256 renge indirilir (dithering yok). Fotoğraf / geçişli görsellerde en iyi sonuç için görsel bir düzenleyicide 256 renge indirilip paletli PNG kaydedilmeli.
- İkili çıktı: (L8 ise) 256 x `uint32` palet, ardından pikseller.

## Katman 2: RAM'deki UI penceresi

### Paletler

İki katmanın paleti ayrıdır (LTDC'de her katmanın kendi CLUT'u var).

- **Katman 1:** görselden gelir (img2c'nin ürettiği veya PNG'nin kendi paleti).
- **Katman 2:** sabit UI paleti, `gfx_l8_palette()` (`src/lib/core/gfx`):

| İndeks | İçerik |
|---|---|
| 0 | Şeffaf (color key) |
| 1–7 | İsimli UI renkleri: beyaz, kırmızı, amber, yeşil, mavi, camgöbeği, siyah (`GFX_COLOR_*`) |
| 8–15 | UI teması için ayrılmış |
| 16–231 | 6 x 6 x 6 renk küpü (`gfx_l8_from_rgb()`) |
| 232–255 | 24 basamaklı gri rampası |

İndeks 0 dışında hiçbir giriş 0x000000 değildir ("siyah" 0x010101). Sebep: LTDC'nin paletli formatta color key karşılaştırmasını palet aramasından önce mi sonra mı yaptığı donanımda doğrulanmadı; indeks 0 = 0x000000 = anahtar seçimi iki durumda da doğru çalışır.

AL44'te yalnızca ilk 16 giriş kullanılır.

### Şeffaflık yöntemi

| | L8 + color key | AL44 |
|---|---|---|
| Renk sayısı | 255 | 16 |
| Piksel başına alfa | Yok (ya opak ya şeffaf) | 16 seviye |
| Kenar yumuşatma | Katman içinde, varsayılan zemin rengine karşı | Arka plana karşı gerçek harmanlama |

Geçici karar **L8 + color key**: 16 renk gösterge için çok dar, LVGL'in 8-bit çıkışı da L8'e daha yakın (Faz 7). İki yol da yazılı; `APP_UI_TRANSPARENCY` değiştirilip demo panelde iki şekilde izlenerek karar kesinleştirilecek.

### Bellek ve önbellek

Çerçeve tamponu (RGB565, 1.2 MB) ve UI katmanı (L8) PSRAM'dedir; CPU ikisine de önbellek üzerinden erişir. LCD_CAM çerçeve tamponunu bounce buffer'lar üzerinden okur: kesme içinde CPU PSRAM'den dahili RAM'e kopyalar, DMA dahili RAM'i okur. Kopyalama önbellekten geçtiği için birleştiricinin yazdıklarını ayrıca önbellekten boşaltmak (write-back) gerekmez. Bounce buffer kapatılırsa (`BOARD_LCD_BOUNCE_LINES 0`) sürücü bunu reddeder; o durumda `soft_display_backend_t.written` içinde `esp_cache_msync()` gerekir.

### Tearing

Tek çerçeve tamponu var. Birleştirme VSYNC'ten hemen sonra başlar; tarama UI penceresinin üst kenarına (satır 216) 21 MHz'de yaklaşık (23 + 216) / 635 x 40.6 ms ≈ 15 ms sonra ulaşır. Bu süreye sığan birleştirme yırtılmaz. Gösterge ekranının tipik karesi birkaç küçük dikdörtgendir (simülatörde en uzun adım ~3 ms). Tam ekran yeniden birleştirme (açılış, test deseninde arka plan rengi değişimi) bir kare yırtılabilir; kabul edildi. Gerekirse çift çerçeve tamponuna geçilir (her kirli alan iki tampona yazılır, VSYNC'te değiştirilir).

`hal_display_set_sync_line()` kabul edilir ama etkisizdir: birleştirme her zaman VSYNC'te başlar.

## Gösterge ekranı (Faz 13)

`APP_SCREEN_CLUSTER` (varsayılan), `src/app/ui/cluster_screen.c`. Tasarım: büyük hız yayı (0–240) solda, devir yayı (0–8000, 6500 üstü kırmızı bölge) sağda, üstte 14 ikaz lambası, ortada aracın üstten görünüşü (açık kapı sarı), altta yol bilgisayarı (anlık / ortalama tüketim, menzil, yağ sıcaklığı, akü), kilometre ve TRIP A/B, vites kutusu, saat, dış sıcaklık, köşelerde yakıt ve soğutma suyu göstergeleri.

Sorun: hareket eden öğeler bütün ekrana yayılıyor, RAM penceresi tek bir dikdörtgen (açık konu #9). Çözüm iki parçalı:

**Palet animasyonu (Katman 1).** Yalnızca rengi değişen öğeler Flash'taki arka planda çizilidir ve her biri kendi palet girişlerini kullanır. Çalışma zamanında yalnızca bu girişlerin rengi değişir; RAM ve çizim süresi harcanmaz:

| Öğe | Palet girişi | Nasıl |
|---|---|---|
| Hız yayı | 124–183 (60 dilim, 4 km/h) | Değere kadar olan dilimler kırmızı, öndeki dilim kısmi renk (yumuşak ilerleme) |
| Devir yayı | 184–223 (40 dilim, 200 d/d) | Aynı; 6500 üstü dilimler sönükken koyu kırmızı |
| İkaz lambaları | 224–251 (14 x 2: gövde + kenar yumuşatma) | Yanınca kendi rengi, sönükken koyu gri |
| Açık kapı | 252–253 | Kapalıyken siyah (görünmez), açıkken sarı |
| Sabit görsel | 0–123 | Median cut ile 124 renk |

Palet değişikliği `hal_display_layer_update_palette()` ile yapılır ve **bir sonraki dikey boşlukta** uygulanır: birleştirici değişen girişin kullanıldığı sınır kutusunu kirli işaretler ve bir sonraki `wait_vsync()` içinde yeniden çizer (kart ve simülatör aynı). Yay dolumu `damper` ile yumuşatılır. Açılışta yaylar bir kez tam süpürülür ve bütün lambalar 1.2 s yanar (lamba testi).

**LVGL penceresi (Katman 2).** Sayısal değerler, mini göstergelerin ibreleri ve "KAPI AÇIK" yazısı LVGL ile çizilir. Bunların hepsi aracın tavanının altında kalacak şekilde yerleştirildi; pencere bu yüzden tam genişlikte 1024 x 384 (y 216–600). (STM32'deki RAM sınırından gelen bu yerleşim ESP32-S3'te korunuyor; PSRAM ile tam ekran pencere de mümkün, `doc/ram_budget.md`.)

**Üretim.** `python tools/make_cluster_background.py` iki dosya yazar ve ikisi de depoya eklenir:

- `src/app/assets/background.png`: 1024 x 600 paletli PNG.
- `src/app/assets/cluster_layout.h`: palet girişleri, renkler, lamba sırası ve LVGL'in çizeceği değerlerin ekran konumları. C kodu konumları buradan alır; yerleşim yalnızca betikte değiştirilir.

Betik yalnızca Python standart kütüphanesini kullanır. Glifleri `lv_font_conv` (Node.js) ile 8 bpp rasterleştirir: yazılar Montserrat Medium, lamba sembolleri Material Design Icons (`@mdi/font` 7.4.47, Apache 2.0; ilk çalıştırmada npm ile `build/font_cache` altına indirilir, depoya eklenmez). Araç görseli basit şekillerle çizilmiş üstten görünüştür (taslaktaki fotoğraf yerine).

Değerler `vehicle_data`'dan gelir. Eksik veya bayat değer "--" gösterir, yay ve ibreler sıfıra iner. Lamba–sinyal eşlemesi `cluster_screen.c` içindeki `s_icon_signal` tablosundadır.

Bilinen sınırlar: hız yayı 4 km/h'lik dilimlerden oluşur (öndeki dilim kısmi renkle yumuşatılır); taslaktaki yay parıltısı ve kalın yazı tipi yok (yalnızca Montserrat Medium var); arka planın sabit kısmı 124 renge indirgenir.

## Bring-up ekranları

`APP_SCREEN` (`app_config.h`):

- `APP_SCREEN_GAUGE_DEMO`: LVGL ile iki ibre, hız rakamı ve yazılar (`doc/lvgl.md`). Eski yer tutucu arka plana göre yazılmıştı; gösterge arka planı ve yeni pencere ile ibreler kadranlara denk gelmez, yalnızca LVGL ölçümü için duruyor.
- `APP_SCREEN_LAYER_DEMO`: arka plan + pencere kenarında beyaz çerçeve + pencere içinde sekerek dolaşan amber kutu. Kutu net ve yırtılmasızsa iki katman, palet, şeffaflık ve vsync eşlemesi çalışıyor demektir.
- `APP_SCREEN_TEST_PATTERN`: kablolama testi (renk döngüsü + 32 çubuk). RGB565 kartta panelin kendi hattı olmayan alt bitlerinin çubukları siyah kalır; her ESP veri hattının hangi çubuğu yaktığı `src/app/bringup/display_test.h` içinde.

Ekran derlemede de seçilebilir: `cmake --preset sim-debug -DAPP_SCREEN=0` (0 test deseni, 1 katman demosu, 2 LVGL demosu, 3 gösterge); ESP için `idf.py --preset esp32s3-debug -DAPP_SCREEN=0 build`.
