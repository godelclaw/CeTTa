#!/usr/bin/env python3
"""TCP requests of the io runtime against a local server.

The server's behavior is chosen by the first line each connection sends.
Each case is one MeTTa program run in PeTTa; its printed result and what the
server observed are both checked:

- lines arrive without their CRLF or LF, multilingual text whole, bytes that
  are not UTF-8 as U+FFFD, and an unterminated last line when the peer ends
  the stream, after which a receive completes tcp:closed;
- text sent is written as given, in order, and tcp:close writes what is
  queued before it closes;
- with pieces, a character split across TCP segments arrives whole;
- a line longer than max-bytes closes the connection with a reason;
- no listener answers tcp:failed with curl's code, and a certificate nobody
  vouches for fails TLS, unless the connection's (ca-file PATH) names it,
  when the text goes through TLS both ways; a malformed option is refused;
- a released connection, and a WebSocket operation on a TCP connection, are
  refused;
- 400 lines sent while the program sleeps all arrive, in order, through a
  queue limited to 16 KiB, so reading paused and resumed without loss.
"""
import argparse
import hashlib
import re
import shutil
import socket
import ssl
import struct
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

FLOOD_COUNT = 400
REPLACEMENT = "\ufffd"


def flood_text(i):
    return "%04d " % i + "f" * 200


class Server:
    """One listening socket; each connection names its behavior first."""

    def __init__(self, context=None):
        self.observed = {}
        self.context = context
        self.socket = socket.socket()
        self.socket.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.socket.bind(("127.0.0.1", 0))
        self.socket.listen(16)
        self.port = self.socket.getsockname()[1]
        threading.Thread(target=self._accept, daemon=True).start()

    def _accept(self):
        while True:
            try:
                connection, _ = self.socket.accept()
            except OSError:
                return
            threading.Thread(target=self._serve, args=(connection,), daemon=True).start()

    def _serve(self, connection):
        try:
            if self.context:
                connection = self.context.wrap_socket(connection, server_side=True)
            stream = connection.makefile("rb")
            behavior = stream.readline().decode().strip()
            if behavior == "echo":
                received = []
                for line in stream:
                    received.append(line.decode())
                    connection.sendall(line)
                self.observed[behavior] = received
            elif behavior == "push":
                connection.sendall("one\r\ntwo\nπλάτων ✓ 🦄\n".encode() + b"\xff ok\n" + b"tail")
            elif behavior == "split":
                connection.sendall(b"\xc3")
                time.sleep(0.3)
                connection.sendall(b"\xa9!")
            elif behavior == "long":
                connection.sendall(b"x" * 100 + b"\n")
                stream.read()
            elif behavior == "flood":
                connection.sendall("".join(flood_text(i) + "\n" for i in range(FLOOD_COUNT)).encode())
            elif behavior == "quiet":
                self.observed[behavior] = stream.read().decode()
        except (OSError, ssl.SSLError):
            pass
        finally:
            connection.close()

    def stop(self):
        self.socket.close()


def recv_exact(connection, count):
    data = bytearray()
    while len(data) < count:
        chunk = connection.recv(count - len(data))
        if not chunk:
            return None
        data.extend(chunk)
    return bytes(data)


def recv_be32_frame(connection):
    header = recv_exact(connection, 4)
    if header is None:
        return None
    (size,) = struct.unpack("!I", header)
    return recv_exact(connection, size)


def pack_be32_frame(payload):
    return struct.pack("!I", len(payload)) + payload


class FramedServer:
    """One listening socket speaking 4-byte big-endian length-prefixed frames."""

    def __init__(self):
        self.observed = {}
        self.socket = socket.socket()
        self.socket.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.socket.bind(("127.0.0.1", 0))
        self.socket.listen(16)
        self.port = self.socket.getsockname()[1]
        threading.Thread(target=self._accept, daemon=True).start()

    def _accept(self):
        while True:
            try:
                connection, _ = self.socket.accept()
            except OSError:
                return
            threading.Thread(target=self._serve, args=(connection,), daemon=True).start()

    def _serve(self, connection):
        try:
            mode = recv_be32_frame(connection)
            if mode is None:
                return
            behavior = mode.decode("utf-8")
            if behavior == "echo":
                received = []
                while True:
                    frame = recv_be32_frame(connection)
                    if frame is None:
                        break
                    received.append(frame)
                    connection.sendall(pack_be32_frame(frame))
                self.observed[behavior] = received
            elif behavior == "split":
                first = pack_be32_frame(b"hello world")
                for b in first[:4]:
                    connection.sendall(bytes([b]))
                    time.sleep(0.03)
                connection.sendall(first[4:9])
                time.sleep(0.05)
                connection.sendall(first[9:] + pack_be32_frame(b"two") + pack_be32_frame(b""))
            elif behavior == "binary":
                raw = b"\x00\x80\xff\xfe\x01"
                connection.sendall(pack_be32_frame(raw))
                echo = recv_be32_frame(connection)
                self.observed[behavior] = echo
            elif behavior == "oversize":
                connection.sendall(struct.pack("!I", 200) + b"x" * 16)
                connection.recv(1024)
            elif behavior == "trunc_header":
                connection.sendall(pack_be32_frame(b"ok") + b"\x00\x00")
            elif behavior == "trunc_body":
                connection.sendall(struct.pack("!I", 10) + b"abcd")
            elif behavior == "flood":
                payload = b"".join(pack_be32_frame(flood_text(i).encode()) for i in range(FLOOD_COUNT))
                connection.sendall(payload)
        except OSError:
            pass
        finally:
            connection.close()

    def stop(self):
        self.socket.close()


class RawBytesServer:
    """One listening socket speaking raw byte streams for bytes framing & shutdown tests."""

    def __init__(self):
        self.observed = {}
        self.socket = socket.socket()
        self.socket.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.socket.bind(("127.0.0.1", 0))
        self.socket.listen(16)
        self.port = self.socket.getsockname()[1]
        threading.Thread(target=self._accept, daemon=True).start()

    def _accept(self):
        while True:
            try:
                connection, _ = self.socket.accept()
            except OSError:
                return
            threading.Thread(target=self._serve, args=(connection,), daemon=True).start()

    def _serve(self, connection):
        try:
            mode = bytearray()
            while len(mode) < 64:
                b = connection.recv(1)
                if not b:
                    return
                if b == b"\n":
                    break
                mode.extend(b)
            behavior = mode.decode("ascii")
            if behavior == "binary":
                raw = b"\x80\xff\x00\xfe\x01\xc3\x28\r\n"
                connection.sendall(raw)
                echo = recv_exact(connection, len(raw))
                self.observed[behavior] = echo
            elif behavior == "slice":
                connection.sendall(b"0123456789")
                connection.shutdown(socket.SHUT_WR)
                connection.recv(16)
            elif behavior == "cancel_idle":
                time.sleep(0.15)
                connection.sendall(b"after-cancel\xff")
                connection.shutdown(socket.SHUT_WR)
                connection.recv(16)
            elif behavior == "cancel_buffered":
                connection.sendall(b"ABCDEF")
                connection.shutdown(socket.SHUT_WR)
                connection.recv(16)
            elif behavior == "idle_shutdown":
                # Keep the peer open without sending until the client closes.
                connection.settimeout(5.0)
                while True:
                    chunk = connection.recv(64)
                    if not chunk:
                        break
            elif behavior == "shut_rd":
                connection.sendall(b"queued")
                reply = recv_exact(connection, 5)
                self.observed[behavior] = reply
            elif behavior == "shut_wr":
                data = bytearray()
                while True:
                    chunk = connection.recv(64)
                    if not chunk:
                        break
                    data.extend(chunk)
                self.observed[behavior] = bytes(data)
                connection.sendall(b"peer-saw-eof")
                time.sleep(0.08)
                connection.shutdown(socket.SHUT_WR)
        except OSError:
            pass
        finally:
            connection.close()

    def stop(self):
        self.socket.close()


PROGRAM_HEAD = "!(import! &self (library io))\n!(import! &self (library str))\n!(import! &self (library binary))\n!(import! &self (library tensor))\n"
WAIT = "(io:wait %s 5000)"
DRAIN = """
(= (drain $c 0 $digest) $digest)
(= (drain $c $n $digest)
   (let* (((io:pending $r) (io:submit (tcp:receive $c))) ((io:event $r (tcp:received $c $line)) (io:wait $r 5000)))
     (drain $c (- $n 1) (str:sha256 (str:concat $digest $line)))))
"""


def connect(url, framing="lines", limit=4096, options=""):
    return '((io:pending $c) (io:submit (tcp:connect "%s" 5000 %d %s%s)))' % (url, limit, framing, options)


def send(name, text):
    return "((io:pending $%s) (io:submit (tcp:send $c %s))) ($%s %s)" % (
        name, '"' + text.replace("\n", "\\n").replace("\r", "\\r") + '"', name.upper(), WAIT % ("$" + name))


def receive(name):
    return "((io:pending $%s) (io:submit (tcp:receive $c))) ($%s %s)" % (name, name.upper(), WAIT % ("$" + name))


def cases(url):
    return [
        ("lines",
         "!(let* (%s ($o %s) %s %s %s %s %s %s %s) (println! (RESULT $o $S $R1 $R2 $R3 $R4 $R5 $R6)))"
         % (connect(url), WAIT % "$c", send("s", "push\n"), receive("r1"), receive("r2"), receive("r3"),
            receive("r4"), receive("r5"), receive("r6")),
         ['(RESULT (io:event C (tcp:connected C)) (io:event S (tcp:sent C)) (io:event R (tcp:received C "one"))'
          ' (io:event R (tcp:received C "two")) (io:event R (tcp:received C "πλάτων ✓ 🦄"))'
          ' (io:event R (tcp:received C "' + REPLACEMENT + ' ok")) (io:event R (tcp:received C "tail"))'
          ' (io:event R (tcp:closed C "")))'],
         {}),
        ("echo",
         "!(let* (%s ($o %s) %s %s %s %s ((io:pending $x) (io:submit (tcp:close $c))) ($cx %s))"
         " (println! (RESULT $S $T $R1 $R2 $cx)))"
         % (connect(url), WAIT % "$c", send("s", "echo\nhello\r\n"), send("t", "ελληνικά\n"),
            receive("r1"), receive("r2"), WAIT % "$x"),
         ['(RESULT (io:event S (tcp:sent C)) (io:event S (tcp:sent C)) (io:event R (tcp:received C "hello"))'
          ' (io:event R (tcp:received C "ελληνικά")) (io:event X (tcp:closed C "")))'],
         {"echo": ["hello\r\n", "ελληνικά\n"]}),
        # The server's record shows that what was queued went out first.
        ("close writes what is queued",
         "!(let* (%s ($o %s) ((io:pending $s) (io:submit (tcp:send $c \"quiet\\nlast words\")))"
         " ((io:pending $x) (io:submit (tcp:close $c))) ($cx %s)) (println! (RESULT $cx)))"
         % (connect(url), WAIT % "$c", WAIT % "$x"),
         ['(RESULT (io:event X (tcp:closed C "")))'],
         {"quiet": "last words"}),
        ("pieces keep characters whole",
         "!(let* (%s ($o %s) %s %s %s) (println! (RESULT $R1 $R2)))"
         % (connect(url, "pieces"), WAIT % "$c", send("s", "split\n"), receive("r1"), receive("r2")),
         ['(RESULT (io:event R (tcp:received C "é!")) (io:event R (tcp:closed C "")))'],
         {}),
        ("a line too long",
         "!(let* (%s ($o %s) %s %s) (println! (RESULT $R1)))"
         % (connect(url, "lines", 50), WAIT % "$c", send("s", "long\n"), receive("r1")),
         ['(RESULT (io:event R (tcp:closed C "line longer than max-bytes")))'],
         {}),
        # curl's wording varies by version; its code does not.
        ("no listener",
         "!(let* (%s ((io:event $c (tcp:failed $c $code $text)) %s)) (println! (RESULT $code)))"
         % (connect("tcp://127.0.0.1:1"), WAIT % "$c"),
         ["(RESULT 7)"],
         {}),
        ("released and mismatched connections are refused",
         "!(let* (%s ($o %s) ((io:pending $x) (io:submit (tcp:close $c))) ($cx %s) ($late (io:submit (tcp:receive $c))))"
         " (println! (RESULT $late)))\n"
         "!(let* (%s ($o %s) ($wrong (io:submit (ws:receive $c)))) (println! (RESULT $wrong)))"
         % (connect(url), WAIT % "$c", WAIT % "$x", connect(url), WAIT % "$c"),
         ['(RESULT (Error (io:submit) "expected a TCP connection this runtime opened and has not released"))',
          '(RESULT (Error (io:submit) "expected a WebSocket connection this runtime opened and has not released"))'],
         {}),
        ("flood through a small queue",
         DRAIN + "!(let* (%s ($o %s) %s ((io:pending $t) (io:submit (timer:after 1000))) ($slept %s)"
         " ($digest (drain $c %d \"\"))) (println! (RESULT $digest)))"
         % (connect(url, "lines", 16384), WAIT % "$c", send("s", "flood\n"), WAIT % "$t", FLOOD_COUNT),
         ['(RESULT "%s")' % flood_digest()],
         {}),
    ]


def flood_digest():
    digest = ""
    for i in range(FLOOD_COUNT):
        digest = hashlib.sha256((digest + flood_text(i)).encode()).hexdigest()
    return digest


def normalize(line):
    """Request and connection IDs differ by run; both sides name them '?'."""
    return re.sub(r"\(io:event \d+ \((tcp:[a-z-]+) \d+", lambda m: "(io:event ? (%s ?" % m.group(1), line)


def shape(text):
    """The wanted lines name a request and a connection by letters."""
    return re.sub(r"\(io:event [A-Z] \((tcp:[a-z-]+) [A-Z]", lambda m: "(io:event ? (%s ?" % m.group(1), text)


def run(binary, directory, body):
    program = Path(directory) / "case.metta"
    program.write_text(PROGRAM_HEAD + body + "\n", encoding="utf-8")
    result = subprocess.run([str(binary), "--lang", "petta", str(program)],
                            capture_output=True, encoding="utf-8", errors="replace", timeout=120)
    return result, [normalize(line) for line in result.stdout.split("\n") if line.startswith("(RESULT")]


def tls_cases(binary, directory):
    """A TLS server whose self-signed certificate no authority vouches for:
    the connection fails with curl's verification code, 60, and succeeds
    when its (ca-file PATH) names that certificate."""
    if not shutil.which("openssl"):
        return None
    key, cert = Path(directory) / "key.pem", Path(directory) / "cert.pem"
    made = subprocess.run(["openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes", "-keyout", str(key),
                           "-out", str(cert), "-days", "1", "-subj", "/CN=127.0.0.1",
                           "-addext", "subjectAltName=IP:127.0.0.1"], capture_output=True)
    if made.returncode:
        return None
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.load_cert_chain(cert, key)
    server = Server(context)
    url = "tls://127.0.0.1:%d" % server.port
    trusted = ' ((ca-file "%s"))' % cert
    untrusted = run(binary, directory, "!(let* (%s ((io:event $c (tcp:failed $c $code $text)) %s))"
                    " (println! (RESULT $code)))" % (connect(url), WAIT % "$c"))
    echoed = run(binary, directory, "!(let* (%s ($o %s) %s %s) (println! (RESULT $o $R1)))"
                 % (connect(url, options=trusted), WAIT % "$c", send("s", "echo\nsecret\n"), receive("r1")))
    malformed = run(binary, directory, '!(println! (RESULT (io:submit (tcp:connect "%s" 5000 4096 lines ((ca-file 7))))))' % url)
    server.stop()
    return [("tls without a trusted certificate", untrusted, ["(RESULT 60)"]),
            ("tls with the certificate as its ca-file", echoed,
             [shape('(RESULT (io:event C (tcp:connected C)) (io:event R (tcp:received C "secret")))')]),
            ("a malformed connection option", malformed,
             ['(RESULT (Error (io:submit) "expected (tcp:connect url connect-timeout-ms max-bytes lines|pieces|frames-be32|bytes), '
              'optionally followed by ((ca-file path))"))'])]


def framed_cases(url):
    send_utf8 = lambda name, text: (
        '((io:pending $%s) (io:submit (tcp:send $c (binary:utf8 "%s")))) ($%s %s)'
        % (name, text, name.upper(), WAIT % ("$" + name))
    )
    drain_framed = """
(= (drain-framed $c 0 $digest) $digest)
(= (drain-framed $c $n $digest)
   (let* (((io:pending $r) (io:submit (tcp:receive $c)))
          ((io:event $r (tcp:received $c $bytes)) (io:wait $r 5000)))
     (drain-framed $c (- $n 1) (str:sha256 (str:concat $digest (binary:from-utf8 $bytes))))))
"""
    return [
        ("frames-be32 echo and empty frame",
         "!(let* (%s ($o %s) %s %s %s %s %s %s %s ((io:pending $x) (io:submit (tcp:close $c))) ($cx %s))"
         " (println! (RESULT $o $S1 $S2 $S3 (binary:from-utf8 $B1) (binary:from-utf8 $B2) (binary:from-utf8 $B3) $cx)))"
         % (connect(url, "frames-be32"), WAIT % "$c",
            send_utf8("m", "echo"), send_utf8("s1", "hello"), send_utf8("s2", ""), send_utf8("s3", "ελληνικά"),
            "((io:pending $r1) (io:submit (tcp:receive $c))) ((io:event $r1 (tcp:received $c $B1)) %s)" % (WAIT % "$r1"),
            "((io:pending $r2) (io:submit (tcp:receive $c))) ((io:event $r2 (tcp:received $c $B2)) %s)" % (WAIT % "$r2"),
            "((io:pending $r3) (io:submit (tcp:receive $c))) ((io:event $r3 (tcp:received $c $B3)) %s)" % (WAIT % "$r3"),
            WAIT % "$x"),
         ['(RESULT (io:event C (tcp:connected C)) (io:event S (tcp:sent C)) (io:event S (tcp:sent C))'
          ' (io:event S (tcp:sent C)) "hello" "" "ελληνικά" (io:event X (tcp:closed C "")))'],
         {"echo": [b"hello", b"", "ελληνικά".encode()]}),
        ("frames-be32 split header, partial payload, coalesced frames, wait-ready",
         "!(let* (%s ($o %s) %s"
         " ((io:pending $r1) (io:submit (tcp:receive $c)))"
         " ($ready (io:wait-ready $r1 5000))"
         " ((io:event $r1 (tcp:received $c $b1)) %s)"
         " ((io:pending $r2) (io:submit (tcp:receive $c))) ((io:event $r2 (tcp:received $c $b2)) %s)"
         " ((io:pending $r3) (io:submit (tcp:receive $c))) ((io:event $r3 (tcp:received $c $b3)) %s)"
         " %s)"
         " (println! (RESULT (== $ready (io:ready ($r1))) (binary:from-utf8 $b1) (binary:from-utf8 $b2) (binary:from-utf8 $b3) $R4)))"
         % (connect(url, "frames-be32"), WAIT % "$c", send_utf8("m", "split"),
            WAIT % "$r1", WAIT % "$r2", WAIT % "$r3", receive("r4")),
         ['(RESULT true "hello world" "two" "" (io:event R (tcp:closed C "")))'],
         {}),
        ("frames-be32 raw non-UTF-8 binary round-trip",
         "!(let* (%s ($o %s) %s"
         " ((io:pending $r1) (io:submit (tcp:receive $c))) ((io:event $r1 (tcp:received $c $raw)) %s)"
         " ($want (tensor:from-values u8 (5) (0 128 255 254 1)))"
         " ($match (== $raw $want))"
         " ($utf8err (binary:from-utf8 $raw))"
         " ((io:pending $s) (io:submit (tcp:send $c $raw))) ($S %s)"
         " ((io:pending $x) (io:submit (tcp:close $c))) ($cx %s))"
         " (println! (RESULT $match $utf8err $S $cx)))"
         % (connect(url, "frames-be32"), WAIT % "$c", send_utf8("m", "binary"),
            WAIT % "$r1", WAIT % "$s", WAIT % "$x"),
         ['(RESULT true (Binary:Fault invalid-utf8) (io:event S (tcp:sent C)) (io:event X (tcp:closed C "")))'],
         {"binary": b"\x00\x80\xff\xfe\x01"}),
        ("frames-be32 oversized frame refused",
         "!(let* (%s ($o %s) %s %s) (println! (RESULT $R1)))"
         % (connect(url, "frames-be32", 50), WAIT % "$c", send_utf8("m", "oversize"), receive("r1")),
         ['(RESULT (io:event R (tcp:closed C "frame longer than max-bytes")))'],
         {}),
        ("frames-be32 truncated header closes cleanly after prior complete frame",
         "!(let* (%s ($o %s) %s"
         " ((io:pending $r1) (io:submit (tcp:receive $c))) ((io:event $r1 (tcp:received $c $b1)) %s)"
         " %s) (println! (RESULT (binary:from-utf8 $b1) $R2)))"
         % (connect(url, "frames-be32"), WAIT % "$c", send_utf8("m", "trunc_header"),
            WAIT % "$r1", receive("r2")),
         ['(RESULT "ok" (io:event R (tcp:closed C "truncated frame")))'],
         {}),
        ("frames-be32 truncated payload refused without delivering partial bytes",
         "!(let* (%s ($o %s) %s %s) (println! (RESULT $R1)))"
         % (connect(url, "frames-be32"), WAIT % "$c", send_utf8("m", "trunc_body"), receive("r1")),
         ['(RESULT (io:event R (tcp:closed C "truncated frame")))'],
         {}),
        ("frames-be32 send rejects plain string instead of Bytes",
         "!(let* (%s ($o %s) ($bad (io:submit (tcp:send $c \"not-bytes\")))"
         " ((io:pending $x) (io:submit (tcp:close $c))) ($cx %s)) (println! (RESULT $bad)))"
         % (connect(url, "frames-be32"), WAIT % "$c", WAIT % "$x"),
         ['(RESULT (Error (io:submit) "expected (tcp:send connection bytes)"))'],
         {}),
        ("frames-be32 flood through a small queue",
         drain_framed + "!(let* (%s ($o %s) %s ((io:pending $t) (io:submit (timer:after 500))) ($slept %s)"
         " ($digest (drain-framed $c %d \"\"))) (println! (RESULT $digest)))"
         % (connect(url, "frames-be32", 16384), WAIT % "$c", send_utf8("m", "flood"), WAIT % "$t", FLOOD_COUNT),
         ['(RESULT "%s")' % flood_digest()],
         {}),
    ]


def bytes_cases(url, text_url):
    send_bytes = lambda name, text: (
        '((io:pending $%s) (io:submit (tcp:send $c (binary:utf8 "%s")))) ($%s %s)'
        % (name, text, name.upper(), WAIT % ("$" + name))
    )
    recv_all_helper = """
(= (recv-until-close $c $chunk-size $acc)
   (let* (((io:pending $r) (io:submit (tcp:receive $c $chunk-size)))
          ((io:event $r $out) (io:wait $r 5000)))
     (case $out
       (((tcp:received $c $b)
         (recv-until-close $c $chunk-size (tensor:concatenate $acc $b 0)))
        ((tcp:closed $c $reason) (Pair $acc $reason))))))
(= (recv-n $c $need $acc)
   (if (<= $need 0)
       $acc
       (let* (((io:pending $r) (io:submit (tcp:receive $c $need)))
              ((io:event $r (tcp:received $c $b)) (io:wait $r 5000))
              (($got) (tensor:shape $b)))
         (recv-n $c (- $need $got) (tensor:concatenate $acc $b 0)))))
"""
    return [
        ("bytes raw non-UTF-8 binary round-trip",
         recv_all_helper +
         "!(let* (%s ($o %s) %s"
         " ($raw (recv-n $c 9 (tensor:from-values u8 (0) ())))"
         " ($want (tensor:from-values u8 (9) (128 255 0 254 1 195 40 13 10)))"
         " ($match (== $raw $want))"
         " ($utf8err (binary:from-utf8 $raw))"
         " ((io:pending $s) (io:submit (tcp:send $c $raw))) ($S %s)"
         " ((io:pending $x) (io:submit (tcp:close $c))) ($cx %s))"
         " (println! (RESULT $match $utf8err $S $cx)))"
         % (connect(url, "bytes"), WAIT % "$c", send_bytes("m", "binary\\n"),
            WAIT % "$s", WAIT % "$x"),
         ['(RESULT true (Binary:Fault invalid-utf8) (io:event S (tcp:sent C)) (io:event X (tcp:closed C "")))'],
         {"binary": b"\x80\xff\x00\xfe\x01\xc3\x28\r\n"}),
        ("bytes caller count slicing preserves FIFO order and 1-arg default",
         "!(let* (%s ($o %s) %s"
         " ((io:pending $t) (io:submit (timer:after 60))) ($slept %s)"
         " ((io:pending $r1) (io:submit (tcp:receive $c 3))) ((io:event $r1 (tcp:received $c $b1)) %s)"
         " ((io:pending $r2) (io:submit (tcp:receive $c 3))) ((io:event $r2 (tcp:received $c $b2)) %s)"
         " ((io:pending $r3) (io:submit (tcp:receive $c 3))) ((io:event $r3 (tcp:received $c $b3)) %s)"
         " ((io:pending $r4) (io:submit (tcp:receive $c))) ((io:event $r4 (tcp:received $c $b4)) %s)"
         " ((io:pending $r5) (io:submit (tcp:receive $c 3))) ($R5 %s)"
         " ((io:pending $x) (io:submit (tcp:close $c))) ($cx %s))"
         " (println! (RESULT (binary:from-utf8 $b1) (binary:from-utf8 $b2) (binary:from-utf8 $b3)"
         " (binary:from-utf8 $b4) $R5 $cx)))"
         % (connect(url, "bytes"), WAIT % "$c", send_bytes("m", "slice\\n"), WAIT % "$t",
            WAIT % "$r1", WAIT % "$r2", WAIT % "$r3", WAIT % "$r4", WAIT % "$r5", WAIT % "$x"),
         ['(RESULT "012" "345" "678" "9" (io:event R (tcp:closed C "")) (io:event X (tcp:closed C "")))'],
         {}),
        ("bytes io:cancel on timed-out pending receive preserves connection and later bytes",
         recv_all_helper +
         "!(let* (%s ($o %s) %s"
         " ((io:pending $r1) (io:submit (tcp:receive $c 4096)))"
         " ((io:pending $t1) (io:submit (timer:after 40)))"
         " ((io:event $winner $ev) (io:wait 5000))"
         " ($timer-won (== $winner $t1))"
         " ($cancelled (io:cancel $r1))"
         " ((Pair $all $reason) (recv-until-close $c 4096 (tensor:from-values u8 (0) ())))"
         " ($want (tensor:from-values u8 (13) (97 102 116 101 114 45 99 97 110 99 101 108 255)))"
         " ((io:pending $x) (io:submit (tcp:close $c))) ($cx %s))"
         " (println! (RESULT $timer-won $cancelled (== $all $want) $reason $cx)))"
         % (connect(url, "bytes"), WAIT % "$c", send_bytes("m", "cancel_idle\\n"), WAIT % "$x"),
         ['(RESULT true () true "" (io:event X (tcp:closed C "")))'],
         {}),
        ("bytes io:cancel after partial take untakes bytes in exact FIFO order",
         recv_all_helper +
         "!(let* (%s ($o %s) %s"
         " ((io:pending $t) (io:submit (timer:after 60))) ($slept %s)"
         " ((io:pending $r1) (io:submit (tcp:receive $c 2)))"
         " ($ready (io:wait-ready $r1 5000))"
         " ($cancelled (io:cancel $r1))"
         " ((Pair $all $reason) (recv-until-close $c 6 (tensor:from-values u8 (0) ())))"
         " ((io:pending $x) (io:submit (tcp:close $c))) ($cx %s))"
         " (println! (RESULT (== $ready (io:ready ($r1))) $cancelled (binary:from-utf8 $all) $reason $cx)))"
         % (connect(url, "bytes"), WAIT % "$c", send_bytes("m", "cancel_buffered\\n"), WAIT % "$t", WAIT % "$x"),
         ['(RESULT true () "ABCDEF" "" (io:event X (tcp:closed C "")))'],
         {}),
        ("tcp:shutdown rdwr wakes pending receive promptly while leaving handle owned",
         "!(let* (%s ($o %s) %s"
         " ((io:pending $r1) (io:submit (tcp:receive $c 4096)))"
         " ((io:pending $t) (io:submit (timer:after 30))) ($slept %s)"
         " ((io:pending $sh) (io:submit (tcp:shutdown $c rdwr)))"
         " ($SH (io:wait $sh 1000))"
         " ($R1 (io:wait $r1 1000))"
         " ((io:pending $x) (io:submit (tcp:close $c))) ($cx %s)"
         " ($late (io:submit (tcp:shutdown $c rdwr))))"
         " (println! (RESULT $SH $R1 $cx $late)))"
         % (connect(url, "bytes"), WAIT % "$c", send_bytes("m", "idle_shutdown\\n"), WAIT % "$t", WAIT % "$x"),
         ['(RESULT (io:event S (tcp:shut-down C)) (io:event R (tcp:closed C "")) (io:event X (tcp:closed C ""))'
          ' (Error (io:submit) "expected a TCP connection this runtime opened and has not released"))'],
         {}),
        ("tcp:shutdown rd drains buffered bytes then closes reads while writes still succeed",
         "!(let* (%s ($o %s) %s"
         " ((io:pending $t) (io:submit (timer:after 60))) ($slept %s)"
         " ((io:pending $sh) (io:submit (tcp:shutdown $c rd))) ($SH %s)"
         " ((io:pending $r1) (io:submit (tcp:receive $c 64))) ((io:event $r1 (tcp:received $c $b1)) %s)"
         " ((io:pending $r2) (io:submit (tcp:receive $c 64))) ($R2 %s)"
         " %s"
         " ((io:pending $x) (io:submit (tcp:close $c))) ($cx %s))"
         " (println! (RESULT $SH (binary:from-utf8 $b1) $R2 $W $cx)))"
         % (connect(url, "bytes"), WAIT % "$c", send_bytes("m", "shut_rd\\n"), WAIT % "$t",
            WAIT % "$sh", WAIT % "$r1", WAIT % "$r2", send_bytes("w", "reply"), WAIT % "$x"),
         ['(RESULT (io:event S (tcp:shut-down C)) "queued" (io:event R (tcp:closed C ""))'
          ' (io:event W (tcp:sent C)) (io:event X (tcp:closed C "")))'],
         {"shut_rd": b"reply"}),
        ("tcp:shutdown wr signals peer EOF while reads still succeed and later sends fail cleanly",
         recv_all_helper +
         "!(let* (%s ($o %s) %s %s"
         " ((io:pending $sh) (io:submit (tcp:shutdown $c wr))) ($SH %s)"
         " ((io:pending $late) (io:submit (tcp:send $c (binary:utf8 \"too-late\")))) ($LATE %s)"
         " ((Pair $reply $reason) (recv-until-close $c 64 (tensor:from-values u8 (0) ())))"
         " ((io:pending $x) (io:submit (tcp:close $c))) ($cx %s))"
         " (println! (RESULT $SH $LATE (binary:from-utf8 $reply) $reason $cx)))"
         % (connect(url, "bytes"), WAIT % "$c", send_bytes("m", "shut_wr\\n"),
            send_bytes("w", "half-close"), WAIT % "$sh", WAIT % "$late", WAIT % "$x"),
         ['(RESULT (io:event S (tcp:shut-down C)) (io:event L (tcp:closed C "write shut down"))'
          ' "peer-saw-eof" "" (io:event X (tcp:closed C "")))'],
         {"shut_wr": b"half-close"}),
        ("bytes and shutdown argument refusals",
         "!(let* (%s ($o %s)"
         " ($e1 (io:submit (tcp:receive $c 0)))"
         " ($e2 (io:submit (tcp:receive $c -5)))"
         " ($e3 (io:submit (tcp:send $c \"plain\")))"
         " ($e4 (io:submit (tcp:shutdown $c bogus)))"
         " ((io:pending $x) (io:submit (tcp:close $c))) ($cx %s))"
         " (println! (RESULT $e1 $e2 $e3 $e4)))\n"
         "!(let* (%s ($o %s)"
         " ($e5 (io:submit (tcp:receive $c 4)))"
         " ((io:pending $x) (io:submit (tcp:close $c))) ($cx %s))"
         " (println! (RESULT $e5)))"
         % (connect(url, "bytes"), WAIT % "$c", WAIT % "$x",
            connect(text_url, "pieces"), WAIT % "$c", WAIT % "$x"),
         ['(RESULT (Error (io:submit) "expected (tcp:receive connection [max-bytes])")'
          ' (Error (io:submit) "expected (tcp:receive connection [max-bytes])")'
          ' (Error (io:submit) "expected (tcp:send connection bytes)")'
          ' (Error (io:submit) "expected (tcp:shutdown connection rd|wr|rdwr)"))',
          '(RESULT (Error (io:submit) "expected (tcp:receive connection)"))'],
         {}),
    ]


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("binary", type=Path)
    arguments = parser.parse_args()
    binary = arguments.binary.resolve()
    with tempfile.TemporaryDirectory() as directory:
        result, _ = run(binary, directory, "!(println! (io:capabilities))")
    if "tcp" not in result.stdout.replace("(", " ").replace(")", " ").split():
        print("io tcp: skipped, this build has no TCP provider")
        return 0
    server = Server()
    framed_server = FramedServer()
    raw_server = RawBytesServer()
    url = "tcp://127.0.0.1:%d" % server.port
    framed_url = "tcp://127.0.0.1:%d" % framed_server.port
    raw_url = "tcp://127.0.0.1:%d" % raw_server.port
    failures, total = [], 0
    with tempfile.TemporaryDirectory() as directory:
        for name, body, want, observed in cases(url):
            result, got = run(binary, directory, body)
            total += 1
            if result.returncode or got != [shape(w) for w in want]:
                failures.append((name, result.returncode, got, [shape(w) for w in want], result.stderr[-600:]))
            for behavior, facts in observed.items():
                total += 1
                for _ in range(40):
                    if behavior in server.observed:
                        break
                    time.sleep(0.05)
                if server.observed.get(behavior) != facts:
                    failures.append((name + " (server)", 0, server.observed.get(behavior), facts, ""))
        for name, body, want, observed in framed_cases(framed_url):
            result, got = run(binary, directory, body)
            total += 1
            if result.returncode or got != [shape(w) for w in want]:
                failures.append((name, result.returncode, got, [shape(w) for w in want], result.stderr[-600:]))
            for behavior, facts in observed.items():
                total += 1
                for _ in range(40):
                    if behavior in framed_server.observed:
                        break
                    time.sleep(0.05)
                if framed_server.observed.get(behavior) != facts:
                    failures.append((name + " (server)", 0, framed_server.observed.get(behavior), facts, ""))
        for name, body, want, observed in bytes_cases(raw_url, url):
            t0 = time.monotonic()
            result, got = run(binary, directory, body)
            elapsed = time.monotonic() - t0
            total += 1
            if result.returncode or got != [shape(w) for w in want]:
                failures.append((name, result.returncode, got, [shape(w) for w in want], result.stderr[-600:]))
            elif "wakes pending receive promptly" in name and elapsed > 2.5:
                failures.append((name + " (latency)", 0, [f"{elapsed:.3f}s"], ["< 2.5s"], ""))
            for behavior, facts in observed.items():
                total += 1
                for _ in range(40):
                    if behavior in raw_server.observed:
                        break
                    time.sleep(0.05)
                if raw_server.observed.get(behavior) != facts:
                    failures.append((name + " (server)", 0, raw_server.observed.get(behavior), facts, ""))
        for name, (result, got), want in tls_cases(binary, directory) or []:
            total += 1
            if got != want:
                failures.append((name, result.returncode, got, want, result.stderr[-600:]))
    server.stop()
    framed_server.stop()
    raw_server.stop()
    for name, code, got, want, err in failures:
        print("FAIL %s (exit %s):\n  got  %s\n  want %s\n  %s" % (name, code, str(got)[:600], want, err.strip()[:300]))
    print("io tcp: %d checks, %d failures" % (total, len(failures)))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
