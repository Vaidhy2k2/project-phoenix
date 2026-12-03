
import serial
import time

PORT = "COM9"
BAUD_RATE = 115200

ser = serial.Serial()
ser.port = PORT
ser.baudrate = BAUD_RATE
ser.timeout = 0.1
ser.dtr = False
ser.rts = False
ser.open()

time.sleep(2)

print("==============================")
print("PROJECT PHOENIX - UART TEST")
print("==============================")
print(f"[CONNECTED] {PORT} at {BAUD_RATE}")

# Clear any incomplete command in the ESP32
ser.write(b"\n")
time.sleep(0.5)
ser.reset_input_buffer()

commands = ["PING", "STATUS", "HELLO", "TEST"]

for command in commands:

    print(f"\n[LAPTOP TX] {command}")

    ser.write((command + "\n").encode())

    deadline = time.monotonic() + 1.5

    while time.monotonic() < deadline:
        line = ser.readline()

        if line:
            print(line.decode(errors="replace").strip())

ser.close()

print("\n[INFO] Test completed")
