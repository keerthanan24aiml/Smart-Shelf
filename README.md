# SmartShelf — Real-Time Stock Monitoring and Misplacement Detection System

> **Smarter Shelves | Connected Stores | Better Decisions**

SmartShelf is an IoT-enabled retail inventory and shelf-monitoring system built with **ESP32**, **MQTT**, and **Node-RED**. It continuously tracks shelf weight, stock levels, environmental conditions (temperature and humidity), product expiry countdowns, and door access status—delivering real-time alerts and automated decision support to both **in-store workers** and **remote suppliers**.

---

## Table of Contents
- [Problem Statement](#problem-statement)
- [Key Features](#key-features)
- [System Architecture](#system-architecture)
- [Automated Decision & Safety Matrix](#automated-decision--safety-matrix)
- [MQTT Topics & Payload Specification](#mqtt-topics--payload-specification)
- [Tech Stack & Hardware](#tech-stack--hardware)
- [Repository Structure](#repository-structure)
- [Getting Started](#getting-started)
- [Future Scope](#future-scope)

---

## Problem Statement
Traditional retail inventory management relies heavily on manual shelf checks, phone calls, and spreadsheets, leading to:
- **Delayed stock updates** and mismatches between physical and recorded inventory.
- **No real-time visibility** for remote suppliers, causing stockouts or overstocking.
- **Undetected environmental fluctuations** (temperature/humidity) that risk product spoilage.
- **Unmonitored access points** where doors left open compromise safety and security.

---

## Key Features
- **Real-Time Shelf Weight & Stock Monitoring:** Uses an HX711 load cell to measure shelf weight and classify inventory states (`EMPTY`, `LOW`, `NORMAL`, `FULL`) with live trend charts.
- **Misplacement & Weight Mismatch Detection:** Flags unexpected weight deviations (`> 500 g` mismatch) on the Worker Dashboard.
- **Environmental Monitoring:** Tracks ambient temperature and relative humidity (`DHT11`) and triggers alerts when temperature falls outside the `15–45 °C` safe zone.
- **Door Status & Security Timer:** Monitors door state via a reed switch; if a door remains open for more than **10 seconds**, an active UI alert fires and an MQTT command triggers an audible buzzer.
- **Product Expiry Tracking:** Monitors remaining shelf life (`days_remaining`) and displays a high-visibility **24-hour expiry alert** banner and notification when `expiry_alert` triggers.
- **Dual Role-Based Dashboards (Node-RED):**
  - **Worker Dashboard (In-Store):** Live gauges for temperature, humidity, shelf weight, door status, 10-second door countdown timer, buzzer status, and an aggregated **Alert Bus**.
  - **Supplier Dashboard (Remote):** Real-time shelf weight gauge, historical stock level line chart, stock status indicator, expiry countdown, actionable replenishment status (`NO ACTION REQUIRED`, `REPLENISH STOCK`, `URGENT RESTOCK`), and a timestamped notification history log.

---

## System Architecture

```text
[ Sensors ]                     [ Edge Device ]        [ Communication ]         [ Processing & UI ]
• Load Cell (HX711)  ──┐
• Door Reed Switch   ──┼──────►     ESP32       ─────►   MQTT Broker    ──────►       Node-RED
• Temp/Humidity (DHT)──┘      (Data Acquisition)      (broker.emqx.io)           ├── Alert Bus & Logic
                                                           Port 1883             ├── Worker Dashboard
                                                                                 └── Supplier Dashboard
```

1. **Sensing Layer (The Edge):** An **ESP32** microcontroller reads weight (`HX711` load cell), door state (reed switch), and temperature/humidity (`DHT11`).
2. **Communication Layer:** Sensor readings and actuator commands are published over **MQTT** (`broker.emqx.io`, port `1883`) using lightweight, topic-based messaging.
3. **Processing & Visualization Layer:** **Node-RED** (`@flowfuse/node-red-dashboard`) processes incoming streams via function nodes, maintains notification history, evaluates safety/stock thresholds, and updates the Worker and Supplier dashboards in real time.

---

## Automated Decision & Safety Matrix

| Vector | Monitored Metric | Safe Zone | Trigger Condition | Automated System Response |
| :--- | :--- | :--- | :--- | :--- |
| **Environment** | Ambient Temperature | `15–45 °C` | Outside range | Triggers Temperature Alert & active UI notification |
| **Inventory** | Shelf Stock Weight | Expected stock weight | `> 500 g` mismatch | Triggers Mismatch Alert on Worker Dashboard |
| **Stock Replenishment** | Measured Weight (`kg`) | `> 0.35 kg` (`NORMAL` / `FULL`) | `<= 0.35 kg` (`LOW`) / `<= 0.1 kg` (`EMPTY`) | Updates Supplier Action card & pushes replenishment notification |
| **Worker Safety** | Door Access Status | Door Closed (timer cleared) | Door `OPEN > 10 s` | Fires active UI alert + sends MQTT Buzzer `ON` command |
| **Product Shelf Life** | Expiry Countdown | `> 24 hours` remaining | `expiry_alert == true` | Displays flashing 24-hour Expiry Alert banner & notification |

---

## MQTT Topics & Payload Specification

| Topic | Direction | Payload Format | Description |
| :--- | :--- | :--- | :--- |
| `smartshelf/shelf1/weight` | Edge → Node-RED | Float (`kg`) | Live shelf weight (`<= 0.1`: EMPTY, `<= 0.35`: LOW, `<= 4`: NORMAL, `> 4`: FULL) |
| `smartshelf/shelf1/door_status` | Edge → Node-RED | String / Boolean | Current door open/closed state for 10-second safety timer |
| `smartshelf/shelf1/expiry_alert` | Edge → Node-RED | Boolean (`true`/`false`) | Triggers 24-hour product expiration warning banner |
| `smartshelf/shelf1/days_remaining` | Edge → Node-RED | Number (float/int) | Remaining days before product expiration |

---

## Tech Stack & Hardware
- **Microcontroller:** ESP32
- **Sensors & Actuators:** HX711 Load Cell & Amplifier, DHT11 Temperature & Humidity Sensor, Magnetic Reed Switch, Piezo Buzzer
- **Protocol & Broker:** MQTT (`broker.emqx.io:1883`)
- **Backend & Dashboards:** Node-RED with FlowFuse Dashboard (`@flowfuse/node-red-dashboard`)

---

## Repository Structure

```text
Smart-Shelf/
├── README.md                 # Project overview, architecture, and setup guide
├── flows/
│   └── supplier_monitor.json # Node-RED flow for the Supplier Dashboard & alerts
├── firmware/                 # ESP32 microcontroller source code (sensors & MQTT client)
├── docs/
│   ├── POSTER.png            # Project architecture & workflow poster
│   └── presentation.pdf      # Project slide deck
└── media/                    # Demo videos & hardware setup photos (or linked via Releases)
```

---

## Getting Started

### 1. Import the Node-RED Flow
1. Install **Node-RED** and the FlowFuse Dashboard palette (`@flowfuse/node-red-dashboard`).
2. Open the Node-RED editor (`http://localhost:1880`), click **Menu (☰) → Import**, and upload `flows/supplier_monitor.json`.
3. Verify the MQTT broker node points to `broker.emqx.io` on port `1883` (or update it to your local Mosquitto/EMQX broker).
4. Click **Deploy** and open the dashboard at `http://localhost:1880/dashboard/page1` (**Supplier**) and `/page2` (**Notification History**).

### 2. Flash the ESP32 Firmware
1. Open the ESP32 sketch in **Arduino IDE** or **PlatformIO**.
2. Install required libraries (`PubSubClient`, `HX711`, `DHT sensor library`).
3. Configure your Wi-Fi credentials and MQTT broker address, then upload the firmware to the ESP32.

---

## Future Scope
- **Multi-Shelf & Multi-Branch Scaling:** Expand topic hierarchies (`smartshelf/<store>/<shelf>/...`) across multiple shelves and retail branches.
- **Predictive Analytics:** Store historical sensor and weight logs in a time-series database for demand forecasting.
- **Automated Supply-Chain Integration:** Connect replenishment alerts directly to supplier ordering APIs.
