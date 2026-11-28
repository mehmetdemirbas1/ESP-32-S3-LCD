# LVGL

LVGL **v9.6.0**, `third_party/lvgl` altında git submodule. Yapılandırma `Core/lib/ui_core/config/lv_conf.h`, köprü kodu `Core/lib/ui_core/` (`lib/ui_core.h`, `lib/ui_needle.h`).

## Spike: 8-bit paletli çıkış

Katman 2 piksel başına 1 bayt (L8, 256 renk palet). LVGL'in buna nasıl çizeceği için üç yol değerlendirildi:

| Yol | Sonuç |
|---|---|
| v9, doğrudan L8 hedefe çizim | LVGL'de L8 "parlaklık"tır (gri tonlama). Renkli uyarı / ibre çizilemez. Elendi |
| v9, I8 (paletli) hedef | I8 yalnızca görsel kaynağı olarak var, çizim hedefi olarak desteklenmiyor. Elendi |
| v8, RGB332 + sabit CLUT | Çalışır ama kanal başına 8 / 8 / 4 seviye, gri rampası yok; kenar yumuşatma kaba. v8 artık bakım modunda. Elendi |
| **v9, RGB565'e çiz, flush'ta palete çevir (seçilen)** | LVGL en iyi desteklenen formatında çalışır; palet tamamen bize ait kalır; sürüme bağımlılık yok |

Seçilen yol PC'de gerçek kodla doğrulandı: demo ekranı PC simülatöründe çalışıyor (`docs/simulator.md`) ve `ui_core` birim testi şeffaflık, palet eşlemesi ve ibre hareketinde kalıntı kalmaması kurallarını her derlemede kontrol ediyor.

## Nasıl çalışıyor

```
LVGL (RGB565, kısmi render)  ->  16 KB çizim tamponu  ->  flush_cb  ->  Katman 2 framebuffer (L8)
                                                          4096 girişli tablo: RGB444 -> palet indeksi
```

- Çizim tamponu 16 KB: 800 piksel genişlikte 10 satır. Daha büyük alanlar şeritler halinde çizilir.
- Tablo, `ui_core_init()` içinde UI paletinden (`gfx_l8_palette()`) en yakın renk aranarak bir kez kurulur. Palet değişirse kod değişmez.
- LVGL yalnızca değişen alanları yeniden çizer; framebuffer'a her zaman bitmiş pikseller yazılır (ara "silinmiş" hal ekrana çıkmaz).

### Kural: LVGL'de siyah = şeffaf

Her kanalı `UI_CORE_KEY_LEVEL` (0x22, yaklaşık %13) veya altında olan piksel indeks 0'a, yani color key'e çevrilir; orada Katman 1 görünür.

- Ekran zemini siyahtır; hiçbir şey çizilmeyen yer şeffaftır.
- Kenar yumuşatma siyaha doğru solar; panelde bu, koyu arka plan görseline doğru solma olarak görünür. Açık renkli bir arka plan görseli kullanılırsa yazı kenarlarında koyu hale oluşur.
- LVGL üzerinden opak siyah çizilemez. Gerekirse `gfx` ile doğrudan `GFX_COLOR_BLACK` yazılır.
- Renkler palete yuvarlanır: 6x6x6 küp + 24 gri + isimli renkler. Tam eşleşme isteyen tema renkleri paletin 8–15 girişlerine eklenir (Faz 13).

### Task ve zaman

- LVGL thread-safe değildir. Tüm `lv_*` çağrıları, `ui_core_init()` ve `ui_core_process()` yalnızca `ui` task'ından yapılır. Başka task'lar veriyi `vehicle_data` / kuyruk üzerinden verir, LVGL'e dokunmaz.
- Tick: `lv_tick_set_cb(hal_time_ms)`. Ayrı tick kesmesi yok.
- `ui` task'ı her karede vsync semaforunu bekler, sonra ekranın `frame()` fonksiyonu `ui_core_process()` (`lv_timer_handler`) çağırır. `LV_DEF_REFR_PERIOD` 10 ms: her çağrıda yenileme yapılır.
- `ui` task yığını 12 KB (LVGL çizimi derin iç içe çağrı yapar).

## İbre: `ui_needle`

`lv_line` veya döndürülmüş görsel, her açı değişiminde tüm kadran alanını (230 x 230 piksel) geçersiz kılar. `ui_needle` yalnızca ibrenin eski ve yeni konumunun sınır kutularını geçersiz kılar. PC ölçümü (iki ibre + hız rakamı, sürekli hareket): kare başına ortalama 13 600, en çok 20 900 piksel; tüm kadranlar yenilenseydi 106 000 olurdu.

```c
lv_obj_t *n = ui_needle_create(parent, length, inner, width, color);
ui_needle_set_pivot(n, x, y);          /* dönme merkezi */
ui_needle_set_angle(n, angle_decideg); /* 0.1 derece, saat yönünde, 0 = yukarı */
```

Faz 13'teki "LVGL döndürme mi sprite mı" kararı için bu, ölçülecek ilk adaydır.

## Yapılandırma özeti

| Ayar | Değer |
|---|---|
| Renk formatı | RGB565 (`LV_COLOR_FORMAT_DEFAULT`) |
| Bellek havuzu | 48 KB, yerleşik ayırıcı, `.large_ram` (DTCM) |
| OS katmanı | Yok (`LV_OS_NONE`), tek task |
| Tema | Yok; stiller ekranda elle verilir |
| Widget'lar | label, line, arc, bar, image. Diğerleri kapalı; gerekince `lv_conf.h` içinde açılır |
| Düzenler (flex, grid), giriş aygıtı, dosya sistemi, görsel çözücüler | Kapalı |
| Assert | Null ve malloc kontrolleri açık, `assert_fail()`'e gider |

`lv_conf.h` yalnızca LVGL varsayılanından farklı ayarları içerir; tüm seçenekler için `third_party/lvgl/lv_conf_template.h`.

## Fontlar

Montserrat Medium (LVGL deposundan, SIL OFL), 4 bpp.

| Font | Boyut | Glifler | Kullanım |
|---|---|---|---|
| `UI_FONT_SMALL` | 14 px | ASCII + Türkçe harfler (ÇĞİÖŞÜ çğıöşü) + ° | Etiketler |
| `UI_FONT_TEXT` | 22 px | Aynı | Birimler, mesajlar |
| `UI_FONT_DIGITS` | 48 px | Rakamlar, `- . :` ve `N R` | Vites |
| `UI_FONT_VALUE` | 26 px | Rakamlar, boşluk ve `% , - . : C °` | Gösterge değerleri |
| `UI_FONT_BIG` | 96 px | Rakamlar ve `- .` | Hız ve devir |

Bu fontlar `tools/make_fonts.py` ile üretilir (Node.js ister, `npx lv_font_conv` kullanır) ve `Core/lib/ui_core/fonts/` altına yazılır:

```
python tools/make_fonts.py
```

Üretilen dosyalar depoya eklenir; betik yalnızca boyut veya glif aralığı değişince yeniden çalıştırılır (ilk çalıştırmada `npx` dönüştürücüyü indirir). Klasör boşsa CMake LVGL'in yerleşik Montserrat 14 / 22 / 48 fontlarına düşer (`UI_CORE_CUSTOM_FONTS=0`): Türkçe harf yoktur ve 48 px font tüm ASCII'yi taşıdığı için ~136 KB Flash tutar.

| Font | Flash |
|---|---|
| `ui_font_small` | 8.2 KB |
| `ui_font_text` | 13.4 KB |
| `ui_font_digits` | 5.8 KB |
| `ui_font_value` | 2.2 KB |
| `ui_font_big` | 17.5 KB |
| Toplam | 47.1 KB (yerleşik fontlarla ~136 KB) |

## Ölçümler

| Ölçüm | Değer | Kaynak |
|---|---|---|
| LVGL kod + sabitler (Flash) | ~125 KB | Debug map |
| Fontlar (Flash) | 47.1 KB (proje fontları) | Debug, `arm-none-eabi-size -A` |
| LVGL havuz kullanımı, gösterge ekranı | 10 KB, tepe 16 KB (48 KB'tan) | PC simülatörü (64-bit) |
| LVGL havuz kullanımı | 5.3 KB, tepe 7.8 KB (64 KB'tan) | PC simülatörü (64-bit; hedefte işaretçiler yarı boyutta, kullanım daha düşük olur), demo ekranı |
| Kare başına yazılan piksel | ort. 13 300 (800 000 piksel/s, 60 fps) | PC simülatörü |
| İlk kare (tam pencere) | 271 000 piksel, 35 şerit | PC çalıştırması |
| Çizim süresi, FPS, CPU yükü, `ui` yığını | Ölçülmedi | Kartta `monitor` logu ile ölçülecek |

Kartta `monitor` task'ı bunları 5 saniyede bir yazar:

```
display: fps=... underrun=... draw_max=... us
cpu load: ... %
lvgl: pool ... of ... B used (max ...), ... areas / ... px per s
task ui       stack free min ... B
```

`draw_max`, tearing penceresiyle (60 Hz'de ~8.3 ms, `docs/display_layers.md`) karşılaştırılır. Havuz kullanımı gerçek gösterge ekranında (Faz 13) da düşük kalırsa `LV_MEM_SIZE` 32 KB'a indirilebilir.
