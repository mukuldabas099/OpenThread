# 🌱 Smart Soil Monitoring System
### ESP32-H2 × Thread Protocol × OpenThread × RS485 Modbus

> A low-power, wireless soil monitoring system that reads real-time NPK, pH, moisture, temperature, and EC values from an RS485 sensor node and transmits them over a Thread mesh network to a Raspberry Pi Border Router.

---

## 📑 Table of Contents

1. [Project Overview](#-project-overview)
2. [System Architecture](#-system-architecture)
3. [Hardware Requirements](#-hardware-requirements)
4. [Parameters Measured](#-parameters-measured)
5. [Project Structure](#-project-structure)
6. [Part 1 — Raspberry Pi: Border Router Setup](#-part-1--raspberry-pi-border-router-setup)
7. [Part 2 — ESP32-H2: OT\_RCP Setup](#-part-2--esp32-h2-ot_rcp-setup)
8. [Part 3 — Create the Thread Network](#-part-3--create-the-thread-network)
9. [Part 4 — ESP32-H2: Sensor Node Setup](#-part-4--esp32-h2-sensor-node-setup)
10. [Part 5 — Receive Data on Raspberry Pi](#-part-5--receive-data-on-raspberry-pi)
11. [JSON Payload Format](#-json-payload-format)
12. [Troubleshooting](#-troubleshooting)
13. [Technologies Used](#-technologies-used)
14. [Authors](#-authors)
15. [License](#-license)

---

## 📌 Project Overview

This project implements a **Smart Soil Monitoring System** designed for precision agriculture and research. A soil sensor connected to an ESP32-H2 microcontroller reads soil parameters using the **Modbus RTU protocol** over RS485. The data is then transmitted wirelessly over a **Thread mesh network** using **UDP/IPv6**, and received by a **Raspberry Pi acting as an OpenThread Border Router (OTBR)**.

### Key Design Decisions

| Feature | Choice | Reason |
|---|---|---|
| Wireless Protocol | Thread (IEEE 802.15.4) | Low power, mesh, IPv6-native |
| Application Protocol | UDP over IPv6 | Lightweight, no handshake overhead |
| Sensor Interface | RS485 Modbus RTU | Noise-resistant, long cable support |
| Microcontroller | ESP32-H2 | Native Thread/Zigbee 802.15.4 radio |
| Border Router | Raspberry Pi + OTBR | Full Thread Border Router stack |

---

## 🏗 System Architecture

```
┌─────────────────────────────────┐
│   RS485 Modbus Soil Sensor      │  ← Measures Temp, Moisture, EC,
│  (7-in-1 NPK + pH Sensor)       │     pH, N, P, K
└────────────┬────────────────────┘
             │ RS485 / UART (Modbus RTU)
             ▼
┌─────────────────────────────────┐
│   ESP32-H2  (Sensor Node)       │  ← FreeRTOS + OpenThread stack
│   - Reads sensor via Modbus     │    Joins Thread network as Child
│   - Formats JSON payload        │    or Router
│   - Sends UDP packet (port 1234)│
└────────────┬────────────────────┘
             │ Thread Network (IEEE 802.15.4 / IPv6)
             ▼
┌─────────────────────────────────┐
│   ESP32-H2  (OT_RCP)            │  ← Radio Co-Processor
│   Connected to Pi via USB       │    Runs OpenThread RCP firmware
│   Acts as the 802.15.4 radio    │    Communicates via Spinel protocol
└────────────┬────────────────────┘
             │ USB (Spinel protocol over UART)
             ▼
┌─────────────────────────────────┐
│   Raspberry Pi  (OTBR)          │  ← OpenThread Border Router
│   - Runs otbr-agent             │    Acts as Thread Leader
│   - Bridges Thread ↔ IP network │    Hosts udp_listener.py
│   - Receives UDP on port 1234   │
└─────────────────────────────────┘
```

### Communication Flow Summary

```
Soil Sensor → (Modbus RTU/RS485) → ESP32-H2 Sensor Node
           → (Thread UDP/IPv6)   → ESP32-H2 RCP
           → (USB/Spinel)        → Raspberry Pi OTBR
           → (udp_listener.py)   → Terminal Output
```

---

## 🔧 Hardware Requirements

| Component | Quantity | Notes |
|---|---|---|
| ESP32-H2 DevKit | 2 | One for RCP, one for Sensor Node |
| 7-in-1 RS485 Soil Sensor | 1 | NPK + pH + Temp + Moisture + EC |
| Raspberry Pi (3B+ / 4) | 1 | Running Raspberry Pi OS (64-bit recommended) |
| RS485 to TTL Module | 1 | MAX485 or similar, for UART↔RS485 conversion |
| USB Cables | 2 | For flashing and RCP connection |
| Jumper Wires | — | For sensor and RS485 module connections |
| 12V Power Supply | 1 | Powers the RS485 soil sensor |

### Wiring: Soil Sensor → RS485 Module → ESP32-H2

```
Soil Sensor (RS485 side)        RS485 Module         ESP32-H2 (Sensor Node)
──────────────────────────────────────────────────────────────────────────
        A  ──────────────────── A (D+)
        B  ──────────────────── B (D-)
       GND ──────────────────── GND ──────────────────── GND
       VCC (12V) ─────────────── (external 12V supply)
                                 VCC (3.3V) ──────────── 3.3V
                                 RO  ─────────────────── GPIO (UART RX)
                                 DI  ─────────────────── GPIO (UART TX)
                                 DE + RE (tied together) GPIO (Direction Control)
```

> ⚠️ **Note:** Confirm the exact TX, RX, and DE/RE GPIO pins from your `sensor_task.c` and match them to your ESP32-H2 board pinout.

---

## 📊 Parameters Measured

| Parameter | Unit | Modbus Register |
|---|---|---|
| Soil Temperature | °C (÷10) | 0x0013 |
| Soil Moisture | % (÷10) | 0x0012 |
| Electrical Conductivity | µS/cm | 0x0015 |
| Soil pH | pH (÷10) | 0x0006 |
| Nitrogen (N) | mg/kg | 0x001E |
| Phosphorus (P) | mg/kg | 0x001F |
| Potassium (K) | mg/kg | 0x0020 |

> ℹ️ Register addresses may vary by sensor manufacturer. Refer to your sensor's datasheet if values seem incorrect.

---

## 📂 Project Structure

### On Your Development Machine (ESP-IDF)

Both firmware projects live inside the ESP-IDF examples directory:

```
$IDF_PATH/examples/openthread/
│
├── ot_cli/                         # ESP32-H2 Sensor Node firmware (modified)
│   ├── main/
│   │   ├── esp_ot_cli.c            # Main app entry point; initializes Thread stack
│   │   ├── esp_ot_config.h         # OpenThread and network config (channel, PAN ID, etc.)
│   │   ├── sensor_task.c           # Modbus RTU read logic + JSON build + UDP send
│   │   ├── sensor_task.h           # Header: function declarations and constants
│   │   ├── CMakeLists.txt          # Build configuration for the main component
│   │   └── idf_component.yml       # ESP-IDF component dependencies
│   ├── CMakeLists.txt              # Top-level project CMake file
│   └── README.md                   # This file
│
└── ot_rcp/                         # ESP32-H2 RCP firmware (unmodified, stock example)
    └── main/
        └── ...                     # No changes needed — flash as-is
```

> ℹ️ `$IDF_PATH` is the path where you cloned ESP-IDF (e.g. `~/esp/esp-idf`). Run `. $IDF_PATH/export.sh` to set up the environment before building.

### On the Raspberry Pi

```
~/                                  # Pi home directory
└── udp_listener.py                 # UDP receiver script (created manually on the Pi)
```

---

## 🥧 Part 1 — Raspberry Pi: Border Router Setup

The Raspberry Pi runs the **OpenThread Border Router (OTBR)**, which manages the Thread network and bridges it to standard IP networks. The second ESP32-H2 (flashed with RCP firmware) is connected to the Pi via USB and acts as the 802.15.4 radio.

### Step 1.1 — Update the System

```bash
sudo apt update && sudo apt upgrade -y
```

### Step 1.2 — Install Required Dependencies

```bash
sudo apt install -y git build-essential autoconf libtool pkg-config \
    libssl-dev libdbus-1-dev libglib2.0-dev net-tools curl \
    python3 python3-pip
```

### Step 1.3 — Clone and Build OpenThread Border Router

```bash
git clone https://github.com/openthread/ot-br-posix.git
cd ot-br-posix

# Install all system dependencies required by OTBR
sudo ./script/bootstrap

# Build and install OTBR (this may take 10–20 minutes)
sudo ./script/setup

# Reboot to apply all changes (networking, services, etc.)
sudo reboot
```

> ℹ️ After reboot, the `otbr-agent` service should be installed. Verify with:
> ```bash
> sudo systemctl status otbr-agent
> ```

---

## 📡 Part 2 — ESP32-H2: OT\_RCP Setup

The **Radio Co-Processor (RCP)** is a second ESP32-H2 that provides the IEEE 802.15.4 radio to the Raspberry Pi. It runs a minimal firmware and communicates with the Pi using the **Spinel protocol** over USB/UART.

### Step 2.1 — Flash RCP Firmware using ESP-IDF

On your development machine (not the Pi):

```bash
# Navigate to the ot_rcp example inside ESP-IDF
cd $IDF_PATH/examples/openthread/ot_rcp

# Set the target to ESP32-H2
idf.py set-target esp32h2

# Build the firmware
idf.py build

# Flash to the ESP32-H2 that will be used as RCP
idf.py -p /dev/ttyUSB0 flash
```

> ℹ️ Replace `/dev/ttyUSB0` with your actual port. On Windows this would be a COM port.

### Step 2.2 — Connect RCP to the Raspberry Pi

- Plug the flashed RCP ESP32-H2 into one of the Raspberry Pi's USB ports.
- Verify the device is detected:

```bash
ls /dev/ttyUSB*
# Expected output: /dev/ttyUSB0
```

> ⚠️ If you see `/dev/ttyACM0` instead of `/dev/ttyUSB0`, update the OTBR configuration accordingly (see Step 2.3).

### Step 2.3 — Configure OTBR Agent to Use the RCP

Edit the OTBR agent configuration to point to the correct serial device:

```bash
sudo nano /etc/default/otbr-agent
```

Update the `OTBR_AGENT_OPTS` line:

```
OTBR_AGENT_OPTS="-I wpan0 -B eth0 spinel+hdlc+uart:///dev/ttyUSB0?uart-baudrate=460800"
```

> ℹ️ Replace `eth0` with `wlan0` if your Pi is connected via Wi-Fi. Replace `/dev/ttyUSB0` with the actual device path.

### Step 2.4 — Start and Enable the OTBR Agent

```bash
sudo systemctl start otbr-agent
sudo systemctl enable otbr-agent

# Confirm it's running without errors
sudo systemctl status otbr-agent
```

---

## 🌐 Part 3 — Create the Thread Network

The Raspberry Pi will act as the **Thread Leader** — the node that initializes and manages the network dataset.

### Step 3.1 — Open the OpenThread CLI on the Pi

```bash
sudo ot-ctl
```

### Step 3.2 — Initialize and Commit a New Network Dataset

```bash
# Generate a new random Thread network dataset (PAN ID, channel, keys, etc.)
dataset init new

# Commit this dataset as the active dataset
dataset commit active

# Bring up the network interface
ifconfig up

# Start the Thread stack
thread start
```

### Step 3.3 — Verify Leader State

Wait 5–10 seconds, then check the node state:

```bash
state
```

**Expected output:**
```
leader
Done
```

> ⚠️ If the state shows `detached`, wait a moment longer and try again. The leader election process can take a few seconds.

### Step 3.4 — Note the IPv6 Address

```bash
ipaddr
```

**Example output:**
```
fde6:b6ab:28f2:1::1          ← Mesh-Local EID (use this as UDP destination)
fe80::1234:5678:abcd:ef01    ← Link-Local address
fdde:ad00:beef:0::1          ← Routing Locator
Done
```

> 📝 **Copy the Mesh-Local EID** (starts with `fd`). This is the IPv6 address your sensor node will send UDP packets to.

### Step 3.5 — Export the Active Dataset

This dataset must be shared with all sensor nodes so they can join the network:

```bash
dataset active -x
```

**Example output:**
```
0e080000000000010000000300001235060004001fffe00208dead00beef00cafe0708fdde...
Done
```

> 📝 **Copy this hex string.** You will need it in Part 4 to configure the sensor node.

---

## 🌡️ Part 4 — ESP32-H2: Sensor Node Setup

The sensor node reads soil data and sends it over Thread to the Pi. It runs the `ot_cli` firmware with custom sensor reading and UDP transmission logic.

### Step 4.1 — Update the Code with the Leader's IPv6 Address

In `main/sensor_task.c` (or `esp_ot_config.h`, depending on your implementation), set the destination IPv6 address to the Mesh-Local EID noted in Step 3.4:

```c
#define UDP_DEST_ADDR   "fde6:b6ab:28f2:1::1"   // Replace with your leader's address
#define UDP_DEST_PORT   1234
```

### Step 4.2 — Build and Flash the Sensor Node

```bash
cd ot_cli

# Set target
idf.py set-target esp32h2

# Build
idf.py build

# Flash (use the correct port for your sensor node ESP32-H2)
idf.py -p /dev/ttyACM0 flash
```

### Step 4.3 — Open the Serial Monitor

```bash
idf.py -p /dev/ttyACM0 -b 115200 monitor
```

If the `esp32h2>` CLI prompt does not appear (common with `idf.py monitor`), use `picocom` instead:

```bash
sudo picocom -b 115200 /dev/ttyACM0
```

> ℹ️ To exit `picocom`, press `Ctrl+A` followed by `Ctrl+X`.

### Step 4.4 — Join the Thread Network

In the serial monitor (at the `esp32h2>` prompt), run the following commands in order:

**1. Set the active dataset** (paste the hex string from Step 3.5):
```
ot dataset set active 0e080000000000010000000300001235...
```

**2. Bring up the Thread interface:**
```
ot ifconfig up
```

**3. Start the Thread stack:**
```
ot thread start
```

**4. Verify the node has joined:**
```
ot state
```

**Expected output:**
```
child
Done
```
or
```
router
Done
```

> ✅ Once the node shows `child` or `router`, it has successfully joined the Thread network and will begin transmitting sensor data automatically.

> ℹ️ To exit from picocom after confirming network join, press `Ctrl+A` then `Ctrl+X`. The sensor node will continue running and sending data autonomously.

---

## 🖥️ Part 5 — Receive Data on Raspberry Pi

Create and run a UDP listener script on the Raspberry Pi to receive and display the JSON payloads from all sensor nodes.

### Step 5.1 — Create the Listener Script

On the Raspberry Pi, create the file:

```bash
nano ~/udp_listener.py
```

Paste the following Python code:

```python
import socket
import json
from datetime import datetime

UDP_IP = "::"        # Listen on all IPv6 interfaces
UDP_PORT = 1234

sock = socket.socket(socket.AF_INET6, socket.SOCK_DGRAM)
sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
sock.bind((UDP_IP, UDP_PORT))

print(f"[*] Listening for UDP packets on port {UDP_PORT}...")
print("-" * 60)

while True:
    data, addr = sock.recvfrom(1024)
    timestamp = datetime.now().strftime("%Y-%m-%d %H:%M:%S")
    
    try:
        payload = json.loads(data.decode("utf-8"))
        print(f"\n[{timestamp}] Packet from: {addr[0]}")
        print(f"  Temperature  : {payload.get('temp', 'N/A')} °C")
        print(f"  Moisture     : {payload.get('moist', 'N/A')} %")
        print(f"  EC           : {payload.get('ec', 'N/A')} µS/cm")
        print(f"  pH           : {payload.get('ph', 'N/A')}")
        print(f"  Nitrogen (N) : {payload.get('N', 'N/A')} mg/kg")
        print(f"  Phosphorus(P): {payload.get('P', 'N/A')} mg/kg")
        print(f"  Potassium (K): {payload.get('K', 'N/A')} mg/kg")
        print("-" * 60)
    except json.JSONDecodeError:
        print(f"[{timestamp}] Raw data from {addr[0]}: {data}")
```

Save and exit (`Ctrl+O`, `Enter`, `Ctrl+X`).

### Step 5.2 — Run the Listener

```bash
python3 ~/udp_listener.py
```

### Step 5.3 — Expected Output

```
[*] Listening for UDP packets on port 1234...
------------------------------------------------------------

[2025-07-15 10:23:45] Packet from: fde6:b6ab:28f2:1::2
  Temperature  : 26.4 °C
  Moisture     : 54.2 %
  EC           : 312 µS/cm
  pH           : 6.45
  Nitrogen (N) : 45 mg/kg
  Phosphorus(P): 18 mg/kg
  Potassium (K): 76 mg/kg
------------------------------------------------------------
```

> ℹ️ Multiple sensor nodes will each appear with their own unique IPv6 source address.

---

## 📦 JSON Payload Format

Each UDP packet contains a JSON object with the following structure:

```json
{
  "temp":  26.40,
  "moist": 54.20,
  "ec":    312,
  "ph":    6.45,
  "N":     45,
  "P":     18,
  "K":     76
}
```

| Field | Type | Unit | Description |
|---|---|---|---|
| `temp` | float | °C | Soil temperature |
| `moist` | float | % | Volumetric soil moisture |
| `ec` | int | µS/cm | Electrical conductivity |
| `ph` | float | pH | Soil acidity/alkalinity |
| `N` | int | mg/kg | Available nitrogen |
| `P` | int | mg/kg | Available phosphorus |
| `K` | int | mg/kg | Available potassium |

---

## 🛠️ Troubleshooting

| Problem | Possible Cause | Fix |
|---|---|---|
| `otbr-agent` fails to start | Wrong serial device path | Check `ls /dev/ttyUSB*` and update `/etc/default/otbr-agent` |
| Sensor node shows `detached` | Wrong dataset or timing | Re-enter `ot dataset set active <hex>`, then retry |
| No data received on Pi | Wrong IPv6 destination address | Re-check `ipaddr` on Pi and update `UDP_DEST_ADDR` in firmware |
| `ot state` shows `disabled` | Thread stack not started | Run `ot thread start` again |
| RS485 sensor returns all zeros | Wrong Modbus address or baud rate | Check sensor datasheet; default is usually address `0x01`, baud `9600` |
| Serial monitor shows garbage | Wrong baud rate | Ensure both ends use `115200` |
| Cannot open `/dev/ttyACM0` | Permission denied | Run `sudo usermod -aG dialout $USER` and re-login |
| `picocom` not found | Not installed | `sudo apt install picocom` |

---

## 🧪 Technologies Used

| Technology | Role |
|---|---|
| **ESP-IDF** | Firmware development framework for ESP32-H2 |
| **FreeRTOS** | Real-time task scheduling on ESP32-H2 |
| **OpenThread** | Thread network stack (on both RCP and Sensor Node) |
| **Thread Protocol** | IEEE 802.15.4 mesh networking |
| **Modbus RTU** | Serial sensor communication protocol |
| **RS485** | Differential signaling for long-distance UART |
| **Spinel Protocol** | Communication between OTBR agent and RCP |
| **UDP / IPv6** | Transport layer for sensor data packets |
| **Raspberry Pi OS** | Host OS for Border Router |
| **Python 3** | UDP listener script on Raspberry Pi |

---

## 👩‍💻 Authors

| Name | GitHub |
|---|---|
| Mukul Dabas | [@mukuldabas099](https://github.com/mukuldabas099) |
| Saloni Vishvkarma | [@Salonii703](https://github.com/Salonii703) |

---

## 📎 License

This project is developed for **educational and research purposes**.  
Feel free to use, modify, and build upon it with attribution.
