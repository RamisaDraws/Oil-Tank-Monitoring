# Oil Tank Monitoring System

A real-time industrial oil tank monitoring system built on the **RP2040 microcontroller**, using an ultrasonic sensor to measure oil levels and transmit live data to a **Node-RED dashboard** over **Modbus RTU**. The system supports multi-tank monitoring, configurable tank dimensions, threshold-based RGB LED warnings, and EEPROM-persistent settings.

> Group 10 — Ramisa Nawar (Interfacing/Firmware), Yu Wei Ng (Modbus + Node-RED), Yu Chyng Yong (Node-RED)

![System Overview](images/hero.jpeg)

---

## Features

- **Live measurements** — ultrasonic ranger computes oil height, volume, and fill percentage in real time
- **Modbus RTU communication** — RP2040 acts as a Modbus slave; Node-RED master polls input registers and writes holding registers
- **Node-RED dashboard** — two-tab UI showing animated tank fill levels, live readings, and user configuration
- **RGB LED warning system** — 5-colour NeoPixel strip (green → red) driven by configurable fill-percentage thresholds
- **EEPROM persistence** — tank dimensions and Slave ID survive power cycles; magic-number initialisation prevents corrupt reads on first boot
- **Hardware button controls** — Button A resets to factory defaults; Button B saves current configuration to EEPROM
- **Multi-tank support** — two independent RP2040 units (Slave ID 12 and 13) monitored from a single dashboard

---

## Hardware

| Component | Purpose |
|-----------|---------|
| Edu Pico Board (RP2040) × 2 | Microcontroller |
| Ultrasonic Ranger | Distance / oil level measurement |
| NeoPixel RGB LED strip (5 LEDs) | Visual fill-level indicator |
| Push buttons × 2 | Save (Button B) and Reset (Button A) |
| RS-485 module | Modbus RTU serial communication |

![Hardware Setup](images/hardware_setup.jpeg)

---

## System Architecture

```
┌─────────────────────┐        Modbus RTU (RS-485)         ┌──────────────────┐
│   RP2040 (Slave 12) │ ◄────────────────────────────────► │                  │
│  - Ultrasonic       │                                    │  Node-RED Master │
│  - NeoPixel LEDs    │        Modbus RTU (RS-485)         │  Dashboard       │
│   RP2040 (Slave 13) │ ◄────────────────────────────────► │                  │
└─────────────────────┘                                    └──────────────────┘
```

---

## Modbus Register Map

![Modbus Registers](images/modbus_registers.png)

### Input Registers (read-only, populated by firmware)

| Register | Address | Description |
|----------|---------|-------------|
| `DISTANCE_IREG` | 100 | Raw ultrasonic distance (cm) |
| `OIL_HEIGHT_IREG` | 101 | Computed oil height (cm) |
| `OIL_VOL_IREG` | 102 | Computed oil volume (L) |
| `OIL_PERCENT_IREG` | 103 | Fill percentage (%) |
| `TANK_HEIGHT_IREG` | 104 | Active tank height (cm) |
| `TANK_DIA_IREG` | 105 | Active tank diameter (cm) |
| `SLAVE_ID_IREG` | 99 | Current Slave ID |

### Holding Registers (read/write, set from Node-RED)

| Register | Address | Default |
|----------|---------|---------|
| `TANK_HEIGHT_HREG` | 200 | 35 cm |
| `TANK_DIA_HREG` | 201 | 19 cm |
| `SLAVE_ID_HREG` | 203 | 12 / 13 |

---

## Firmware Overview

The microcontroller firmware (`main.cpp`) is written in **C** for the RP2040 using the Arduino IDE with the following libraries:

- `Adafruit_NeoPixel` — RGB LED control
- `ModbusSerial` — Modbus RTU slave
- `EEPROM` — persistent configuration storage
- `Ultrasonic` — distance measurement

### Key logic

**Oil level calculation:**
```c
int oilHeight  = tankHeight - distance;
int volume     = (3.1416 * radius * radius * oilHeight) / 1000;
int percentFull = (oilHeight * 100) / tankHeight;
```

**EEPROM initialisation (magic number pattern):**
```c
const uint8_t MAGIC_NUMBER      = 0xAA;
const uint8_t MAGIC_NUMBER_ADDR = 63;

if (EEPROM.read(MAGIC_NUMBER_ADDR) != MAGIC_NUMBER) {
    // First boot — write defaults
    EEPROM.write(EEPROM_TANK_HEIGHT_ADDR, DEFAULT_TANK_HEIGHT);
    EEPROM.write(EEPROM_TANK_DIA_ADDR,    DEFAULT_TANK_DIA);
    EEPROM.write(EEPROM_SLAVE_ID_ADDR,    DEFAULT_SLAVE_ID);
    EEPROM.write(MAGIC_NUMBER_ADDR,       MAGIC_NUMBER);
    EEPROM.commit();
}
```

**GPIO interrupt handling:**
```c
void gpio_callback(uint gpio, uint32_t events) {
    if (gpio == 0)               resetToDefaults(); // Button A
    else if (gpio == SAVE_BUTTON_PIN) saveFlag = true; // Button B
}
```

**RGB LED thresholds (% full → colour):**

| Fill % | LED Colour |
|--------|-----------|
| ≥ 90 | 🔴 Red |
| ≥ 80 | 🟠 Orange |
| ≥ 70 | 🟡 Yellow-Orange |
| ≥ 60 | 🟡 Yellow |
| ≥ 50 | 🟢 Green |

---

## Node-RED Dashboard

### Tanks Monitor

Live animated tank fill visualisation for both tanks, with oil height and volume readings.

![Tanks Monitor](images/ui_tanks_monitor.png)

### User Configuration

Set tank height, diameter, and LED threshold percentages per tank. Changes take effect immediately on the dashboard and are reflected in all calculations.

![User Configuration](images/ui_user_config.png)

### Saving Configuration

Press **Button B** on the corresponding RP2040 to persist the current settings to EEPROM. Changes survive power loss.

![Save Changes](images/ui_save.png)

### Resetting to Defaults

Press **Button A** on the corresponding RP2040 to restore factory defaults (Height: 35 cm, Diameter: 19 cm, Slave ID: 12/13).

![Reset to Defaults](images/ui_reset.png)

---

## Setup

### Prerequisites

- [Arduino IDE](https://www.arduino.cc/en/software) with RP2040 board support
- Libraries: `Adafruit NeoPixel`, `ModbusSerial`, `Ultrasonic`
- [Node-RED](https://nodered.org/) (local or hosted)

### Running the firmware

1. Open `eeprom_slave12.ino` and `eeprom_slave13.ino` in Arduino IDE
2. Select **Raspberry Pi Pico** as the target board
3. Flash to both RP2040 units (set Slave ID to 12 and 13 respectively)

### Running the dashboard

1. Import the Node-RED flow JSON into your Node-RED instance
2. Configure the serial port to match your RS-485 adapter
3. Deploy the flow — the dashboard is accessible at `http://localhost:1880/ui`

---

## Project Structure

```
oil-tank-monitoring/
├── eeprom_slave12.ino         # RP2040 firmware (C)
├── eeprom_slave13.ino         # RP2040 firmware (C)
├── flows(9).json              # Node-RED Dashboard code         
├── README.md
└── images/
    ├── hero.jpeg
    ├── hardware_setup.jpeg
    ├── modbus_registers.png
    ├── ui_tanks_monitor.png
    ├── ui_user_config.png
    ├── ui_save.png
    └── ui_reset.png
```

---

## Communication Settings

| Parameter | Value |
|-----------|-------|
| Protocol | Modbus RTU |
| Baud rate | 9600 |
| Serial config | 8N1 |
| Slave IDs | 12, 13 |
| Serial pins | TX: GPIO 20, RX: GPIO 21 |
