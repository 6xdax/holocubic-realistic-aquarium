"""Serve the HoloCubic serial mirror viewer on the local computer."""

import argparse
import struct
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from threading import Lock
from time import monotonic
import webbrowser

import serial


START, KEY, NEXT, STOP = (bytes((value,)) for value in range(0x1C, 0x20))
READY = b"!HCUSB3 READY\n"
MAGIC = b"HC3\x9d"
HEADER = struct.Struct("<4sBHHI")
ROW_HEADER = struct.Struct("<BH")
MONITOR_BAUD = 115200
MIRROR_BAUD = 921600
MAX_PAYLOAD = 16 * 1024 - HEADER.size
FRAME_TIMEOUT = 1.6
SIDE = 240
ROW_BYTES = SIDE * 2
FRAME_BYTES = SIDE * ROW_BYTES
IDLE, BUSY, DELTA, KEYFRAME = range(4)
MORE = 0x80


class FramePending(Exception):
    """The device is drawing or the next update spans several packets."""


def checksum(data):
    result = 2166136261
    for byte in data:
        result = ((result ^ byte) * 16777619) & 0xFFFFFFFF
    return result


def decode_rows(payload):
    rows = {}
    offset = 0
    while offset < len(payload):
        if offset + ROW_HEADER.size > len(payload):
            raise ValueError("Incomplete row header")
        y, length = ROW_HEADER.unpack_from(payload, offset)
        offset += ROW_HEADER.size
        if y >= SIDE or y in rows or not 0 < length <= ROW_BYTES or offset + length > len(payload):
            raise ValueError("Invalid row")
        encoded = payload[offset:offset + length]
        offset += length
        if length == ROW_BYTES:
            rows[y] = encoded
            continue
        if length % 3:
            raise ValueError("Invalid row encoding")
        row = bytearray()
        for i in range(0, length, 3):
            count = encoded[i]
            if not count or len(row) + count * 2 > ROW_BYTES:
                raise ValueError("Invalid pixel run")
            row.extend(encoded[i + 1:i + 3] * count)
        if len(row) != ROW_BYTES:
            raise ValueError("Incomplete row")
        rows[y] = row
    return rows


class UsbMirror:
    def __init__(self, port):
        self.port_name = port
        self.connection = None
        self.lock = Lock()
        self.stream = bytearray()
        self.pixels = bytearray(FRAME_BYTES)
        self.sequence = None
        self.last_request = None

    def open(self):
        connection = serial.Serial(baudrate=MONITOR_BAUD, timeout=0.05, write_timeout=0.5)
        connection.port = self.port_name
        connection.dtr = False
        connection.rts = False
        connection.open()
        self.connection = connection

    def close(self):
        if self.connection is None:
            return
        try:
            if self.connection.baudrate == MIRROR_BAUD:
                self.connection.write(STOP)
                self.connection.flush()
        except serial.SerialException:
            pass
        finally:
            self.connection.close()
            self.connection = None
            self.last_request = None

    def _read(self):
        self.stream.extend(self.connection.read(min(4096, self.connection.in_waiting or 1)))

    def _negotiate(self):
        # The device returns to monitor baud after an idle timeout. Also try
        # the mirror baud in case a previous viewer still had a session.
        for baud in (MONITOR_BAUD, MIRROR_BAUD):
            self.connection.baudrate = baud
            self.connection.reset_input_buffer()
            self.stream.clear()
            self.connection.write(START)
            deadline = monotonic() + 0.65
            while monotonic() < deadline:
                self._read()
                if READY in self.stream:
                    self.connection.baudrate = MIRROR_BAUD
                    self.stream.clear()
                    self.sequence = None
                    return
                del self.stream[:-len(READY)]
        raise TimeoutError("The device did not start a USB mirror session")

    def _packet(self):
        deadline = monotonic() + FRAME_TIMEOUT
        while monotonic() < deadline:
            start = self.stream.find(MAGIC)
            if start < 0:
                del self.stream[:1 - len(MAGIC)]
            else:
                del self.stream[:start]
                if len(self.stream) >= HEADER.size:
                    _, flags, sequence, size, expected = HEADER.unpack_from(self.stream)
                    if size > MAX_PAYLOAD or flags & ~(MORE | 3):
                        del self.stream[:1]
                        continue
                    end = HEADER.size + size
                    if len(self.stream) >= end:
                        payload = bytes(self.stream[HEADER.size:end])
                        del self.stream[:end]
                        if checksum(payload) != expected:
                            raise ValueError("USB packet checksum mismatch")
                        return flags, sequence, payload
            self._read()
        raise TimeoutError("The device did not return a complete USB packet")

    def _request(self):
        if self.last_request is None or monotonic() - self.last_request > 5.5:
            self._negotiate()
        self.last_request = monotonic()
        self.connection.write(KEY if self.sequence is None else NEXT)
        flags, sequence, payload = self._packet()
        kind = flags & ~MORE
        if kind == IDLE:
            self.sequence = None
            return None
        if kind == BUSY:
            raise FramePending()
        if kind == DELTA and (self.sequence is None or sequence != (self.sequence + 1) & 0xFFFF):
            raise ValueError("USB frame sequence was interrupted")

        rows = decode_rows(payload)
        if kind == KEYFRAME:
            self.pixels[:] = bytes(FRAME_BYTES)
        for y, row in rows.items():
            start = y * ROW_BYTES
            self.pixels[start:start + ROW_BYTES] = row
        self.sequence = sequence
        if flags & MORE:
            raise FramePending()
        return bytes(self.pixels)

    def frame(self):
        if not self.lock.acquire(blocking=False):
            raise FramePending()
        try:
            if self.connection is None:
                self.open()
            return self._request()
        except serial.SerialException:
            self.close()
            raise
        except TimeoutError:
            self.last_request = None
            raise
        except ValueError:
            self.sequence = None
            raise
        finally:
            self.lock.release()



def viewer_page():
    root = Path(__file__).resolve().parents[1]
    source = root / "src/driver/screen_mirror_page.h"
    return source.read_text(encoding="utf-8").split('R"HTML(', 1)[1].split(')HTML"', 1)[0].encode("utf-8")


class ViewerHandler(BaseHTTPRequestHandler):
    def log_message(self, format, *args):
        pass

    def _send(self, code, content_type, data=b""):
        self.send_response(code)
        self.send_header("Content-Type", content_type)
        self.send_header("Cache-Control", "no-store")
        if code == 200 and content_type == "application/octet-stream":
            self.send_header("X-Frame-Format", "RGB565")
        if code != 204:
            self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        if data:
            self.wfile.write(data)

    def do_GET(self):
        try:
            if self.headers.get("Host") != f"127.0.0.1:{self.server.server_port}":
                self._send(403, "text/plain")
                return
            if self.path == "/":
                self._send(200, "text/html; charset=utf-8", self.server.page)
            elif self.path == "/frame":
                try:
                    frame = self.server.mirror.frame()
                except FramePending:
                    self._send(202, "text/plain")
                except (serial.SerialException, TimeoutError, ValueError):
                    self._send(503, "text/plain")
                else:
                    self._send(204 if frame is None else 200, "application/octet-stream", frame or b"")
            else:
                self._send(404, "text/plain")
        except (ConnectionResetError, BrokenPipeError):
            pass


def main():
    parser = argparse.ArgumentParser(description="通过 USB 串口在浏览器观看 HoloCubic")
    parser.add_argument("--port", default="COM3", help="USB 串口编号")
    parser.add_argument("--http-port", type=int, default=8765)
    parser.add_argument("--no-open", action="store_true", help="启动后仅打印浏览器地址")
    args = parser.parse_args()
    mirror = UsbMirror(args.port)
    try:
        mirror.open()
    except serial.SerialException as error:
        parser.exit(1, f"无法打开 {args.port}。请先关闭 PlatformIO 串口监视器，再检查 USB 连接。\n{error}\n")

    try:
        with ThreadingHTTPServer(("127.0.0.1", args.http_port), ViewerHandler) as server:
            server.page = viewer_page()
            server.mirror = mirror
            url = f"http://127.0.0.1:{server.server_port}/"
            print(f"{args.port} 已打开。在浏览器访问 {url}，按 Ctrl+C 停止。", flush=True)
            if not args.no_open:
                webbrowser.open(url)
            try:
                server.serve_forever()
            except KeyboardInterrupt:
                pass
    finally:
        with mirror.lock:
            mirror.close()


if __name__ == "__main__":
    main()
