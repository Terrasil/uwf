# UWF 0.20.0 performance work

Linux gamepad reads now consume kernel input events in bounded batches and
publish on report boundaries. The previous changed-batch path attempted one
key-state query and eight axis queries; the new steady-state path needs only
the event read(s), with division/normalization limited to changed semantic axes.
Startup and overflow recovery still query current state. This is a reduction in
system-call count and arithmetic dependency chains, not a measured native
latency or throughput improvement. Physical-device benchmarks are still needed.
No hand-written SIMD, new polling thread or fast-math requirement. See the Linux kernel input event specification: https://docs.kernel.org/input/event-codes.html#ev-syn .

# UWF 0.19.0 performance work

## Method and design

CPU exposed by the Linux x86-64 VM: AMD EPYC 9V74 (Zen 4 class), GCC 14.2,
C++26 mode, -O3, no fast-math, no SIMD intrinsics, no handwritten assembly.
The kernel benchmark used no LTO and CPU affinity 2, alternated old/new code
within the same process, nine measurements of each. Numbers are medians,
with raw min/max in docs/benchmarks. This is a shared host, not a controlled
frequency or power laboratory. Inputs are synthetic and intentionally large
to measure throughput rather than OS I/O. Old code is the equivalent 0.18
pixel/checksum code and repeated use of the 0.18 scalar HID decoder.

Reference: https://uops.info/table.html and
https://uops.info/html-instr/VPMULLD_YMM_YMM_YMM.html .
For register-register 256-bit integer multiplication, Zen 4 data reports
3-cycle operand latency and reciprocal throughput 0.5 cycles/instruction;
other CPU families differ. This is not a prediction of the whole loop nor
a measurement of the 512-bit variant. The packed red/blue formulation
reduces three channel multiplications to two independent operations.
Exact division by 255 is replaced by shifts and additions of bounded
16-bit lane products, without changing floor rounding or cross-lane carries.
GCC vectorization reports and disassembly confirmed VPMULLD plus vector
shifts, adds and Boolean operations. SSE2 also benefits algorithmically.

EDID checksum uses an unsigned byte accumulator: its modular arithmetic
is exactly the requirement. GCC emitted VPADDB rather than widening every
byte into 32-bit lanes. The existing display parser and validation stay intact.

HID bulk read checks size, report ID and overlap once. Aligned fields use
unaligned-safe constexpr-width memcpy to native unsigned words on little
endian targets, or explicit wire-byte decoding on other byte orders.
The compiler emits independent vector loads and sign/zero extension;
byte shifts and OR dependency chains are removed on little endian.
For non-byte-aligned fields, the generic bit extraction loop keeps the
same exact signed results as the scalar API. This is a new optional bulk API,
not an assertion that all HID transports are faster.

Prepared mapping visits only populated mask bits with std::countr_zero.
One digital binding per semantic shares the same compact array for button,
hat or threshold, so the expanded API does not require three large arrays.
No dependent search through missing slots at read time. Dense mappings
benefit less. Virtual event queue compaction uses overlap-safe memmove and
O(1) truncation rather than repeatedly erasing tail entries.

## Synthetic kernel results (speed-up, old time / new time)

| Operation | SSE2 baseline | AVX2 allowed | Zen 4 tuning (AVX-512 allowed) |
|---|---:|---:|---:|
| Exact ARGB premultiplication (65,536 px) | 1.70x | 1.72x | 1.83x |
| EDID 128-byte checksum | 3.88x | 3.34x | 2.39x |
| HID 8-bit signed field (1,024 values) | 11.83x | 29.86x | 28.40x |
| HID 16-bit signed field (1,024 values) | 13.63x | 34.99x | 32.39x |
| HID 32-bit signed field (1,024 values) | 13.94x | 39.64x | 37.97x |
| HID 12-bit packed field (1,024 values) | 1.65x | 1.60x | 1.71x |

Time units: ns/pixel or ns/HID value, ns/whole EDID checksum.
Flags: -march=x86-64, -march=znver4 -mprefer-vector-width=256 -mno-avx512f,
and -march=znver4 respectively. These measurements do not show native input
latency, display refresh behavior, idle CPU usage, or SDL3-relative performance.
Do not equate 1,024-value HID batches with normal small gamepad reports.
The fastest vector width differs by kernel; portable distribution flags remain
the default, machine tuning is explicit.

Mapping microbenchmark (CPU 3, -march=znver4, two runs per version, each
median of 9, 1.5 million reads per measurement): sparse one-button mapping
35.39–37.97 ns old versus 13.71–14.02 ns new; eight bindings 40.19–41.22
versus 18.05–18.95 ns. Dense 30 bindings had variable old runs 50.34–75.57
ns and 49.34–49.72 ns new, so no robust dense improvement claim. No model database.

Memory (GCC x86-64, threading on, snapshots off): Input 96 B, WindowState 144 B,
Record 312 B, Platform 19,032 B, unchanged from 0.18. Mapping 608 -> 632 B
with two new digital sources. VirtualJoystick 600 -> 736 B with owned name
storage, generation and output callbacks. Only explicitly constructed virtual
devices incur those additional bytes.

## Empty headless frame

Nine alternating process runs, CPU 4, threading ON / snapshots OFF, -O3
-flto=auto (GCC default x86-64 ISA), 9 x 1M updates per run. Median of run medians:
UWF baseline 0.18.0 4.22480 ns vs UWF 0.19.0 3.95434 ns (-6.40% time).
Ranges overlap; shared-host noise is substantial. The final implementation
avoids a second traversal when an idle headless window is the sole window;
iteration uses explicit counts. This synthetic result does not establish a
native desktop latency improvement. Raw results: docs/benchmarks/frame.txt.

## Reproduction

Build UWF via CMake; run uwf_kernels_bench and (when enabled) uwf_mapping_bench.
For the exact ISA comparison without a desktop SDK, from the project root:

```bash
g++ -std=c++26 -O3 -march=znver4 -DUWF_HID=1 -Iinclude \
  -fopt-info-vec-optimized=vectorization.txt benchmarks/kernels.cpp \
  src/pixels.cpp src/hid_report.cpp -o kernels
./kernels
objdump -d -C -M intel kernels > kernels.asm
```

Other flags as above. Full compiler reports and run metrics are included.
