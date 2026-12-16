"""Provision one M5Paper over USB without saving values in the source tree."""
import argparse
import getpass
import json
import re
import time

import serial


def write_setting(port, name, value):
    line = ("\n>" + name + "=" + value + "\n").encode()
    if len(line) > 1024:
        raise SystemExit("Valore troppo lungo per la console.")
    with serial.Serial(port, 115200, timeout=0.25) as dev:
        dev.dtr = False
        dev.rts = False
        time.sleep(5)
        dev.reset_input_buffer()
        dev.write(line)
        dev.flush()
        end = time.monotonic() + 12
        while time.monotonic() < end:
            response = dev.readline()
            if ("@" + name + " ok").encode() in response:
                print(name, "salvato. Riavvio in corso.")
                return
            if ("@" + name + " error").encode() in response:
                break
    raise SystemExit("Nessuna conferma. Controlla porta, firmware e formato.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("port", help="COM3 oppure /dev/ttyUSB0")
    parser.add_argument("setting", choices=["wifi", "muse"])
    args = parser.parse_args()
    if args.setting == "muse":
        token = getpass.getpass("Token Muse Gadget SDK: ").strip()
        if not re.fullmatch(r"mgst_[A-Za-z0-9_-]+", token):
            raise SystemExit("Token non valido.")
        write_setting(args.port, "sdk_token", token)
    else:
        ssid = input("Rete Wi-Fi a 2,4 GHz: ")
        password = getpass.getpass("Password Wi-Fi: ")
        if not 1 <= len(ssid.encode()) <= 32 or len(password.encode()) > 63:
            raise SystemExit("Controlla la lunghezza dei dati della rete.")
        write_setting(args.port, "ink_wifi", json.dumps(dict(ssid=ssid, password=password)))
