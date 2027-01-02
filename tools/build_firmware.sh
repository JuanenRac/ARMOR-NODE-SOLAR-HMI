#!/usr/bin/env bash
# ARMOR-NODE-SOLAR-HMI - builds one variant of the firmware inside the ESP-IDF container and makes one file that is written at address 0.
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#
#   bash tools/build_firmware.sh NAME [VARIANT_FILE ...]      for example: rev1-newpanel   or   rev3-newpanel variants/rev3   or   rev1-newpanel-wifi variants/wifi   or   rev3-newpanel-wifi variants/rev3 variants/wifi
#
# SOLAR_SETTINGS, when set, holds extra lines "CONFIG_SOLAR_NAME=value" separated by ";" to try another pin or timing without touching the code.
set -euo pipefail
name="$1"
shift
defaults="sdkconfig.defaults"
for file in "$@"; do
  defaults="$defaults;$file"
  if [ "$file" = "variants/wifi" ]; then export SOLAR_WIFI=1; fi
done
build="build/$name"
mkdir -p "$build" out
if [ -n "${SOLAR_SETTINGS:-}" ]; then
  : > "$build/extra"
  IFS=';' read -ra lines <<< "$SOLAR_SETTINGS"
  for line in "${lines[@]}"; do
    [[ "$line" =~ ^CONFIG_SOLAR_[A-Z0-9_]+=(y|n|-?[0-9]{1,6})$ ]] || { echo "not a setting of the screen: $line" >&2; exit 1; }
    echo "$line" >> "$build/extra"
  done
  defaults="$defaults;$build/extra"
fi
# the component versions are the ones of the lock kept in the repository: a build that has to change it is refused
lock="dependencies.lock"
if [ "${SOLAR_WIFI:-}" = "1" ]; then lock="dependencies.lock.wifi"; fi
cp "$lock" "$build/lock.before"
idf.py -B "$build" -D SDKCONFIG="$build/sdkconfig" -D "SDKCONFIG_DEFAULTS=$defaults" build
cmp "$lock" "$build/lock.before" || { diff "$build/lock.before" "$lock" >&2 || true; echo "COMPONENT_LOCK=CHANGED ($lock): commit the new lock with the change that needs it" >&2; exit 1; }
version="$(python -c 'import json; print(json.load(open("armor.project.json", encoding="utf-8"))["version"])')"
out="$PWD/out/armor-solar-hmi-$version-$name-complete.bin"
(cd "$build" && python -m esptool --chip esp32p4 merge_bin -o "$out" @flash_args)
cp "$build/armor_solar_hmi.bin" "out/armor-solar-hmi-$version-$name-app.bin"
grep -E '^CONFIG_(SOLAR_|ESP32P4_SELECTS|ESP32P4_REV_MIN_FULL|SPIRAM_TRY_ALLOCATE|SPIRAM_MALLOC|FREERTOS_TASK_CREATE|CACHE_L2|LV_USE_CUSTOM_MALLOC|ESP_HOSTED_HOST_SDIO_|ESP_HOSTED_HOST_TRANSPORT)' "$build/sdkconfig" > "out/armor-solar-hmi-$version-$name-settings.txt"
cat "out/armor-solar-hmi-$version-$name-settings.txt"
# Where the static memory of the image goes (measured by the linker, not on a board): totals, per library, per file and the largest variables in the internal and external RAM.
size_report="out/armor-solar-hmi-$version-$name-size.txt"
{
  idf.py -B "$build" size
  idf.py -B "$build" size-components
  idf.py -B "$build" size-files
  echo "largest variables (address, bytes, kind, name)"
  riscv32-esp-elf-nm -C -S --size-sort -r "$build/armor_solar_hmi.elf" | awk '$3 ~ /^[bBdDsSgG]$/' > "$build/variables.txt"
  head -n 120 "$build/variables.txt"
} > "$size_report"
cat "$size_report"
# A budget for the static data in the internal memory (.data and .bss): 60 KB; the Wi-Fi image uses about 55.5 KB and the others about 51 KB. Raising it is a decision.
static_bytes="$(riscv32-esp-elf-size -A "$build/armor_solar_hmi.elf" | awk '$1 == ".dram0.data" || $1 == ".dram0.bss" { sum += $2 } END { print sum + 0 }')"
echo "static data in the internal memory: $static_bytes bytes (budget 61440)"
[ "$static_bytes" -gt 0 ] && [ "$static_bytes" -le 61440 ] || { echo "STATIC_RAM=FAIL" >&2; exit 1; }
(cd out && sha256sum ./*.bin > SHA256SUMS)
echo "FIRMWARE=BUILT $name"
