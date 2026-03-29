import socket
import json
import time

PORT = 1234

sock = socket.socket(socket.AF_INET6, socket.SOCK_DGRAM)
sock.bind(("::", PORT))

print("🟢 Listening for UDP data on port", PORT)

last_received = time.time()

while True:
    sock.settimeout(5)  # 5 second timeout
    
    try:
        data, addr = sock.recvfrom(1024)
        last_received = time.time()

        print("\n📥 Packet received from:", addr[0])
        print("📊 Raw Data:", data.decode())

        try:
            parsed = json.loads(data.decode())
            print("✅ Sensor Data:")
            print("   Temperature:", parsed.get("temp"))
            print("   Moisture   :", parsed.get("moist"))
            print("   EC         :", parsed.get("ec"))
            print("   pH         :", parsed.get("ph"))
            print("   N          :", parsed.get("N"))
            print("   P          :", parsed.get("P"))
            print("   K          :", parsed.get("K"))
        except:
            print("⚠ Invalid JSON format")

    except socket.timeout:
        print("⏳ Waiting for sensor data...")
        
        # If no data for 10 seconds
        if time.time() - last_received > 10:
            print("❌ No data received — Sensor may be disconnected")
