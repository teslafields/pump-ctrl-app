# ESP32-C3 Water Tank & Pump Controller

A Zephyr RTOS application for the **01Space ESP32-C3 "0.42 OLED"** board that
monitors a water tank and drives a 5 V pump through a MOSFET module, showing
live readings on the onboard SSD1306 OLED and over the serial console.

## Diagram

```
            .───────────────────.
           /                     \
   .──────┴──.                    \
   | ToF  in |                 .───┴─┐
   |       v |                 |  P  |=== (out)
   | 2L tank |                 |     |=== (in) ──.
   |         |                 '─────'            \
   |_________|                                 .───┴────────.
                                               | Water src  |
                                               |   [===]    |
                                               |____________|
```

## Hardware

| Device | Bus / Pin | Address | Role |
| :--- | :--- | :--- | :--- |
| SSD1306 OLED (72x40) | I2C0 | — | Dashboard display |
| SHT3x | I2C0 (SDA `IO5`, SCL `IO6`) | `0x44` | Temperature & humidity |
| INA219 | I2C0 | `0x40` | Bus voltage, current, power |
| VL53L4CD | I2C0 | `0x29` | Time-of-flight distance (water level) |
| Pump MOSFET gate | GPIO `IO3` (active high) | — | Pump ON/OFF |
| BOOT button | GPIO `IO9` (active low) | — | Manual pump toggle |

For the full schematic, pin-by-pin connections, and the pre-power-on safety
checklist, see **[docs/wiring_schematic.md](docs/wiring_schematic.md)**.

## What it does

- Draws a dashboard on the OLED: temperature/humidity, voltage/current, pump
  state, and distance.
- Pressing the **BOOT** button toggles the pump (debounced).
- Logs a one-line status summary over the serial console.

### Timing and safety behavior

- **Main loop / UI:** refreshes every 100 ms (and immediately when the pump is
  toggled).
- **Environmental sensor:** the SHT3x is read once per second. It runs in
  single-shot mode, so it is deliberately polled slowly to avoid self-heating.
- **Serial log cadence:** every 1000 ms normally, but **100 ms while the pump is
  on** for closer monitoring, plus an immediate line on any pump state change.
- **Pump run-time fail-safe:** the pump is forced OFF after
  `PUMP_MAX_RUN_MS` (10 s) regardless of anything else. Defined in
  [`src/pump.c`](src/pump.c).
- **Level interlock:** while the pump is on, a valid distance reading below
  `PUMP_STOP_DISTANCE_MM` (70 mm) stops the pump immediately. Defined in
  [`src/main.c`](src/main.c) — the threshold is provisional and meant to be
  tuned against the real rig.

## Source layout

| Path | Purpose |
| :--- | :--- |
| `src/main.c` | Application loop: sensor reads, UI update, logging, interlock |
| `src/sensor.c` / `.h` | SHT3x, INA219, and VL53L4CD drivers/glue |
| `src/sensor_convert.c` / `.h` | Pure value-conversion helpers (unit tested) |
| `src/pump.c` / `.h` | MOSFET gate control, button handling, fail-safe timer |
| `src/ui.c` / `.h` | SSD1306 dashboard rendering |
| `src/vl53l4cd/` | STMicroelectronics VL53L4CD ULD + Zephyr platform layer |
| `boards/esp32c3_042_oled.overlay` | Devicetree: sensors, button, pump gate |
| `dts/bindings/app,pump-gate.yaml` | Binding for the application-owned pump GPIO |
| `tests/sensor_convert/` | `ztest` unit tests for the conversion helpers |

## Building and flashing

From a configured Zephyr/west environment:

```sh
west build -b esp32c3_042_oled .
west flash --esp-device /dev/ttyACM0
```

Serial output is on the USB Serial/JTAG CDC ACM console.

```sh
west espressif monitor -p /dev/ttyACM0
```

## Tests

The pure conversion logic is covered by unit tests that run on `native_sim`:

```sh
west twister -T tests/sensor_convert -p native_sim
```
