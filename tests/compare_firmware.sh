#!/bin/bash
# Builds this module's firmware from two commits and checks that it came out the same:
#   tests/compare_firmware.sh <west workspace> <zmk config dir> <out dir> <base commit> [<commit>, default HEAD]
# Four variants on nrf52840dk/nrf52840, with a ZMK config that gives these shields their pins on the DK: the e-paper
# and the joystick, every shield, a split's central and its peripheral. Each one's zephyr.dts, .config, zmk.bin and
# zmk.hex must be byte for byte the same at both commits. Both are built from one folder, <out dir>/module, as the
# outputs carry the module's path; a variant already built in <out dir> for that commit is not built again.
# Run it where west builds ZMK: the workspace's own environment, or the zmkfirmware/zmk-build-arm image. The
# workspace is only read (Zephyr's cache goes to <out dir>/cache).
set -euo pipefail
mkdir -p "$3"
ws=$(realpath "$1") cfg=$(realpath "$2") out=$(realpath "$3")
repo=$(git -C "$(dirname "$0")" rev-parse --show-toplevel)
base=$(git -C "$repo" rev-parse --verify "$4^{commit}")
head=$(git -C "$repo" rev-parse --verify "${5:-HEAD}^{commit}")
variants=(
  "dk|epaper_gdey0213b74 joystick|"
  "all|epaper_gdey0213b74 oled_ssd1305 screen_detect joystick trackball pogo_detect|"
  "central|epaper_gdey0213b74 joystick|-DCONFIG_ZMK_SPLIT=y -DCONFIG_ZMK_SPLIT_ROLE_CENTRAL=y"
  "periph|epaper_gdey0213b74|-DCONFIG_ZMK_SPLIT=y -DCONFIG_ZMK_SPLIT_ROLE_CENTRAL=n"
)

cd "$ws"
for c in "$base" "$head"; do
  rm -rf "$out/module" && mkdir -p "$out/module" && git -C "$repo" archive "$c" | tar -x -C "$out/module"
  for v in "${variants[@]}"; do
    IFS='|' read -r name shields args <<< "$v"
    [ -f "$out/$c/$name/zephyr/zmk.hex" ] && continue
    west build -p -s zmk/app -d "$out/$c/$name" -b nrf52840dk/nrf52840 -- -DSHIELD="$shields" \
      -DZMK_EXTRA_MODULES="$out/module" -DZMK_CONFIG="$cfg" -DZephyr_DIR="$ws/zephyr/share/zephyr-package/cmake" \
      -DUSER_CACHE_DIR="$out/cache" $args > "$out/$c-$name.log" 2>&1 || { echo "$name failed at $c: $out/$c-$name.log"; exit 1; }
  done
done

status=0
for v in "${variants[@]}"; do
  name=${v%%|*}
  for f in zephyr/zephyr.dts zephyr/.config zephyr/zmk.bin zephyr/zmk.hex; do
    a=$(shasum -a 256 < "$out/$base/$name/$f") b=$(shasum -a 256 < "$out/$head/$name/$f")
    if [ "$a" = "$b" ]; then echo "same      $name $f ${a%% *}"; else echo "DIFFERENT $name $f ${a%% *} ${b%% *}"; status=1; fi
  done
done
exit $status
