#!/bin/bash
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
out=$(realpath -m "${1:-build-headless}")
mode=${2:-full}
std=${3:-c++26}
mkdir -p "$out"
cd "$out"
prefix=UWF
rm -f -- lib.a
common=(-std="$std" -O3 -flto=auto -fno-exceptions -fno-rtti -pthread -I"$root/include")
on=1; th=1; sn=1
[[ "$mode" == nosnap ]] && sn=0
[[ "$mode" == min ]] && { on=0; th=0; sn=0; }
for i in THREADING SNAPSHOTS GAMEPAD JOYSTICK HID HAPTICS MONITOR_CONTROL DIALOGS OPENGL DX12 VULKAN REFLECTION; do
 case "$i" in THREADING) n=$th;; SNAPSHOTS) n=$sn;; OPENGL|DX12|VULKAN|REFLECTION) n=0;; *) n=$on;; esac
 common+=("-D${prefix}_$i=$n")
done
files=(platform display display_other native_common wake devices devices_mobile device_watch headless)
if [[ $on == 1 ]]; then files+=(monitor_control joystick dialog hid hid_report hid_decoder haptics gamepad); fi
[[ -f "$root/src/pixels.cpp" ]] && files+=(pixels)
objects=()
for f in "${files[@]}"; do g++ "${common[@]}" -c "$root/src/$f.cpp" -o "$f.o"; objects+=("$f.o"); done
ar rcs lib.a "${objects[@]}"
tests=(fast wait input buttons appearance display window_features extensions devices)
[[ "$sn" == 1 ]] && tests+=(core error_api)
[[ "$on" == 1 ]] && tests+=(virtual_joystick hid_report virtual_aux evdev_pad)
for f in virtual_registry pixels input_extended; do [[ -f "$root/tests/$f.cpp" ]] && { [[ "$f" == virtual_registry && $on == 0 ]] || tests+=("$f"); }; done
for f in "${tests[@]}"; do g++ "${common[@]}" "$root/tests/$f.cpp" lib.a -o "$f"; "./$f"; echo "PASS: $f"; done
echo "${#tests[@]} tests passed"
for f in frame core; do g++ "${common[@]}" "$root/benchmarks/$f.cpp" lib.a -o "bench_$f"; done
g++ "${common[@]}" "$root/examples/example.cpp" lib.a -o example
