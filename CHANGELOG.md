# Changelog

## 1.0.0

- First release: BME280 and BMP280 on I2C (0x76, then 0x77), forced mode only, oversampling and IIR filter
  settable, Bosch's integer compensation (tested against the datasheet example and the floating-point
  reference formulas), sea-level pressure and altitude helpers.
- C99 core without Arduino headers, precompiled for ESP8266, ESP32, RP2040 (Cortex-M0+), ATmega328P and
  ATmega2560; Arduino adapter `bme280::Bme280` on TwoWire as source.
- Host tests: the core against a fake chip (init and address fallback, BMP280 detection, register order of a
  forced measurement, never normal mode, bus errors, a stuck chip) and the adapter through a TwoWire
  stand-in (repeated start, units, sampling kept on re-begin). Real firmware for Uno, Mega, D1 mini, ESP32 and
  Pico W against the packaged zip.
