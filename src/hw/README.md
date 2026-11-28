# src/hw

Yalnızca donanım sürücüleri: MCU çevre birimleri (RGB LCD, TWAI/CAN, LEDC/PWM,
GPIO, UART ...) ve panel / harici entegre sürücüleri.

- Uygulama mantığı veya kütüphane kodu burada bulunmaz.
- Pin atamaları sürücülerde sabit yazılmaz; `port/` içindeki kart tanımından gelir.
- `vendor/`: üretici SDK / HAL dosyaları.
