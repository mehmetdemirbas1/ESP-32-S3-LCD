# ESP32-S3 LCD Gösterge Ekranı

STM32F767 ile yapılan CAN bus araç gösterge ekranının ESP32-S3-WROOM-1 **N16R8**
(16 MB Flash, 8 MB Octal PSRAM) üzerine taşınması.

## Klasör yapısı

```
doc/            belgeler (Türkçe)
src/
  app/          uygulama: donanımdan tamamen bağımsız
  hw/           yalnızca donanım sürücüleri
    vendor/     üretici SDK / HAL dosyaları (değiştirilmez)
  lib/          kütüphaneler (dış kütüphaneler git submodule)
  port/         porting: kart, OSAL, kütüphane portları (app/lib ↔ hw köprüsü)
tools/          yardımcı betikler (görsel/font üretimi, log araçları vb.)
cmake/          CMake modülleri ve yardımcı betikler
ide/vscode/     VS Code çalışma alanı (workspace)
```

Katman kuralı: `app → lib → port → hw → hw/vendor`. `app` içinde donanım,
SDK veya RTOS başlığı include edilmez; donanıma yalnızca `port` arayüzleri
üzerinden ulaşılır.

## Yeni klonda

```
git submodule update --init --recursive
```

ESP-IDF v6.1.1 sistemde kuruludur (`~/esp/esp-idf`). Her terminalde ortamı yüklemek için:

```
. ~/esp/esp-idf/export.sh      # bash/zsh
source ~/esp/esp-idf/export.fish  # fish
```

VS Code: `ide/vscode/ESP32-S3-LCD.code-workspace` dosyasını açın.
