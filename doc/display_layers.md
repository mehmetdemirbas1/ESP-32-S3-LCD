# Ekran katmanları

Tam framebuffer RAM'e sığmadığı için görüntü iki LTDC katmanından oluşur. Bellek hesabı: `docs/ram_budget.md`.

| | Katman 1 (alt) | Katman 2 (üst) |
|---|---|---|
| `hal_display` katman no | 0 (`APP_LAYER_BACKGROUND`) | 1 (`APP_LAYER_UI`) |
| İçerik | Sabit arka plan görseli; yalnızca rengi değişen öğeler (palet animasyonu) | Çalışma zamanında çizilen her şey (LVGL) |
| Bellek | Flash, `.bg_image` bölümü | RAM, `board_t.framebuffer` |
| Boyut | 1024 x 600 (tam ekran) | 1024 x 384 pencere, konum (0, 216) |
| Format | L8 + 256 renk palet (seçenek: RGB565) | L8 + color key (seçenek: AL44) |

Uygulama ayarları `Core/app/app_config.h` içinde. İki katmanı kuran ortak kod `Core/app/display_layers.c`; Katman 2'ye LVGL ile çizim `docs/lvgl.md` içinde.

## Katman 1: Flash'taki arka plan

Görsel derleme sırasında PNG'den üretilir:

```
Core/app/assets/background.png  --tools/img2c.py-->  build/<preset>/Core/app/generated/bg_image_<format>.c
```

- Kaynak PNG: CMake değişkeni `APP_BG_IMAGE` (varsayılan `Core/app/assets/background.png`).
- Format: CMake değişkeni `APP_BG_FORMAT`, `l8` (varsayılan) veya `rgb565`. Örnek: `cmake --preset stm32-debug -DAPP_BG_FORMAT=rgb565`.
- Üretilen dosya `g_bg_image` (`gfx_image_t`) tanımlar; uygulama formatı buradan okur, kod değişmez.
- PNG gösterge ekranının arka planıdır ve `tools/make_cluster_background.py` ile üretilir (aşağıda "Gösterge ekranı"). Paletli bir PNG olduğu için `img2c.py` indeksleri ve paleti aynen alır. Eski yer tutucu görselin betiği (`tools/make_demo_background.py`) duruyor ama kullanılmıyor.

Format seçimi: L8 614 KB Flash ve en düşük bant genişliği ister; RGB565 1.2 MB ve iki katı okuma hızı ister. LTDC Flash'ı doğrudan okur; yüksek piksel saatinde Flash yetişmezse FIFO underrun olur. Karar kartta ölçülerek verilecek: `monitor` logundaki `underrun` sayacı, 51.25 MHz'de (`BOARD_LTDC_PIXEL_CLOCK_HZ 0`) her iki formatta izlenir. Varsayılan L8.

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
- **Katman 2:** sabit UI paleti, `gfx_l8_palette()` (`Core/lib/gfx`):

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

### Cache politikası

LTDC framebuffer'ı CPU'dan bağımsız okur. D-cache açıkken yazılan piksel cache'te bekleyebileceği için `FRAMEBUF` bölgesi MPU ile **cache'siz** yapıldı (`board.c`, bölge 1): yazılan piksel anında RAM'dedir, flush gerekmez. Write-through tercih edilmedi (erken Cortex-M7 revizyonlarındaki erratum 1259864 yüzünden). Bedeli: framebuffer'dan okuma (harmanlama, kaydırma) yavaştır; LVGL ile ölçülecek (Faz 7), gerekirse cache'li + `SCB_CleanDCache_by_Addr` yoluna geçilir.

Uygulamanın çizdiği tampon her zaman `board_t.framebuffer` içinden alınmalıdır; başka bir RAM alanı LTDC'ye verilirse cache yüzünden bozuk görüntü çıkabilir.

### Tearing

Çift tampon için RAM yok; tek tamponda yırtılmayı önlemenin yolu çizimi taramayla eşlemektir:

1. `hal_display_set_sync_line()` ile senkron satırı pencerenin alt kenarına (satır 600 = dikey boşluğun başı) konur.
2. LTDC satır kesmesi her karede bir kez bu satırda gelir, `ui` task'ını uyandırır (`hal_display_wait_vsync()`, semafor).
3. Task çizer. Tarama pencerenin üstüne (satır 216) dönene kadar geçen süre: (635 − 600 + 216) / 635 kare ≈ 60 Hz'de 6.6 ms.

Bu süreye sığan çizim yırtılmaz. `monitor` logundaki `draw_max` (µs) bununla karşılaştırılır. Sığmayan çizimler (tam pencere yenileme) için LVGL'de kısmi render ve küçük kirli alanlar kullanılacak (Faz 7).

## Gösterge ekranı (Faz 13)

`APP_SCREEN_CLUSTER` (varsayılan), `Core/app/ui/cluster_screen.c`. Tasarım: büyük hız yayı (0–240) solda, devir yayı (0–8000, 6500 üstü kırmızı bölge) sağda, üstte 14 ikaz lambası, ortada aracın üstten görünüşü (açık kapı sarı), altta yol bilgisayarı (anlık / ortalama tüketim, menzil, yağ sıcaklığı, akü), kilometre ve TRIP A/B, vites kutusu, saat, dış sıcaklık, köşelerde yakıt ve soğutma suyu göstergeleri.

Sorun: hareket eden öğeler bütün ekrana yayılıyor, RAM penceresi tek bir dikdörtgen (açık konu #9). Çözüm iki parçalı:

**Palet animasyonu (Katman 1).** Yalnızca rengi değişen öğeler Flash'taki arka planda çizilidir ve her biri kendi palet girişlerini kullanır. Çalışma zamanında yalnızca bu girişlerin rengi değişir; RAM ve çizim süresi harcanmaz:

| Öğe | Palet girişi | Nasıl |
|---|---|---|
| Hız yayı | 124–183 (60 dilim, 4 km/h) | Değere kadar olan dilimler kırmızı, öndeki dilim kısmi renk (yumuşak ilerleme) |
| Devir yayı | 184–223 (40 dilim, 200 d/d) | Aynı; 6500 üstü dilimler sönükken koyu kırmızı |
| İkaz lambaları | 224–251 (14 x 2: gövde + kenar yumuşatma) | Yanınca kendi rengi, sönükken koyu gri |
| Açık kapı | 252–253 | Kapalıyken siyah (görünmez), açıkken sarı |
| Sabit görsel | 0–123 | Median cut ile 124 renk |

Palet değişikliği `hal_display_layer_update_palette()` ile yapılır ve **bir sonraki dikey boşlukta** uygulanır: LTDC CLUT'u yalnızca katman taranmıyorken yazılabilir. Kartta yeniden yükleme kesmesi (RRIF, dikey boşluğun başı) bekleyen girişleri CLUT'a kopyalar; simülatörde değişiklik iki kare arasında uygulanır. Yay dolumu `damper` ile yumuşatılır. Açılışta yaylar bir kez tam süpürülür ve bütün lambalar 1.2 s yanar (lamba testi).

**LVGL penceresi (Katman 2).** Sayısal değerler, mini göstergelerin ibreleri ve "KAPI AÇIK" yazısı LVGL ile çizilir. Bunların hepsi aracın tavanının altında kalacak şekilde yerleştirildi; pencere bu yüzden tam genişlikte 1024 x 384 (y 216–600). Bu boyut için framebuffer 256 KB'tan 384 KB'a büyütüldü, LVGL tamponları DTCM'e taşındı (`docs/ram_budget.md`).

**Üretim.** `python tools/make_cluster_background.py` iki dosya yazar ve ikisi de depoya eklenir:

- `Core/app/assets/background.png`: 1024 x 600 paletli PNG.
- `Core/app/assets/cluster_layout.h`: palet girişleri, renkler, lamba sırası ve LVGL'in çizeceği değerlerin ekran konumları. C kodu konumları buradan alır; yerleşim yalnızca betikte değiştirilir.

Betik yalnızca Python standart kütüphanesini kullanır. Glifleri `lv_font_conv` (Node.js) ile 8 bpp rasterleştirir: yazılar Montserrat Medium, lamba sembolleri Material Design Icons (`@mdi/font` 7.4.47, Apache 2.0; ilk çalıştırmada npm ile `build/font_cache` altına indirilir, depoya eklenmez). Araç görseli basit şekillerle çizilmiş üstten görünüştür (taslaktaki fotoğraf yerine).

Değerler `vehicle_data`'dan gelir. Eksik veya bayat değer "--" gösterir, yay ve ibreler sıfıra iner. Lamba–sinyal eşlemesi `cluster_screen.c` içindeki `s_icon_signal` tablosundadır.

Bilinen sınırlar: hız yayı 4 km/h'lik dilimlerden oluşur (öndeki dilim kısmi renkle yumuşatılır); taslaktaki yay parıltısı ve kalın yazı tipi yok (yalnızca Montserrat Medium var); arka planın sabit kısmı 124 renge indirgenir.

## Bring-up ekranları

`APP_SCREEN` (`app_config.h`):

- `APP_SCREEN_GAUGE_DEMO`: LVGL ile iki ibre, hız rakamı ve yazılar (`docs/lvgl.md`). Eski yer tutucu arka plana göre yazılmıştı; gösterge arka planı ve yeni pencere ile ibreler kadranlara denk gelmez, yalnızca LVGL ölçümü için duruyor.
- `APP_SCREEN_LAYER_DEMO`: arka plan + pencere kenarında beyaz çerçeve + pencere içinde sekerek dolaşan amber kutu. Kutu net ve yırtılmasızsa iki katman, palet, şeffaflık ve vsync eşlemesi çalışıyor demektir.
- `APP_SCREEN_TEST_PATTERN`: Faz 4 kablolama testi (renk döngüsü + 32 çubuk).
