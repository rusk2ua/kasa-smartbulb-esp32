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
    config = (folder / "config.h").read_text()   # shorter waits for the tests
    assert "AWAKE_SECONDS      10" in config
    (folder / "config.h").write_text(config.replace("AWAKE_SECONDS      10", "AWAKE_SECONDS 5"))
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

        def expect(name, ok):
            nonlocal failures
            failures += not ok
            print("PASS" if ok else "FAIL", name)

        def state():
            do("state")
            _, asleep, boots = next(x for x in reversed(log) if x.startswith("STATE")).split()
            return asleep == "1", int(boots)

        try:
            do("wait 4500")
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
            do("wifi 0", "wait 100", "press", "wait 5500", "wifi 1", "wait 600")
            check("old press is dropped when WiFi returns late", 1, 80)
            expect("stays awake on computer USB", state() == (False, 1))

            # ---- Battery
            do("usb 0", "wait 5500")
            expect("sleeps when unplugged and idle", state()[0])
            do("press", "wait 700")
            check("tap wakes it and turns the bulb off within 0.7 s", 0, 80)
            do("wait 5500")
            expect("goes back to sleep, one wake", state() == (True, 2))
            do("hold 600", "wait 700")
            check("long press that wakes it counts once", 1, 80)
            do("wait 5500", "turn 1", "wait 700")
            check("one fast click up wakes it and counts once", 1, 85)
            do("wait 5500", "slowturn -1", "wait 700")
            check("one slow click down wakes it and counts once", 1, 80)
            do("wait 5500", "slowturn 3", "wait 700")
            check("3 slow clicks up from sleep", 1, 95)

            do("wait 5500", "ap 1", "press", "press", "wait 4700")
            check("access point changed: full rejoin, impatient presses count once", 0, 95)
            expect("fell back to a full scan", "Quick join failed, scanning" in log)

            do("wait 5500", "wifi 0", "press", "wait 6500")
            expect("gives up and sleeps when WiFi is out", state()[0])
            do("wifi 1", "wait 500")
            check("that press isn't replayed", 0, 95)

            do("press", "wait 2500")
            check("recovers after the WiFi outage", 1, 95)
            do("pin 3 0", "wait 6000")
            before = state()[1]
            do("wait 3000")
            expect("knob stuck between clicks: sleeps, rechecks on the timer",
                   1 <= state()[1] - before <= 4)
            do("press", "wait 900")
            check("button still wakes it in that state", 0, 95)
            do("pin 3 1", "wait 7500", "turn -1", "wait 800", "press", "wait 600")
            check("knob works again once it settles", 1, 95)
        finally:
            sketch.stdin.close()
            sketch.wait()
    print("All passed" if not failures else f"{failures} FAILED")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
