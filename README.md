# Bme280

Driver for the Bosch **BME280** (temperature, relative humidity, pressure) on I2C. A **BMP280**
(same registers, no humidity) is detected and works too; humidity is then `NAN`.

- **Forced mode only:** the sensor sleeps between readings and measures only when asked. At one
  reading a minute it doesn't warm itself up, which matters for outdoor and reference sensors.
- Finds the sensor at **0x76, then 0x77**, soft-resets it and waits for its calibration copy.
- **Bosch's integer compensation**, tested against the datasheet example and the floating-point
  reference formulas (1140 points: max 0.005 °C, 0.07 Pa, 0.008 %RH apart).
- Oversampling and IIR filter settable; default 1x everywhere, filter off (Bosch's "weather
  monitoring" setting).
- Helpers for sea-level pressure and altitude.

The chip logic is a precompiled C99 core (`bme280_core.c`: no Arduino, no malloc); the Arduino
adapter `Bme280.cpp` only does `Wire`, so the core also works with ESP-IDF, the Pico SDK or Linux
I2C (`/dev/i2c-*`).

## Platforms

| Target | Folder in the Arduino zip | Compiler |
|---|---|---|
| ESP8266 (core 3.1.x) | `src/esp8266/` | xtensa-lx106-elf GCC 10.3 (esp-quick-toolchain, compiler of core 3.1.2) |
| ESP32 (core 2.0.x and 3.x) | `src/esp32/` | xtensa-esp32-elf GCC 8.4 (crosstool-NG esp-2021r2-patch5, compiler of core 2.0.17) |
| Uno / Nano / Pro Mini | `src/atmega328p/` | avr-gcc 7.3 (Ubuntu `gcc-avr`, same GCC as AVR core 1.8.6) |
| Mega 2560 | `src/atmega2560/` | avr-gcc 7.3 (Ubuntu `gcc-avr`, same GCC as AVR core 1.8.6) |
| Pico, Pico W (RP2040; arduino-pico, Arduino mbed) | `src/cortex-m0plus/` | Arm GNU Toolchain 13.2.Rel1 |
| Linux x86_64 (tests, PC tools) | `.tar.gz` | gcc |

Every microcontroller also has a `Bme280-<v>-<target>.tar.gz` (`include/` + `lib/libBme280.a`) for the
pico-sdk, ESP-IDF or CMake. Other targets (STM32, nRF …): build `src/bme280_core.c` and pass a bus with your
I2C functions.

## Use it (Arduino)

Download `Bme280-<v>-arduino.zip` from the release `v<v>` and install it as a library
(or pass its folder to `arduino-cli compile --libraries`).

```cpp
#include <Wire.h>
#include <Bme280.h>

bme280::Bme280 bme;  // on Wire; bme280::Bme280 bme(Wire1) for another bus

void setup() {
  Serial.begin(115200);
  Wire.begin();
  if (!bme.begin()) Serial.println("no BME280/BMP280 at 0x76 or 0x77");
}

void loop() {
  bme280::Reading r;
  if (bme.read(r)) Serial.printf("%.2f C  %.1f %%RH  %.2f hPa\n", r.temperature, r.humidity, r.pressure);
  else bme.begin();  // loose wire: look for it again
  delay(60000);
}
```

| Call | Returns |
|---|---|
| `begin(address = 0)` | `true` when found (0 = try 0x76, then 0x77); keeps the sampling set before |
| `read(Reading&)` | one forced measurement (~10 ms at 1x); `temperature` °C, `pressure` hPa at the sensor, `humidity` %RH (`NAN` on a BMP280) |
| `setSampling(t, p, h, filter)` | `Oversampling::Skip/X1…X16`, `Filter::Off/X2…X16` |
| `hasHumidity()`, `address()`, `chipId()` | what was found |
| `lastError()` | `BME280_OK`, `BME280_E_BUS`, `_NOT_FOUND`, `_TIMEOUT`, `_NOT_INIT` |
| `seaLevelPressure(hPa, m)`, `altitude(hPa, seaLevelHpa)` | barometric formula |

## Use it (plain C)

```c
#include "bme280_core.h"

static int my_read(void *ctx, uint8_t addr, uint8_t reg, uint8_t *buf, uint8_t len);  /* 0 = ok */
static int my_write(void *ctx, uint8_t addr, uint8_t reg, uint8_t value);
static void my_delay(void *ctx, uint32_t ms);

bme280_dev dev;
bme280_bus bus = { my_read, my_write, my_delay, NULL };
if (bme280_init(&dev, &bus, 0) == BME280_OK) {
    bme280_reading r;
    if (bme280_read(&dev, &r) == BME280_OK)
        printf("%ld.%02ld C\n", (long)r.temperature / 100, (long)abs(r.temperature % 100));
}
```

`bme280_reading` is fixed point: `temperature` in 0.01 °C, `pressure` in Pa × 256, `humidity` in
%RH × 1024, with `has_pressure` / `has_humidity`. The pure functions (`bme280_parse_calib`,
`bme280_compensate_t/_p/_h`) are exported for tests and custom drivers.

## Notes

- **SPI** is not supported (I2C only); the BME680 and BMP388 are different chips.
- **Self-heating:** don't run the sensor in normal mode with a short standby time; each
  measurement warms the die a little. Forced mode once a minute keeps it at ambient. Mount the
  microcontroller and its regulator **outside** the sensor's housing (radiation shield), the
  breakout on a cable of up to about 1 m at 100 kHz.
- **Humidity near 100 %:** like every capacitive sensor, the BME280 can stay saturated for a
  while after condensation; it dries out again by itself.
- **Pressure** is the station pressure at the sensor. For a weather report reduce it with
  `seaLevelPressure(p, elevation)`.

## Build

```sh
make test            # host tests (ASan/UBSan): the core against a fake chip (tests/fake_bme280.h),
                     # the adapter through a TwoWire stand-in (tests/arduino)
make package         # .a per target, Arduino zip, tarballs, SHA256SUMS in build/pkg/
make firmware-check  # real firmware for Uno, Mega, D1 mini, ESP32 and Pico W against the zip (arduino-cli)
make NO_ARM=1 NO_AVR=1 FW_BOARDS=esp8266:esp8266:d1_mini firmware-check   # with fewer compilers
```

Toolchains: `tools/toolchains.sh` (ESP compilers, adds nothing to your system outside `~/.cache`),
`sudo apt install gcc-avr avr-libc`, the [Arm GNU Toolchain](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads)
13.2.Rel1 and [arduino-cli](https://arduino.github.io/arduino-cli/) with the cores listed in
`.github/workflows/ci.yml`. The packages are reproducible: the same compilers give byte-identical files.

## Releases

The version lives in `library.properties` (and `BME280_VERSION`, checked by `make version-check`); each
version has a section in `CHANGELOG.md`. When a raised version reaches `main`, CI builds everything and
publishes release `v<version>` with the packages and `SHA256SUMS`.

## License and disclaimer

MIT, see [LICENSE](LICENSE). Provided as is, without warranty. The readings are for hobby weather
and garden use; they are not calibrated measurements and must not be used where an error could
harm people or property.
