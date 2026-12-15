#!/usr/bin/env python3
"""Run the real sketch on a PC against a fake LB110 bulb.

Needs Python 3 and g++. It only uses loopback addresses, and it compiles with
its own secrets.h, so it never touches a real bulb or your WiFi details.
"""
import json
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
SKETCH = HERE.parent / "firmware" / "kasa_knob"
LIGHT = "smartlife.iot.smartbulb.lightingservice"
MAC = "001122AABBCC"
SECRETS = """#pragma once
#define WIFI_SSID "test"
#define WIFI_PASSWORD "test"
#define BULB_IP 127, 0, 0, 2
#define BULB_MAC "00:11:22:aa:bb:cc"
"""


def scramble(text):
    key, out = 171, bytearray()
    for byte in text.encode():
        key ^= byte
        out.append(key)
    return bytes(out)


def unscramble(data):
    key, out = 171, bytearray()
    for byte in data:
        out.append(key ^ byte)
        key = byte
    return out.decode()


class FakeBulb:
    def __init__(self):
        self.on, self.level, self.alive, self.commands = 1, 100, True, 0
        self.tcp = socket.socket()
        self.tcp.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.tcp.bind(("127.0.0.1", 9999))
        self.tcp.listen(8)
        self.udp = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.udp.bind(("127.0.0.1", 9999))
        for target in (self.serve_tcp, self.serve_udp):
            threading.Thread(target=target, daemon=True).start()

    def answer(self, query):
        if "system" in query:
            info = {"model": "LB110(US)", "mic_mac": MAC, "err_code": 0}
            return {"system": {"get_sysinfo": info}}
        method, args = next(iter(query[LIGHT].items()))
        if method == "transition_light_state":
            self.commands += 1
            self.on = args["on_off"]
            self.level = args.get("brightness", self.level)
        state = {"mode": "normal", "hue": 0, "saturation": 0,
                 "color_temp": 2700, "brightness": self.level}
        if self.on:
            state = {"on_off": 1, **state, "err_code": 0}
        else:
            state = {"on_off": 0, "dft_on_state": state, "err_code": 0}
        return {LIGHT: {method: state}}

    def reply(self, data):
        answer = self.answer(json.loads(unscramble(data)))
        return scramble(json.dumps(answer, separators=(",", ":")))

    def serve_tcp(self):
        while True:
            conn, _ = self.tcp.accept()
            with conn:
                if not self.alive:
                    continue
                size = struct.unpack(">I", conn.recv(4, socket.MSG_WAITALL))[0]
                body = self.reply(conn.recv(size, socket.MSG_WAITALL))
                time.sleep(0.03)
                message = struct.pack(">I", len(body)) + body
                conn.sendall(message[:50])   # split, as a real network may
                time.sleep(0.005)
                conn.sendall(message[50:])

    def serve_udp(self):
        while True:
            data, sender = self.udp.recvfrom(4096)
            if self.alive:
                self.udp.sendto(self.reply(data), sender)


def build(folder):
    for item in SKETCH.iterdir():
        if item.name != "secrets.h":
            shutil.copy(item, folder)
    (folder / "secrets.h").write_text(SECRETS)
    exe = folder / "host"
    subprocess.run(["g++", "-std=c++17", "-O1", "-Wall", "-Wno-unused", "-pthread",
                    f"-I{folder}", f"-I{HERE / 'stubs'}",
                    str(HERE / "host.cpp"), "-o", str(exe)], check=True)
    return exe


def main():
    failures = 0
    bulb = FakeBulb()
    with tempfile.TemporaryDirectory() as tmp:
        sketch = subprocess.Popen([str(build(Path(tmp)))], stdin=subprocess.PIPE,
                                  stdout=subprocess.PIPE, text=True)
        log = []

        def do(*steps):
            for step in steps:
                sketch.stdin.write(step + "\n")
                sketch.stdin.flush()
                while True:
                    line = sketch.stdout.readline()
                    if not line:
                        sys.exit("The sketch stopped unexpectedly")
                    if line == "ACK\n":
                        break
                    log.append(line.strip())

        def check(name, on, level):
            nonlocal failures
            ok = (bulb.on, bulb.level) == (on, level)
            failures += not ok
            print("PASS" if ok else "FAIL", f"{name}: on={bulb.on} level={bulb.level}")

        try:
            do("wifi 1", "wait 4000")
            found = any("Bulb found" in line for line in log)
            failures += not found
            print("PASS" if found else "FAIL", "wrong IP: bulb found again by MAC")

            do("press", "wait 400")
            check("press turns off", 0, 100)
            do("turn -3", "wait 300")
            check("turning down while off is ignored", 0, 100)
            do("press", "wait 400")
            check("press restores the level", 1, 100)

            bulb.commands = 0
            do("turn -8", "wait 400")
            check("8 clicks down with bouncy contacts", 1, 60)
            merged = 0 < bulb.commands < 8
            failures += not merged
            print("PASS" if merged else "FAIL", f"fast clicks merged: {bulb.commands} commands")

            do("turn 3", "wait 400")
            check("3 clicks up", 1, 75)
            do("turn -40", "wait 500")
            check("stops at 1% and stays on", 1, 1)
            do("press", "wait 300", "turn 2", "wait 300")
            check("turning up from off starts dim", 1, 10)

            bulb.on, bulb.level = 0, 40
            do("press", "wait 400")
            check("app turned it off, one press turns it on", 1, 40)
            bulb.level = 80
            do("wait 5500", "turn 1", "wait 300")
            check("follows the app's brightness", 1, 85)

            bulb.alive = False
            do("press", "turn -4", "wait 4000")
            bulb.alive = True
            do("wait 16000")
            check("input during an outage is not replayed", 1, 85)
            do("turn -1", "wait 400")
            check("works again after the outage", 1, 80)
            do("wifi 0", "wait 100", "press", "wifi 1", "wait 500")
            check("press with WiFi down is dropped", 1, 80)
        finally:
            sketch.kill()
            sketch.wait()
    print("All passed" if not failures else f"{failures} FAILED")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
