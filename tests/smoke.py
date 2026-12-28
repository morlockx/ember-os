#!/usr/bin/env python3
"""Boots the ISO in QEMU, types commands and checks the serial output."""
import os, socket, subprocess, sys, tempfile, time

KEYS = {" ": "spc", "\n": "ret", "-": "minus", "/": "slash"}


class Machine:
    def __init__(self, iso, tmp):
        self.log = os.path.join(tmp, "serial.log")
        mon = os.path.join(tmp, "monitor.sock")
        self.proc = subprocess.Popen([
            "qemu-system-i386", "-cdrom", iso, "-m", "128M", "-display", "none",
            "-serial", f"file:{self.log}", "-monitor", f"unix:{mon},server,nowait"])
        self.sock = socket.socket(socket.AF_UNIX)
        for _ in range(100):
            try:
                self.sock.connect(mon)
                break
            except OSError:
                time.sleep(0.1)
        self.pos = 0

    def monitor(self, cmd):
        self.sock.sendall((cmd + "\n").encode())
        time.sleep(0.12)

    def type(self, text):
        for c in text:
            self.monitor("sendkey " + (KEYS.get(c) or
                         ("shift-" + c.lower() if c.isupper() else c)) + " 40")

    def expect(self, text, timeout=60):
        """Waits for text in the output that no earlier expect has used."""
        end = time.time() + timeout
        out = ""
        while time.time() < end:
            if os.path.exists(self.log):
                out = open(self.log, encoding="cp437", newline="").read()
            i = out.find(text, self.pos)
            if i >= 0:
                self.pos = i + len(text)
                print("ok  ", repr(text))
                return
            time.sleep(0.1)
        sys.exit(f"FAIL: expected {text!r}, got:\n{out[self.pos:]}")


def main():
    with tempfile.TemporaryDirectory() as tmp:
        m = Machine(sys.argv[1], tmp)
        shot = sys.argv[2] if len(sys.argv) > 2 else None
        try:
            m.expect("ember> ")
            m.type("help\n");            m.expect("poweroff"); m.expect("ember> ")
            m.type("echo Hello\n");      m.expect("\r\nHello\r\n")
            m.type("mem\n");             m.expect("usable RAM  127 MiB")
            m.type("peek 100000\n");     m.expect("02 b0 ad 1b")
            m.type("nope\n");            m.expect("command not found")
            m.monitor("sendkey up 40");  m.expect("nope")
            m.type("\n");                m.expect("command not found")
            m.type("uptime\n");          m.expect("up 00:00:")
            m.type("layout es\n");       m.expect("keyboard layout: es")
            m.type("echo ")
            m.monitor("sendkey semicolon 40")
            m.monitor("sendkey alt_r-2 40")
            m.type("\n");                m.expect("\r\n\u00f1@\r\n")
            if shot:
                m.monitor(f"screendump {shot}-shell.ppm")
            m.type("reboot\n");          m.expect("EmberOS 0.1"); m.expect("ember> ")
            m.type("crash\n");           m.expect("KERNEL PANIC: Invalid opcode")
            m.expect("System halted")
            if shot:
                m.monitor(f"screendump {shot}-panic.ppm")
                time.sleep(0.5)
        finally:
            m.proc.kill()
    print("all good")


if __name__ == "__main__":
    main()
