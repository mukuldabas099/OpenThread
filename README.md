# Smart Soil Monitoring using ESP32-H2 and Thread Protocol

## Project Overview

This project implements a Smart Soil Monitoring System using:

- ESP32-H2
- RS485 Modbus Soil Sensor
- Thread Protocol
- OpenThread
- Raspberry Pi as Border Router (OTBR)
- ESP32-H2 as OT_RCP

The ESP32-H2 reads soil parameters using Modbus over UART and sends the data as a JSON payload over the Thread network using UDP.

The Raspberry Pi acts only as a Thread Border Router and does not run any custom receiver application.

---

# 🏗 System Architecture

```
RS485 Soil Sensor
        ↓
ESP32-H2 (FreeRTOS + OpenThread UDP)
        ↓
Thread Network (IPv6)
        ↓
ESP32-H2 (OT_RCP via UART Spinel)
        ↓
Raspberry Pi (OTBR)
```

---

# 📊 Parameters Measured

- Temperature
- Moisture
- Electrical Conductivity (EC)
- pH
- Nitrogen (N)
- Phosphorus (P)
- Potassium (K)


#ESP32-H2 Implementation

## 🔹 Data Transmission

After reading sensor values:

- Values are converted into real-world units
- JSON payload is created
- UDP packet is sent using OpenThread

### Example JSON Payload

```json
{
  "temp": 26.40,
  "moist": 54.20,
  "ec": 312,
  "ph": 6.45,
  "N": 45,
  "P": 18,
  "K": 76
}
```

UDP Destination:
- IPv6 address inside Thread network
- Port 1234

---

# ⚙ Raspberry Pi Setup (OTBR + ESP32-H2 RCP)

## 1️⃣ Install Dependencies

```bash
sudo apt update
sudo apt upgrade -y

sudo apt install git build-essential autoconf libtool pkg-config \
libssl-dev libdbus-1-dev libglib2.0-dev net-tools curl -y
```

---

## 2️⃣ Install OpenThread Border Router

```bash
git clone https://github.com/openthread/ot-br-posix.git
cd ot-br-posix
sudo ./script/bootstrap
sudo ./script/setup
sudo reboot
```

---

## 3️⃣ Configure ESP32-H2 as OT_RCP


Check device:
Connect the ot_rcp(esp32h2) with ot_br(pi) via USB
```bash
ls /dev/ttyUSB*
```

---

## 4️⃣ Start OTBR (on pi)

```bash
sudo systemctl start otbr-agent
sudo systemctl enable otbr-agent
```

---

# Create Thread Network

```bash
sudo ot-ctl
dataset init new
dataset commit active
ifconfig up
thread start
state  ----->Expected state: `leader`
ipaddr  ----> note the ipaddr
dataset active -x
```



# Sensor Node Setup
flash the code of ot_cli on it , after entering ipv6 address of leader in the code --> idf.py flash OR idf.py -p /dev/ttyACM0 flash
open the serial monitor using the command --> idf.py -p /dev/ttyACM0 -b 115200 monitor , if command line interface starting with esp32h2> does not get started use another command sudo picocom -b 115200 /dev/ttyACM0 
to make it a child the commands are:
1. ot dataset set active <ot dataset active -x>  (#from the leader get the value using the command ot dataset active -x and put it here)
2. ot ifconfig up
3. ot thread start
4. ot start 
expected output --> child or router 
--> to exit from it serial monitor opened using the command of picocom press Ctrl+A and then Ctrl+X
then it will start sending the data

# How to get data on raspberry pi
to see the data on raspberry pi execute the command nc -6 -u -l 1234 in pi@pi 


# 📂 Project Structure

```
ot_cli/
│
├── main/
    └── sensor_task.c
    |__sensor_task.h
    |__README.md
    |__idf_component.yml
    |__esp_ot_config.h
    |__esp_ot_cli.c
    |__CMakeLists.txt
├── _______
└── README.md


# 🧪 Technologies Used

- ESP-IDF
- FreeRTOS
- OpenThread
- Thread Protocol
- Modbus RTU
- RS485
- Raspberry Pi OS
- IPv6 Networking

---

# 👩‍💻 Author
Mukul Dabas  mukuldabas099
Saloni Vishvkarma Salonii703


---

# 📎 License

This project is developed for educational and research purposes.