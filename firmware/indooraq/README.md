# PINOUT


# ESP32-C3 SuperMini — Pin Overview

## LEFT (usb up)
| GPIO5 | GPIO, ADC1_CH5, PWM | Default SPI MISO / SPI SS |
| GPIO6 | GPIO, PWM | Default SPI MOSI |
| GPIO7 | GPIO, PWM | Default SPI SS |
| GPIO8 | GPIO, PWM | Onboard LED (active LOW), **Strapping pin**, I2C SDA |
| GPIO9 | GPIO, PWM | BOOT button, **Strapping pin**, I2C SCL |
| GPIO10 | GPIO, PWM | Default SPI SCK |
| GPIO20 | GPIO, PWM | Default UART RX |
| GPIO21 | GPIO, PWM | Default UART TX |

## RIGHT (usb up)
| 5V | 5V input/output | Connected to USB-C 5V rail |
| GND | Ground | Common ground |
| 3V3 | 3.3V input/output | From onboard regulator or external regulated 3.3V supply |
| GPIO4 | GPIO, ADC1_CH4, PWM | Default SPI SCK |
| GPIO3 | GPIO, ADC1_CH3, PWM | Analog capable |
| GPIO2 | GPIO, ADC1_CH2, PWM | **Strapping pin (boot mode)** — avoid |
| GPIO1 | GPIO, ADC1_CH1, PWM | Analog capable |
| GPIO0 | GPIO, ADC1_CH0, PWM | Analog capable |

---

## Strapping Pins

| Pin | Role | Recommendation |
|-----|------|---------------|
| GPIO2 | Boot mode selection | Avoid general use |
| GPIO8 | Onboard LED (active LOW) + boot strap | Use carefully |
| GPIO9 | BOOT button + boot strap | Avoid |

Strapping pins change state during reset and bootloader entry.

---

## PWM
All general-purpose GPIO pins support PWM output.

---

## Default Peripheral Mapping (Arduino Core)

### UART
| Signal | GPIO |
|--------|-----|
| RX | GPIO20 |
| TX | GPIO21 |

### SPI
| Signal | GPIO |
|--------|-----|
| MISO | GPIO6 |
| MOSI | GPIO7 |
| SCK | GPIO10 |
| SS | GPIO5 |

### I2C
| Signal | GPIO |
|--------|-----|
| SDA | GPIO8 |
| SCL | GPIO9 |

---

## Notes

- ESP32-C3 supports flexible pin multiplexing; interfaces can be remapped.
- Avoid strapping pins for critical peripherals when possible.
- Onboard LED is inverted logic (**LOW = ON**).
  It stays on through setup, then flashes once briefly every 10 seconds when healthy.
  Errors repeat every 2 seconds, with 150 ms on and 150 ms off per flash.
  In priority order, **3 flashes** mean Wi-Fi disconnected, **2** mean MQTT
  disconnected, and **4** mean a sensor initialization failure or other reported error.

## LD1030 radar motion sensor

The bedroom build enables the HLK-LD1030 on GPIO0. Other device IDs leave it
disabled. The `LD1030_PRESENT` setting is configuration, not a sensor health
check. With power off, connect V to the verified 3.3 V supply, G to common
ground, and O to GPIO0. The user reports a 3.3 V output that is HIGH on
motion; confirm the installed module's idle level and timing on the bench.
Allow up to 20 seconds after sensor power-up for stabilization. The output
represents motion/micro-motion, not guaranteed stationary presence.

For troubleshooting, `DEBUG` in `config.h` enables serial output at 115200 baud
once per second for each configured motion sensor. Each line shows the live GPIO
level (`0` or `1`) and the interrupt-captured `motion` state. Set `DEBUG` to
`0` and rebuild to disable these diagnostic lines. The two values are sampled at
slightly different times, so a transition can briefly make them differ.

The interrupt handler captures the latest edge, so multiple edges between
loop iterations may be lost; the motion fraction is an approximation. The
CO₂ LED uses the existing 30-minute hold after the latest captured motion
edge. The `ld1020_motion` and `gpio.ld1020_input` JSON fields and the MQTT
topic `<DEVICE_ID>/ld1020/motion_fraction` retain legacy names for deployed
consumers. Bedroom readings after the sensor replacement are LD1030 readings;
record the actual replacement date when installed.
