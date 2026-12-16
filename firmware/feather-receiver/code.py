"""Feather RP2040 RFM95 shore receiver for VITAL telemetry v1/v2/v3.

Install matching CircuitPython libraries before use; see TELEMETRY_PROTOCOL.md.
This receive-only application has not been hardware verified.
"""

import json
import time

import board
import digitalio
import adafruit_rfm9x
from telemetry import Assembler


RADIO_FREQ_MHZ = 915.0
MAX_AIR_BYTES = 240

cs = digitalio.DigitalInOut(board.RFM_CS)
reset = digitalio.DigitalInOut(board.RFM_RST)
radio = adafruit_rfm9x.RFM9x(board.SPI(), cs, reset, RADIO_FREQ_MHZ)
radio.enable_crc = True
radio.signal_bandwidth = 125000
radio.spreading_factor = 7
radio.coding_rate = 5
radio.preamble_length = 8
print("RECEIVER_READY 915.0 MHz")
assembler = Assembler()




while True:
    packet = radio.receive(timeout=0.5)
    for frame in assembler.expire(time.monotonic()):
        print(json.dumps(frame, separators=(",", ":")))
    if packet is None or len(packet) > MAX_AIR_BYTES - 4:
        continue
    if bytes(packet) == b"BUOY_RF_TEST":
        print("RF_TEST_RECEIVED RSSI={} SNR={}".format(radio.last_rssi, radio.last_snr))
        continue
    try:
        raw = json.loads(packet.decode("utf-8"))
        for frame in assembler.ingest(raw, time.monotonic(), radio.last_rssi, radio.last_snr):
            print(json.dumps(frame, separators=(",", ":")))
    except (UnicodeError, ValueError, KeyError, TypeError, OverflowError):
        # Keep the USB telemetry stream clean; rejected RF packets are ignored.
        continue
