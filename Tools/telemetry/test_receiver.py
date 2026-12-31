"""
Chunk 1: Tiny UDP Receiver (lets us test telemetry_sim.py before touching UE5).

Run this in a second terminal while telemetry_sim.py is running:
    python Tools/telemetry/test_receiver.py
"""

import json
import socket

HOST = "127.0.0.1"
PORT = 9005


def main() -> None:
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.bind((HOST, PORT))
    print(f"Listening on udp://{HOST}:{PORT} ... (Ctrl+C to stop)\n")

    try:
        while True:
            # Receive up to 4096 bytes from a single UDP datagram
            data, addr = sock.recvfrom(4096)
            packet = json.loads(data.decode("utf-8"))
            print(
                f"From {addr[0]}:{addr[1]} | "
                f"{packet['id']} | "
                f"{packet['temp_c']:5.2f} C | "
                f"{packet['power_kw']:5.2f} kW | "
                f"{packet['state']}"
            )
    except KeyboardInterrupt:
        print("\nReceiver stopped.")
    finally:
        sock.close()


if __name__ == "__main__":
    main()
