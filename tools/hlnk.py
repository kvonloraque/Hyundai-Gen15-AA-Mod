"""HLNK: reliable framed link between the head unit (radio / PC test host) and the phone relay app over AOA bulk.

The Android Auto byte stream (AA frames + TLS records) is carried unchanged inside DATA payloads; HLNK only adds
framing, CRC32 and retransmission below TLS. Every frame length is a multiple of 4 and never a multiple of 512, and
one frame = one USB transfer <= 4096 B (radio data: a transfer ending in a partial 32-bit word may lose/repeat a byte;
rare whole-word errors also occur -> CRC32 + go-back-N retransmission).

Frame (little endian):
   0 u16 magic 0x4C48 ("HL")      2 u8 type   3 u8 flags (0)
   4 u32 seq   (DATA: frame number in this session, from 0; other types 0)
   8 u32 ack   (cumulative: next DATA seq expected from the peer)
  12 u16 len   (payload bytes, <= MAX_PAYLOAD)   14 u16 session (low 16 bits of the HELLO nonce)
  16 payload, zero padding, u32 CRC32 (zlib/IEEE) of every byte before it.
  total = 16 + len + pad + 4, pad = (-len) % 4, and +4 more if total % 512 == 0.
Types: DATA 1, ACK 2, HELLO 3 (payload: u32 nonce, u32 version [, u32 mode]), BYE 5.
Session: the host sends HELLO every 0.5 s until the relay answers HELLO with the same nonce; both sides reset seq/ack.
Version 2: HELLO from the host may carry a mode word: 0 = Android Auto (relay opens TCP), 1 = files (relay saves the
DATA stream as files: records b'HLF1', u16 name length, name (ASCII), u32 size, data; b'HLFE' ends the batch).
The relay answers with its own version, so the host sends files only to a relay of version >= 2.
Version 3: the relay's HELLO answer also carries the phone clock: u32 unix seconds (UTC), u32 milliseconds
(the radio has no working clock source since its GPS died and sets its system time from it).
"""
import struct
import time
import zlib

MAGIC, VERSION = 0x4C48, 3
MODE_AA, MODE_FILES = 0, 1
DATA, ACK, HELLO, BYE = 1, 2, 3, 5
MAX_PAYLOAD = 4000
WINDOW = 16
RTO = 0.15
HDR = 16


def frame_total(n):
    t = HDR + n + (-n) % 4 + 4
    return t + 4 if t % 512 == 0 else t


def build(ftype, seq, ack, session, payload=b''):
    n = len(payload)
    assert n <= MAX_PAYLOAD
    t = frame_total(n)
    body = struct.pack('<HBBIIHH', MAGIC, ftype, 0, seq & 0xffffffff, ack & 0xffffffff, n, session & 0xffff) + payload
    body += bytes(t - 4 - len(body))
    return body + struct.pack('<I', zlib.crc32(body) & 0xffffffff)


class Parser:
    """Stream parser with resynchronisation on the magic at 4-byte steps. Counts CRC/garbage events."""

    def __init__(self):
        self.buf = bytearray(); self.crc_errors = 0; self.resync_bytes = 0

    def feed(self, data):
        self.buf += data; out = []
        while len(self.buf) >= HDR:
            magic, ftype, _, seq, ack, n, session = struct.unpack_from('<HBBIIHH', self.buf)
            if magic != MAGIC or n > MAX_PAYLOAD or ftype not in (DATA, ACK, HELLO, BYE):
                del self.buf[:4]; self.resync_bytes += 4; continue
            t = frame_total(n)
            if len(self.buf) < t:
                break
            crc = struct.unpack_from('<I', self.buf, t - 4)[0]
            if zlib.crc32(bytes(self.buf[:t - 4])) & 0xffffffff != crc:
                self.crc_errors += 1; del self.buf[:4]; self.resync_bytes += 4; continue
            out.append((ftype, seq, ack, session, bytes(self.buf[HDR:HDR + n]))); del self.buf[:t]
        return out


class Link:
    """One end of HLNK. write(frame) sends one frame as one USB transfer; deliver(bytes) gets in-order payload.
    host=True: this end starts sessions with HELLO (radio / PC); host=False: relay app, answers HELLO."""

    def __init__(self, write, deliver, host, on_session=None, clock=time.monotonic, wall=time.time):
        self.write, self.deliver, self.host, self.on_session, self.clock = write, deliver, host, on_session, clock
        self.wall = wall; self.peer_time = None       # relay: wall() -> unix seconds (float); host: (sec, ms) received
        self.parser = Parser(); self.session = None; self.nonce = 0; self.up = False
        self.pending = lambda: False
        self.tx_seq = 0; self.unacked = []; self.sent_at = 0.0; self.dup_acks = 0; self.last_ack = 0
        self.rx_next = 0; self.pending_q = []; self.hello_at = 0.0; self.mode = MODE_AA; self.peer_version = 0
        self.stats = dict(tx_frames=0, rx_frames=0, retransmits=0, fast_retransmits=0, dropped_out_of_order=0,
                          sessions=0, bye=0)

    # ---- session
    def start(self, nonce=None, mode=MODE_AA):
        assert self.host
        self.mode = mode
        self.nonce = (nonce if nonce is not None else int(self.clock() * 1e6)) & 0xffffffff
        self.session = self.nonce & 0xffff; self.up = False; self._reset(); self._hello()

    def _reset(self):
        self.tx_seq = 0; self.unacked = []; self.rx_next = 0; self.dup_acks = 0; self.last_ack = 0

    def _hello(self):
        self.hello_at = self.clock()
        p = struct.pack('<II', self.nonce, VERSION) + (struct.pack('<I', self.mode) if self.mode else b'')
        self._send(build(HELLO, 0, 0, self.session, p))

    def close(self):
        if self.session is not None:
            self._send(build(BYE, 0, self.rx_next, self.session)); self.up = False
            if self.host:
                self.session = None

    def _send(self, f):
        self.write(f); self.stats['tx_frames'] += 1

    # ---- transmit
    def can_send(self):
        return self.up and len(self.unacked) < WINDOW

    def send(self, data):
        """Queue application bytes; returns how many were accepted (window permitting)."""
        done = 0
        while done < len(data) and self.can_send():
            chunk = data[done:done + MAX_PAYLOAD]
            f = build(DATA, self.tx_seq, self.rx_next, self.session, chunk)
            if not self.unacked:
                self.sent_at = self.clock()
            self.unacked.append((self.tx_seq, f)); self.tx_seq += 1; self._send(f); done += len(chunk)
        return done

    def _acked(self, ack, pure):
        """pure: an ACK frame (only those count as duplicates; DATA frames merely repeat the ack)."""
        before = len(self.unacked)
        self.unacked = [(s, f) for s, f in self.unacked if not (s - ack) & 0x80000000]   # keep s >= ack
        if len(self.unacked) < before:
            self.sent_at = self.clock(); self.dup_acks = 0
        elif pure and self.unacked and ack == self.last_ack:
            self.dup_acks += 1
            if self.dup_acks == 3:
                self.stats['fast_retransmits'] += 1; self._retransmit()
        self.last_ack = ack

    def _retransmit(self):
        for _, f in self.unacked:
            self._send(f); self.stats['retransmits'] += 1
        self.sent_at = self.clock()

    def poll(self):
        """Timers: HELLO repeat (host, not up), retransmission of the oldest unacked frame."""
        now = self.clock()
        if self.host and not self.up and self.session is not None and now - self.hello_at > 0.5:
            self._hello()
        if self.unacked and self.pending():             # earlier frames still wait for the cable: no copies behind them
            self.sent_at = now; return
        if self.unacked and now - self.sent_at > RTO:
            self._retransmit()

    # ---- receive
    def feed(self, data):
        for ftype, seq, ack, session, payload in self.parser.feed(data):
            self.stats['rx_frames'] += 1
            if ftype == HELLO and len(payload) >= 8:
                nonce, ver = struct.unpack_from('<II', payload)
                if self.host:
                    if nonce == self.nonce and not self.up:
                        self.up = True; self.stats['sessions'] += 1; self.peer_version = ver
                        if len(payload) >= 16:
                            self.peer_time = struct.unpack_from('<II', payload, 8)
                        if self.on_session:
                            self.on_session(True)
                else:
                    if not (self.up and nonce == self.nonce):        # new session (a repeated HELLO only re-answers)
                        self.nonce, self.session = nonce, nonce & 0xffff; self._reset(); self.up = True
                        self.peer_version = ver
                        self.mode = struct.unpack_from('<I', payload, 8)[0] if len(payload) >= 12 else MODE_AA
                        self.stats['sessions'] += 1
                        if self.on_session:
                            self.on_session(True)
                    w = self.wall(); sec = int(w)
                    self._send(build(HELLO, 0, self.rx_next, self.session,
                                     struct.pack('<IIII', nonce, VERSION, sec & 0xffffffff, int((w - sec) * 1000))))
                continue
            if session != self.session or not self.up:
                continue
            if ftype == BYE:
                self.up = False; self.stats['bye'] += 1
                self.bye_reason = payload.decode('utf-8', 'replace')
                if self.host:
                    self.session = None          # no HELLO retries after the relay ended the session
                if self.on_session:
                    self.on_session(False)
                continue
            self._acked(ack, ftype == ACK)
            if ftype == DATA:
                if seq == self.rx_next:
                    self.rx_next += 1; self.deliver(payload)
                else:
                    self.stats['dropped_out_of_order'] += 1
                self._send(build(ACK, 0, self.rx_next, self.session))


class FileSink:
    """Relay side of MODE_FILES: parses the record stream; save(name, data) is called for every complete file,
    done() at b'HLFE'. Names are reduced to a safe file name."""

    def __init__(self, save, done=None):
        self.save, self.done, self.buf, self.finished = save, done, bytearray(), False

    def feed(self, data):
        self.buf += data
        while True:
            if len(self.buf) >= 4 and self.buf[:4] == b'HLFE':
                del self.buf[:4]; self.finished = True
                if self.done:
                    self.done()
                continue
            if len(self.buf) < 6:
                return
            if self.buf[:4] != b'HLF1':
                raise ValueError('bad file record')
            nl = struct.unpack_from('<H', self.buf, 4)[0]
            if len(self.buf) < 6 + nl + 4:
                return
            size = struct.unpack_from('<I', self.buf, 6 + nl)[0]
            if len(self.buf) < 10 + nl + size:
                return
            name = safe_name(bytes(self.buf[6:6 + nl]).decode('ascii', 'replace'))
            data_ = bytes(self.buf[10 + nl:10 + nl + size]); del self.buf[:10 + nl + size]
            self.save(name, data_)


def safe_name(n):
    n = ''.join(c if c.isalnum() or c in '-_.' else '_' for c in n)[:100].lstrip('.')
    return n or 'plik'


def file_record(name, data):
    nb = name.encode('ascii', 'replace')
    return b'HLF1' + struct.pack('<H', len(nb)) + nb + struct.pack('<I', len(data)) + data
