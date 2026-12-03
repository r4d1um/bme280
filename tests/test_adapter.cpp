// SPDX-License-Identifier: MIT
// Host test of the Arduino adapter (src/Bme280.cpp) against the fake chip through a TwoWire stand-in
// (tests/arduino): the I2C transactions it makes, units, BMP280, errors, sampling kept on re-begin.
#include <cmath>
#include <cstdio>

#include "Arduino.h"
#include "Bme280.h"
#include "Wire.h"
#include "fake_bme280.h"

uint32_t fakeMillis = 0;
TwoWire Wire;

static int failures = 0;
#define CHECK(c)                                                    \
  do {                                                              \
    if (!(c)) {                                                     \
      std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c);      \
      ++failures;                                                   \
    }                                                               \
  } while (0)

// the datasheet's calibration and raw sample (25.08 degC, 1006.53 hPa)
static void datasheet(FakeBme280& f) {
  const uint8_t tp[BME280_CALIB_TP_LEN] = {0x70, 0x6B, 0x43, 0x67, 0x18, 0xFC, 0x7D, 0x8E, 0x43, 0xD6, 0xD0, 0x0B,
                                           0x27, 0x0B, 0x8C, 0x00, 0xF9, 0xFF, 0x8C, 0x3C, 0xF8, 0xC6, 0x70, 0x17,
                                           0x00, 0x4B};
  const uint8_t h[BME280_CALIB_H_LEN] = {0x6A, 0x01, 0x00, 0x13, 0x29, 0x03, 0x1E};
  f.setCalib(tp, h);
  f.setRaw(519888, 415148, 30000);
}

int main() {
  FakeBme280 chip;
  datasheet(chip);
  Wire.target = chip.bus();
  bme280::Bme280 bme;  // on Wire

  CHECK(!bme.found());
  CHECK(bme.begin());
  CHECK(bme.found() && bme.address() == 0x76 && bme.hasHumidity() && bme.chipId() == 0x60);
  CHECK(Wire.repeatedStarts > 0);  // register reads use a repeated start

  bme280::Reading r{};
  CHECK(bme.read(r));
  CHECK(std::fabs(r.temperature - 25.08f) < 0.001f);
  CHECK(std::fabs(r.pressure - 1006.53f) < 0.01f);
  CHECK(r.humidity > 0 && r.humidity <= 100);
  CHECK(bme.lastError() == BME280_OK);
  CHECK(chip.forcedTriggers == 1);

  // sampling survives a re-begin (e.g. after a loose wire)
  CHECK(bme.setSampling(bme280::Oversampling::X2, bme280::Oversampling::X4, bme280::Oversampling::X1,
                        bme280::Filter::X2));
  CHECK(bme.begin());
  CHECK(bme.read(r));
  CHECK(chip.regs[0xF4] == ((2 << 5) | (3 << 2)) && chip.regs[0xF5] == (1 << 2));

  // a loose wire: read fails with a bus error, values NAN
  chip.present = false;
  CHECK(!bme.read(r));
  CHECK(bme.lastError() == BME280_E_BUS && std::isnan(r.temperature) && std::isnan(r.pressure));
  CHECK(!bme.begin() && !bme.found());
  chip.present = true;
  CHECK(bme.begin() && bme.read(r));

  // a BMP280 at 0x77: no humidity
  FakeBme280 bmp(BME280_CHIP_ID_BMP280);
  datasheet(bmp);
  bmp.address = 0x77;
  Wire.target = bmp.bus();
  bme280::Bme280 b2(Wire);
  CHECK(b2.begin() && b2.address() == 0x77 && !b2.hasHumidity());
  CHECK(b2.read(r) && std::isnan(r.humidity) && std::fabs(r.temperature - 25.08f) < 0.001f);

  // helpers
  CHECK(std::fabs(bme280::Bme280::altitude(1013.25f)) < 0.01f);
  CHECK(std::fabs(bme280::Bme280::seaLevelPressure(958.6f, 430.0f) - 1009.0f) < 0.1f);

  if (failures) {
    std::printf("%d check(s) failed\n", failures);
    return 1;
  }
  std::printf("adapter tests passed (I2C transactions through the TwoWire stand-in)\n");
  return 0;
}
