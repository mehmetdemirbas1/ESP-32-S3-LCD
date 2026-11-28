#!/usr/bin/env bash
# One-time host setup for flashing and debugging the ESP32-S3 on Linux.
# Needs root:   sudo bash tools/setup_linux_host.sh
#
#   - serial port access (/dev/ttyACM*, /dev/ttyUSB*): user into the "uucp" group
#   - OpenOCD over the ESP32-S3 built-in USB-JTAG: udev rule from openocd-esp32
#   - QEMU (ESP-IDF "QEMU" button): libslirp
set -euo pipefail

if [ "$(id -u)" -ne 0 ]; then
    echo "Run with sudo: sudo bash $0" >&2
    exit 1
fi
user="${SUDO_USER:-$USER}"
home="$(getent passwd "$user" | cut -d: -f6)"

usermod -aG uucp "$user"
echo "added $user to group uucp (log out and in again)"

rules="$(ls "$home"/.espressif/tools/openocd-esp32/*/openocd-esp32/share/openocd/contrib/60-openocd.rules | head -n1)"
install -m 644 "$rules" /etc/udev/rules.d/60-openocd.rules
udevadm control --reload-rules
udevadm trigger
echo "installed /etc/udev/rules.d/60-openocd.rules"

if command -v pacman >/dev/null; then
    pacman -S --needed --noconfirm libslirp
elif command -v apt-get >/dev/null; then
    apt-get install -y libslirp0
fi
echo "done. Then, as $user: . ~/esp/esp-idf/export.sh && python \$IDF_PATH/tools/idf_tools.py install qemu-xtensa"
