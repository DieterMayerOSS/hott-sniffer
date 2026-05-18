# hott-sniffer

Passive **Graupner HoTT** telemetry bus sniffer for the RP2040 (Raspberry Pi Pico).

It listens on the single-wire HoTT bus — **receive only, it never drives the
line** — frames the byte stream by idle gaps, decodes polls and sensor
responses, verifies checksums and reports timing. Decoded output is printed to
the USB-CDC serial port.

It is meant as a debugging aid: to see what a real transmitter polls, what real
sensors answer, and to measure bus timing (poll-to-response delay, inter-byte
gaps) when developing HoTT firmware.

## Hardware / wiring

| HoTT bus | RP2040 |
|---|---|
| Telemetry signal line | GPIO 1 (UART0 RX) |
| GND | GND |
| — | USB to PC (decoded output) |

Tap the signal in parallel with the existing receiver/sensor connection. The
HoTT telemetry line is ~3.3 V logic and safe for the RP2040; if your setup
drives it at 5 V, add a level shifter or divider.

The bus is 19200 baud, 8N1, single-wire half-duplex, not inverted.

## Build

Needs the [pico-sdk](https://github.com/raspberrypi/pico-sdk) and an ARM
toolchain. On Windows with the pico-sdk VS Code install:

```
.\build.ps1            # build
.\build.ps1 -Clean     # full rebuild
.\build.ps1 -Flash     # build + copy UF2 to a Pico in BOOTSEL mode
```

Or directly with CMake:

```
cmake -B build -DPICO_SDK_PATH=/path/to/pico-sdk
cmake --build build
```

The result is `build/hott-sniffer.uf2`.

## Output

Open the USB-CDC serial port (any terminal, 115200 or auto). Example:

```
[   12345 ms] gap=18200  POLL binary  module=0x8C (Air ESC)
[   12345 ms] gap=4900   RESP binary  Air ESC  reply=4900 us  V=12.4 I=3.1 RPM=18600 Tesc=28C cap=420mAh  CRC=ok maxIB=210 us
[   12362 ms] gap=11000  POLL text    addr=0xC key=0xB (DOWN)
[   12362 ms] gap=5100   RESP text    esc=0  reply=5100 us  CRC=ok maxIB=480 us
                |Air ESC sensor      |
                | ...                |
```

`reply` is the gap from end-of-poll to start-of-response; `maxIB` is the
largest inter-byte gap inside a frame.

## Attribution

HoTT protocol decoding (frame layout, module IDs, checksum, key codes) is
derived from [msrc](https://github.com/dgatf/msrc) by Daniel Gorbea, and from
the Graupner "Sensorenschnittstelle V4.3" specification.

## License

GPL-3.0-or-later. See [LICENSE](LICENSE).
