# ESP32 firmware setup

From the repository root, enter `firmware/indooraq` or `firmware/karmapt`.
Both sketches use the [shared build tools](arduino-tools/README.md).
For a new checkout, create the local Wi-Fi configuration without overwriting
an existing file.

```bash
cp -n wifi_secrets_example.h wifi_secrets.h
```

Edit `wifi_secrets.h` locally. Run `make setup` if you need to install
Arduino CLI, the ESP32 core or the sketch libraries. Run `make devices` to
list device IDs and `make help` to see the available targets.

For example, compile IndoorAQ with `make compile ID=playroom` or KarmaPT
with `make compile ID=ktemp` from the corresponding sketch directory.
Use `make upload ID=playroom PORT=/dev/ttyACM0` for USB or
`make ota ID=playroom` for Wi-Fi, substituting the correct device and port.
Both commands deploy immediately.

## Hardware references

- [Board pinouts](ESP32-pinout.md)
- [Soldering notes](soldering.md)
- [Archived IndoorAQ radar migration](../docs/archive/PLAN_LD1030.md)

The OLED and Wi-Fi diagnostic sketches are in the esptoys repository under
`firmware/board_test/` and `firmware/esp32testwifi/`. The motion diagnostic
remains in [motion_diagnostic](motion_diagnostic/).

## BOARDs
# ESP32 dev 
($5)
5VIN 3VOUT
decoupling output: 22 µF 
https://documentation.espressif.com/esp32-wroom-32_datasheet_en.pdf


https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32/esp32-devkitc/user_guide.html#id16


PINOUT
https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32/_images/esp32_devkitC_v4_pinlayout.png



ESP32-WROOM-32
A module with ESP32 at its core. For more information, see ESP32-WROOM-32 Datasheet.

EN
Reset button.

Boot
Download button. Holding down Boot and then pressing EN initiates Firmware Download mode for downloading firmware through the serial port.

USB-to-UART Bridge
Single USB-UART bridge chip provides transfer rates of up to 3 Mbps.

Micro USB Port
USB interface. Power supply for the board as well as the communication interface between a computer and the ESP32-WROOM-32 module.

5V Power On LED
Turns on when the USB or an external 5V power supply is connected to the board. For details see the schematics in Related Documents.

I/O
Most of the pins on the ESP module are broken out to the pin headers on the board. You can program ESP32 to enable multiple functions such as PWM, ADC, DAC, I2C, I2S, SPI, etc.

There are three mutually exclusive ways to provide power to the board:
    Micro USB port, default power supply
    5V and GND header pins
    3V3 and GND header pins

Use one and only one of the options above, otherwise the board and/or the power supply source can be damaged.


# ESP32-C3 Super Mini
($2)
5VIN 3VOUT
decoupling 5V input: 470 µF + 100 nF
decoupling 3V3 output: 10 µF + 100 nF
## SENSORS

# AM312 Mini Pyroelectric PIR 
3-12VIN, use: 5V
< .05 mA
https://www.image.micros.com.pl/_dane_techniczne_auto/cz%20am312.pdf
HT30 linear voltage regulator

# LD1020 Human Microwave Radar ($2)   
5VIN 3VOUT, use 5V!
< .05 mA
decoupling input: 10 µF + 100 nF 
https://rajguruelectronics.com/Product/21153/170624162821.pdf

# SHT40 Temperature, Humidity ($2)
3V
< .6 mA
decoupling input: 100 nF (104),optional 1 µF if cable >10 cm 
https://sensirion.com/products/catalog/SHT40

# SCD40 CO2 ($20)
3V (5V more stable? check datasheet, measure output - 3v3?)
< 100 mA
decoupling input: 1 µF + 100 nF
https://sensirion.com/products/catalog/SCD40


# BMP280 Pressure ($2)
3V
< .7 mA
decoupling input: 100 nF
https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bmp280-ds001.pdf

# TSL2591 Light ($4)
3V
< .6 mA
decoupling input: 100 nF
https://cdn-shop.adafruit.com/datasheets/TSL25911_Datasheet_EN_v1.pdf



## WIRING
I2C:
GPIO21 → SDA
GPIO22 → SCL

Power:
5V → LD1020 VIN
3V3 → all other sensors

I2C pullups on 2 sensors only 
(measure SDA-SCL resistance: 3-10 kΩ )

place ESP32 in the middle (short wires)
keep LD1020 sensor and wire away from I2C (RF noise)





Voltage Test (The "Sag" Check)

Measure with a multimeter while the device is fully assembled and running:

    No-Load: Measure charger output alone. Must be < 5.5V.

    Under-Load: Measure at the ESP32 VIN pin while WiFi is connecting.

        > 4.7V: Stable.

        < 4.5V: Your Nokia charger is too weak; ESP32 will likely brownout.

I2C Pull-up Check

Measure resistance between SDA and 3.3V (with power OFF):

    Target: 2kΩ to 10kΩ.

    If < 2kΩ (too many sensors with built-in resistors), the I2C bus may fail to communicate.

Heat Check

The SCD40 and the ESP32 generate heat.

    Rule: Mount the SHT40 (Temp) at the bottom or on a "stalk" away from the SCD40/ESP32 to prevent false high temperature readings.
    
    
    
    
    
    
