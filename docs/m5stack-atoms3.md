# Connecting Zehnder Comfoair Q with M5Stack Atoms3 Lite + Mini CAN Unit

Before you start, make sure you have already flashed the firmware on the ESP32 board. If you haven't done that yet, please follow the instructions in the [README](../README.md).

## Components

- [M5Stack Atoms3 Lite ESP32S3](https://docs.m5stack.com/en/core/AtomS3%20Lite)
- [M5Stack Mini CAN Unit (TJA1051T/3)](https://docs.m5stack.com/en/unit/Unit-Mini%20CAN)
- 4-pin grove cable to connect Mini CAN with AtomS3 (included with the Mini CAN unit)
- 4x male-male Dupont jumper cables (example uses the [24AWG 4-CORE Shielded Cable](https://docs.m5stack.com/en/accessory/cable/24awg_cable))
- USB-C cable to connect the board to your computer

## How

1. Connect the Dupont jumper cables to the Zehnder ventilation unit (see diagram below).
![Zehnder CAN connection with jumper cables](./m5stack-atoms3-1.jpg)
2. Connect the other side of the Dupont jumper cables with Mini CAN unit (see diagram below). Make sure you connect the cables correctly.
![Mini CAN unit connection with jumper cables](./m5stack-atoms3-2.jpg)
1. Connect the Mini CAN unit with the M5Stack Atoms3 Lite board using the 4-pin grove cable.

Here is a picture of the finished setup:
![AtomS3 Lite + Mini CAN connected to Zehnder ComfoAir Q](./m5stack-atoms3-3.jpg)


### Connection diagram

```

|-----------------+                                    +-------------+
|                 |     +----------------------+       |             |
|   [ComfoAir]    |     |       [MiniCan]      |       |  [ESP32S3]  |
|                 |     |     [TJA1051T/3]     | Grove |             |
| (red)       12V o-----o HV               RXD o=======o GPIO1       |
| (black)     GND o-----o GND              TXD o=======o GPIO2       |
| (white)   CAN_L o-----o CAN_L             5V o=======o 5V          |
| (yellow)  CAN_H o-----o CAN_H            GND o=======o GND         |
|                 |     |                      |       |             |
|-----------------+     +----------------------+       +-------------+
```

## Settings read from the unit

`packages/unit_readback.yml` shows the alarm flag, active error numbers, temperature
and humidity control settings, fixed target temperatures and the airflow per level.
It reads at boot, every 5 minutes and on `Refresh Settings`.

### Editing airflow per level

Low, Medium and High can be changed. **These are the installer's commissioned
settings and affect the ventilation balance.** Turn on `Airflow Editing Unlocked`
first (it locks again after 5 minutes). Values outside the unit's own limits or
step, or that break Away <= Low <= Medium <= High, are refused. The first values
ever read are kept and `Restore Original Airflow` writes them back. Changing a
value does not switch the fan to that level.

## Graphs

Builds from `zehnder-comfoair-q-m5stack-atoms3.yml` serve temperature, airflow and
humidity graphs at `http://q600.local/graphs`. The device keeps one sample a
minute for 24 hours in RAM, so the history is lost when it restarts.

The build also polls an Awair Element (`awair_url` in `secrets.yaml`) for bedroom
temperature, humidity and CO2.

## Status LED

The first matching row wins. "No data" means nothing received 15 s after boot, or 60 s of silence later on.

| LED | Meaning |
|-----|---------|
| Rainbow sweep, two white flashes | Booting |
| Purple, pulsing | Firmware update over Wi-Fi in progress |
| Red, fast blink | Device error |
| Red and blue, alternating | No data from the ventilation unit, Wi-Fi is connected |
| Red, slow blink | No data from the ventilation unit and no Wi-Fi |
| White, slow blink | Ventilation data fine, but no Wi-Fi |
| Yellow, slow blink | Home Assistant (or another API client) not connected |
| Green, very dim | All fine |

Turn the `Status Led` switch off to keep the LED dark, including the boot pattern.
