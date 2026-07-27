#!/usr/bin/env python3
"""
Simple Serial Monitor with ANSI color support
Connects to ESP32 and displays output with proper formatting
"""

import serial
import sys
import threading
import time
import msvcrt  # For Windows character-by-character input
import codecs

# Serial ports to try (in order)
PORTS_TO_TRY = ["COM19"]
BAUD_RATE = 921600

def read_serial(ser):
    """Read from serial and print to console"""
    decoder = codecs.getincrementaldecoder("utf-8")(errors='replace')
    try:
        while True:
            if ser.in_waiting > 0:
                data = ser.read(ser.in_waiting)
                text = decoder.decode(data, final=False)
                if text:
                    print(text, end='', flush=True)
            else:
                time.sleep(0.01)
    except serial.SerialException:
        print("\nSerial connection lost!", file=sys.stderr)
        sys.exit(1)
    except KeyboardInterrupt:
        pass

def write_serial(ser):
    """Read from console and write to serial character by character"""
    try:
        while True:
            if msvcrt.kbhit():
                char = msvcrt.getch()
                
                # Check for Ctrl+C (ETX)
                if char == b'\x03':
                    raise KeyboardInterrupt
                
                # Handle special keys (arrows, function keys, etc.)
                # msvcrt returns 0xE0 or 0x00 followed by scan code for special keys
                if char in (b'\x00', b'\xe0'):
                    # Read the second byte (scan code)
                    scan_code = msvcrt.getch()
                    
                    # Convert Windows scan codes to ANSI escape sequences
                    if scan_code == b'H':    # Arrow Up
                        ser.write(b'\x1b[A')
                    elif scan_code == b'P':  # Arrow Down
                        ser.write(b'\x1b[B')
                    elif scan_code == b'M':  # Arrow Right
                        ser.write(b'\x1b[C')
                    elif scan_code == b'K':  # Arrow Left
                        ser.write(b'\x1b[D')
                    # Ignore other special keys for now
                    # ser.flush()
                else:
                    # Regular character - send as-is
                    ser.write(char)
                    # ser.flush()  # Removing flush to prevent blocking if device is slow
            else:
                time.sleep(0.01)
    except KeyboardInterrupt:
        pass
    except EOFError:
        pass

def connect_serial():
    """Try to connect to serial port"""
    for port in PORTS_TO_TRY:
        try:
            print(f"Trying to connect to {port} at {BAUD_RATE} baud...")
            ser = serial.Serial(
                port=port,
                baudrate=BAUD_RATE,
                timeout=1,
                rtscts=False,
                dsrdtr=False
            )
            # For ESP32-C3 native USB (CDC), DTR must be True for the device to know a terminal is connected.
            # This also ensures the device doesn't get stuck waiting for a host.
            ser.dtr = True
            ser.rts = False
            print(f"✓ Connected to {port}")
            print("=" * 80)
            time.sleep(0.5)  # Give device time to reset
            return ser
        except serial.SerialException as e:
            print(f"✗ Failed to connect to {port}: {e}")
    
    print("\nCould not connect to any port!")
    sys.exit(1)

def main():
    # Connect to serial port
    ser = connect_serial()
    
    # Start reader thread
    reader_thread = threading.Thread(target=read_serial, args=(ser,), daemon=True)
    reader_thread.start()
    
    # Start writer (blocking in main thread)
    try:
        write_serial(ser)
    except KeyboardInterrupt:
        print("\n\nExiting...")
    finally:
        ser.close()

if __name__ == "__main__":
    main()