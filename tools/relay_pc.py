"""PC test host for the phone relay: plays the radio's part over USB so the whole chain is checked at home with the
official Desktop Head Unit (DHU):

  DHU --TCP 127.0.0.1:5277--> relay_pc.py ==HLNK over AOA/USB==> Przekaznik AA (phone) --TCP 127.0.0.1:5277--> Android Auto

Steps: AOA switch with the strings "Hyundai i40" / "AA Relay" (so Android offers the relay app, not Android Auto),
open the accessory's bulk endpoints, listen on 127.0.0.1:5277; each DHU connection = one HLNK session (HELLO ... BYE).
Requires: pyusb, libusb-1.0.dll (taken from the DHU folder), WinUSB driver on the accessory interface (Zadig, once).
Usage:  python relay_pc.py [--port 5277] [--vid 0x2717]
Do not run "adb forward tcp:5277" at the same time (the port is ours).
"""
import argparse
import os
import socket
import sys
import threading
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import hlnk  # noqa: E402

import usb.core  # noqa: E402
import usb.util  # noqa: E402
import usb.backend.libusb1  # noqa: E402

DHU_DIR = Path(os.environ['LOCALAPPDATA']) / 'Android/Sdk/extras/google/auto'
AOA_VID, AOA_PIDS = 0x18D1, range(0x2D00, 0x2D06)
STRINGS = ['Hyundai i40', 'AA Relay', 'Przekaznik AA (test PC)', '1', 'https://example.invalid/hyundai-relay', 'HYRELAY0001']


def backend():
    b = usb.backend.libusb1.get_backend(find_library=lambda _: str(DHU_DIR / 'libusb-1.0.dll'))
    if b is None:
        sys.exit(f'Brak libusb-1.0.dll w {DHU_DIR}')
    return b


def find_accessory(be):
    for pid in AOA_PIDS:
        d = usb.core.find(idVendor=AOA_VID, idProduct=pid, backend=be)
        if d is not None:
            return d
    return None


def switch_to_accessory(be, vid):
    d = find_accessory(be)
    if d is not None:
        # left over from a previous run: reset the port so the phone re-enumerates normally and Android offers
        # the relay app again on the fresh AOA switch (the old app instance may be gone)
        print('Telefon w trybie akcesorium z poprzedniego uruchomienia: reset USB')
        try:
            d.reset()
        except usb.core.USBError as e:
            print('  reset:', e)
        usb.util.dispose_resources(d)
        for _ in range(50):
            time.sleep(0.2)
            if find_accessory(be) is None and any(vid is None or x.idVendor == vid for x in usb.core.find(find_all=True, backend=be)):
                break
        time.sleep(1.0)
        d = find_accessory(be)
        if d is not None:
            print('  telefon nadal jest akcesorium (Android wychodzi z tego trybu dopiero po odlaczeniu kabla); '
                  'uzywam go - aplikacja Przekaznik AA musi trzymac akcesorium')
            return d
    phones = [x for x in usb.core.find(find_all=True, backend=be) if vid is None or x.idVendor == vid]
    for p in phones:
        # Windows/libusb sends a device request through a claimed WinUSB interface (the phone's ADB interface;
        # the MTP one is not WinUSB -> "access denied"). Stop the adb server first: it holds that interface.
        for i in range(8):
            try:
                usb.util.claim_interface(p, i)
            except (usb.core.USBError, ValueError, NotImplementedError):
                pass
        try:
            ver = p.ctrl_transfer(0xC0, 51, 0, 0, 2, timeout=1000)
        except usb.core.USBError:
            continue
        proto = ver[0] | ver[1] << 8
        print('AOA protokol %d na %04X:%04X' % (proto, p.idVendor, p.idProduct))
        for i, s in enumerate(STRINGS):
            p.ctrl_transfer(0x40, 52, 0, i, s.encode() + b'\0', timeout=1000)
        p.ctrl_transfer(0x40, 53, 0, 0, None, timeout=1000)
        for _ in range(50):
            time.sleep(0.2)
            d = find_accessory(be)
            if d is not None:
                print('Tryb akcesorium: 18D1:%04X' % d.idProduct); return d
        sys.exit('Telefon nie wrocil jako akcesorium 18D1:2D0x')
    sys.exit('Nie znaleziono telefonu odpowiadajacego na AOA (sterownik WinUSB/adb? kabel?)')


class UsbLink:
    def __init__(self, dev):
        self.dev = dev
        try:
            dev.set_configuration()
        except usb.core.USBError:
            pass
        intf = dev.get_active_configuration()[(0, 0)]
        usb.util.claim_interface(dev, intf)
        self.ep_in = usb.util.find_descriptor(intf, custom_match=lambda e: usb.util.endpoint_direction(e.bEndpointAddress) == usb.util.ENDPOINT_IN)
        self.ep_out = usb.util.find_descriptor(intf, custom_match=lambda e: usb.util.endpoint_direction(e.bEndpointAddress) == usb.util.ENDPOINT_OUT)
        self.lock = threading.RLock(); self.tcp = None; self.alive = True
        self.link = hlnk.Link(self.write, self.deliver, host=True, on_session=self.on_session)
        self.session_up = threading.Event(); self.session_down = threading.Event()
        self.to_dhu = self.from_dhu = 0
        import queue
        self.outq = queue.Queue(); self.usbq = queue.Queue()

    def monitor(self):
        last = None
        while self.alive:
            time.sleep(2)
            s = (self.from_dhu, self.to_dhu, self.link.up, self.link.stats['tx_frames'], self.link.stats['rx_frames'],
                 self.link.stats['retransmits'], self.link.parser.crc_errors, len(self.link.unacked))
            if s != last:
                print('  DHU->tel %d B, tel->DHU %d B | HLNK up=%s tx %d rx %d ponowienia %d CRC %d niepotw. %d' % s)
                last = s

    def write(self, f):
        # never write USB on the reader/timer threads: when both ends block in a write neither reads -> deadlock
        assert len(f) % 4 == 0 and len(f) % 512, len(f)
        self.usbq.put(f)

    def usb_writer(self):
        while self.alive:
            f = self.usbq.get()
            try:
                self.ep_out.write(f, timeout=5000)
            except usb.core.USBError as e:
                print('USB zapis:', e)

    def deliver(self, data):
        # called under self.lock by the USB reader: never block here (a blocking sendall to DHU stalled the
        # whole link, timer and retransmissions included) -> queue for the DHU writer thread
        self.to_dhu += len(data)
        self.outq.put(data)

    def dhu_writer(self):
        while self.alive:
            data = self.outq.get()
            t = self.tcp
            if t is not None:
                try:
                    t.sendall(data)
                except OSError:
                    pass

    def on_session(self, up):
        (self.session_up if up else self.session_down).set()

    def reader(self):
        while self.alive:
            try:
                d = bytes(self.ep_in.read(16384, timeout=200))
            except usb.core.USBTimeoutError:
                continue
            except usb.core.USBError as e:
                print('USB:', e); self.alive = False; return
            with self.lock:
                self.link.feed(d)

    def timer(self):
        while self.alive:
            time.sleep(0.02)
            with self.lock:
                self.link.poll()

    def send_all(self, data):
        while data and self.link.up:
            with self.lock:
                k = self.link.send(data)
            data = data[k:]
            if data:
                time.sleep(0.002)
        return not data


def serve(ul, port):
    srv = socket.socket(); srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    srv.bind(('127.0.0.1', port)); srv.listen(1)
    print(f'Czekam na DHU na 127.0.0.1:{port} (uruchom desktop-head-unit.exe)')
    while ul.alive:
        c, _ = srv.accept(); c.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        print('DHU polaczony, start sesji HLNK')
        ul.session_up.clear(); ul.session_down.clear()
        while not ul.outq.empty():
            ul.outq.get_nowait()          # leftovers of the previous session
        with ul.lock:
            ul.link.start()
        if not ul.session_up.wait(5):
            print('Brak odpowiedzi HELLO z telefonu (aplikacja Przekaznik AA uruchomiona i ma dostep do akcesorium?)')
            c.close(); continue
        ul.tcp = c; t0 = time.time(); c.settimeout(0.5)
        try:
            while not ul.session_down.is_set():
                try:
                    d = c.recv(16384)
                except socket.timeout:
                    continue
                ul.from_dhu += len(d)
                if not d or not ul.send_all(d):
                    break
        except OSError:
            pass
        if ul.session_down.is_set():
            print('Telefon zakonczyl sesje (BYE):', getattr(ul.link, 'bye_reason', '') or '(bez powodu)')
        ul.tcp = None
        with ul.lock:
            ul.link.close()
        c.close()
        print(f'Sesja zakonczona po {time.time() - t0:.0f} s; HLNK {ul.link.stats}; '
              f'bledy CRC {ul.link.parser.crc_errors}')


def send_files(ul, paths):
    """MODE_FILES as the radio does after an attempt: the app saves them in Download/HyundaiRaporty/<date_time>/."""
    data = b''.join(hlnk.file_record(os.path.basename(p), open(p, 'rb').read()) for p in paths) + b'HLFE'
    ul.session_up.clear(); ul.session_down.clear()
    with ul.lock:
        ul.link.start(mode=hlnk.MODE_FILES)
    if not ul.session_up.wait(5):
        print('Brak odpowiedzi HELLO z telefonu'); return False
    print('Przekaznik w wersji', ul.link.peer_version)
    if ul.link.peer_version < 2:
        print('Aplikacja za stara na pliki'); ul.link.close(); return False
    t0 = time.time(); ok = ul.send_all(data)
    while ok and ul.link.unacked and time.time() - t0 < 60:
        time.sleep(0.01)
    with ul.lock:
        ul.link.close()
    print(f'Wyslano {len(data)} B w {time.time() - t0:.1f} s, potwierdzone: {ok and not ul.link.unacked}; HLNK {ul.link.stats}')
    return ok


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--port', type=int, default=5277)
    ap.add_argument('--vid', type=lambda s: int(s, 0), default=None)
    ap.add_argument('--send-files', nargs='+', help='zamiast DHU: wyslij pliki do telefonu (tryb raportow radia)')
    a = ap.parse_args()
    be = backend()
    ul = UsbLink(switch_to_accessory(be, a.vid))
    threading.Thread(target=ul.reader, daemon=True).start()
    threading.Thread(target=ul.timer, daemon=True).start()
    threading.Thread(target=ul.monitor, daemon=True).start()
    threading.Thread(target=ul.dhu_writer, daemon=True).start()
    threading.Thread(target=ul.usb_writer, daemon=True).start()
    if a.send_files:
        time.sleep(1)
        sys.exit(0 if send_files(ul, a.send_files) else 1)
    serve(ul, a.port)


if __name__ == '__main__':
    main()
