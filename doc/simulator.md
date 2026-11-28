# PC simülatörü ve birim testleri

Aynı `Core/app`, `Core/lib` ve LVGL kaynakları PC'de derlenir; yalnızca port klasörü farklıdır (`Core/driver/ports/pc_sim`). Panel, kart ve ST-LINK olmadan UI geliştirmek ve test etmek için.

## Çalıştırma

VS Code: Run and Debug görünümünde **PC Simulator** seçilip F5. CMake Tools'ta hangi preset seçili olursa olsun `sim-debug` derlenir, uygulama 1024x600 bir pencerede Visual Studio hata ayıklayıcısı altında açılır. Log çıktısı Debug Console'dadır. Breakpoint, adım adım çalıştırma ve değişken izleme `Core/app` ve `Core/lib` kodunda çalışır.

Komut satırı:

```
cmake --preset sim-debug
cmake --build --preset sim-debug
build\sim-debug\Debug\Can_bus_LCD_Car_Screen.exe
ctest --preset sim-debug
```

İlk derleme SDL ve LVGL'i derlediği için birkaç dakika sürer; sonrakiler artımlıdır.

## Araç zinciri kararı: MSVC

| | |
|---|---|
| Derleyici | Visual Studio 2022 (MSVC), x64, CMake üreteci "Visual Studio 17 2022" |
| Pencere, thread, zaman | SDL **3.4.20**, `third_party/SDL` (submodule), kaynaktan statik derlenir; `SDL3.dll` taşınmaz |
| Test çatısı | Unity **v2.7.0**, `third_party/Unity` (submodule) + CTest |
| Hata ayıklayıcı | `cppvsdbg` (C/C++ eklentisi) |

MinGW seçilmedi: makinedeki MinGW (GCC 6.3, 32-bit) SDL3'ü kaynaktan derleyemiyor; MSVC kurulu ve SDL3'ü sorunsuz derliyor. Port kodu yalnızca SDL kullanır, Windows'a özgü çağrı yoktur.

Sonucu: `Core/app` ve `Core/lib` artık iki derleyiciyle (arm-none-eabi-gcc ve MSVC) derlenir. Derleyiciye özgü öznitelikler doğrudan yazılmaz, `driver/attr.h` makroları kullanılır (`ATTR_LARGE_RAM`, `ATTR_PRINTF`).

## Simülatör neyi nasıl taklit eder

| Arayüz | PC karşılığı | Dosya |
|---|---|---|
| `hal_display` | LTDC'nin yazılım modeli: arka plan rengi, iki katman, pencere, palet, color key, AL44 / ARGB piksel alfası, sabit katman alfası | `hal_display_sdl.c` |
| `hal_backlight` | Pencerenin parlaklığı; arka ışık açılmadan ekran karanlıktır | `hal_backlight_sim.c` |
| `hal_serial` (konsol) | stdout; giriş yok | `hal_serial_stdio.c` |
| `hal_time` | SDL saati | `hal_time_sdl.c` |
| `osal` | SDL thread, mutex, semafor; kuyruk bunlarla kurulu | `osal_sdl.c` |
| `board_t.framebuffer` | 256 KB statik dizi (hedefle aynı boyut) | `board.c` |
| `hal_can` | candump log dosyası, gerçek zamanlı replay (`SIM_CAN_REPLAY`) | `hal_can_replay.c` |

Thread modeli: ana thread "ekran donanımı"dır; saniyede 60 kez pencere olaylarını işler, katmanları birleştirip gösterir ve vsync semaforunu verir. Uygulama task'ları ayrı thread'lerdir ve `osal_start()` ile başlar. Gerçek donanımdaki gibi birleştirici, uygulamanın tamponlarını kilitlemeden okur.

### Hedeften farkları

Simülatörde doğru çalışan kod aşağıdaki konularda hedefte yine de sorun çıkarabilir:

- **Zamanlama ve performans:** PC çok hızlıdır. Çizim süresi, FPS, CPU yükü ve tearing yalnızca kartta ölçülür.
- **Öncelikler:** task'lar gerçek paralel thread'lerdir, öncelikler yok sayılır. (Veri yarışı olan kod burada daha çabuk bozulur; bu işe yarar.)
- **Bellek:** yığın ve heap sınırı yoktur; `monitor` yığın, heap ve CPU yükü satırlarını yazmaz. RAM bütçesi yalnızca hedef derlemesinin map dosyasından ve kart ölçümünden izlenir.
- **Color key:** palet aramasından sonra karşılaştırılır. Gerçek LTDC'nin davranışı doğrulanmadı (`docs/open_issues.md` #22); palet iki duruma da uyacak şekilde kurulduğu için görüntü aynıdır.
- **Modellenmeyenler:** piksel saati, porch'lar, FIFO underrun, panel renk / bakış açısı özellikleri, senkron satırı (bir kare tek seferde birleştirilir).

### Otomatik çalıştırma

`main()` ortak kaldığı için ayarlar ortam değişkenleriyle verilir:

| Değişken | Etki |
|---|---|
| `SIM_EXIT_AFTER_MS=<n>` | n ms sonra kendiliğinden kapanır |
| `SIM_SCREENSHOT=<dosya.bmp>` | Kapanırken son kareyi BMP olarak kaydeder |
| `SIM_CAN_REPLAY=<dosya.log>` | CAN hattı = bu candump logu, kayıttaki zamanlamayla; `APP_CAN_SOURCE_BOARD` ile kullanılır (`docs/can.md`) |
| `SIM_CAN_REPLAY_LOOP=0` | Logu bir kez oynatır (varsayılan: başa döner) |
| `SDL_VIDEODRIVER=dummy` | Pencere açmadan çalışır (SDL'in kendi değişkeni) |

Örnek (pencere açmadan 5 saniye çalıştır, görüntüyü kaydet):

```
set SDL_VIDEODRIVER=dummy
set SIM_EXIT_AFTER_MS=5000
set SIM_SCREENSHOT=out.bmp
build\sim-debug\Debug\Can_bus_LCD_Car_Screen.exe
```

## Birim testleri

`tests/` altında, yalnızca PC'de derlenir. Her test dosyası ayrı bir çalıştırılabilirdir ve yalnızca test ettiği modülü bağlar; modülün porttan beklediği fonksiyonlar `tests/support/stubs.c` içindedir (elle ilerletilen saat; `osal_delay_ms` saati ilerletir, kritik bölgeler boştur; `board_fatal`).

| Test | Kapsam |
|---|---|
| `status` | Her durum kodunun ayrı adı, bilinmeyen kod |
| `panel_desc` | HT0700EI02A zamanlamasının EK79001 sınırları içinde olması, 60 Hz, polariteler, güç sırası alt sınırları |
| `gfx` | Dikdörtgen doldurma ve kırpma (tampon dışına yazmama), çerçeve, palet kuralları (yalnızca indeks 0 siyah), renk küpü, gri rampa |
| `ui_core` | Gerçek LVGL ile: boş ekran tamamen şeffaf, renklerin palete eşlenmesi, koyu = şeffaf, ibre hareketinde kalıntı kalmaması, değişmeyen ekranın yeniden çizilmemesi |
| `can_timing` | bxCAN sınırlarıyla 54 MHz'de 50k–1M bit hızlarının tam çıkması, 500k = 6 x 18 tq, örnekleme noktası seçimi, imkansız hız ve hatalı argümanlar |
| `can_decode` | Intel / Motorola bit çıkarma (DBC numaralandırması), 64 bit sinyal, ölçek / ofset / işaret, "geçersiz" değeri, kısa çerçeve, kodlama gidiş-dönüş ve diğer bitlerin korunması, tablo denetimi (çakışma, ID aralığı), `vehicle_data`'ya yazma |
| `can_log` | candump satırı: 11 / 29 bit, boş ve remote çerçeve, en uzun satırın sığması, hatalı girdi |
| `can_source` | Flash replay: göreli zamanlama, zaman aşımı, döngü; üreteç: sürüş döngüsünün makullüğü, üretilen çerçevelerin çözülünce profile eşit olması, geride kalan tüketiciye eski periyotların yığılmaması |
| `vehicle_data` | Hiç gelmemiş / taze / bayat değer, zaman aşımı 0, geçersiz kılma, katalogdaki her sinyalin adı |
| `damper` | İbre sönümleme: ilk değerde atlama, kare hızından bağımsız adım cevabı, aşmama |

Yeni test eklemek: `tests/test_<ad>.c` yaz, `tests/CMakeLists.txt` içine `add_unit_test(<ad> LIBS <kütüphane>)` satırı ekle. VS Code'da "Test: sim-debug" görevi derleyip çalıştırır.
