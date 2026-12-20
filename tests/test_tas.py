"""Tester Assistant wire exchange against a synthetic local HSFZ carrier."""
import os
from pathlib import Path
import socket
import struct
import subprocess
import threading
import time
import unittest

from test_jobs import frame, receive

ROOT = Path(__file__).resolve().parents[1]
REQUEST = bytes.fromhex('f4f031010f0b12000322f150')
POSITIVE = bytes.fromhex('f0f471010f0b12000662f150010203')


class TesterAssistantTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.exe = ROOT / 'out/host/tas-probe.exe'
        cls.exe.parent.mkdir(parents=True, exist_ok=True)
        cmd = ['gcc', '-std=c99', '-Wall', '-Wextra', '-Werror', '-Iinclude',
               'src/transport.c', 'src/profile.c', 'src/core.c', 'tools/probe.c',
               '-lm', '-o', str(cls.exe)]
        if os.name == 'nt':
            cmd += ['-lws2_32']
        subprocess.run(cmd, cwd=ROOT, check=True)
        cls.driver = ROOT / 'out/host/tas-driver.exe'
        cmd[cmd.index('tools/probe.c')] = 'tests/tas_driver.c'
        cmd[cmd.index(str(cls.exe))] = str(cls.driver)
        subprocess.run(cmd, cwd=ROOT, check=True)

    def exchange(self, packets, fragmented=False, alive=False):
        errors = []
        with socket.socket() as server:
            server.bind(('127.0.0.1', 0))
            server.listen(1)
            server.settimeout(4)

            def work():
                try:
                    with server.accept()[0] as s:
                        s.settimeout(4)
                        self.assertEqual(receive(s), (1, REQUEST),
                                         'DDE read must be enclosed and addressed to TAS F0')
                        if alive:
                            s.sendall(frame(0x12, b''))
                            self.assertEqual(receive(s), (0x13, bytes.fromhex('00f4')))
                        data = b''.join(packets)
                        if fragmented:
                            for byte in data:
                                s.sendall(bytes([byte]))
                        else:
                            s.sendall(data)
                except Exception as error:
                    errors.append(error)

            thread = threading.Thread(target=work)
            thread.start()
            result = subprocess.run([str(self.exe), '--port', str(server.getsockname()[1])],
                                    capture_output=True, text=True, timeout=6)
            thread.join(5)
            self.assertFalse(thread.is_alive(), 'carrier thread did not finish')
            if errors:
                raise errors[0]
            return result

    def test_fragmented_tas_positive_ack_and_alive(self):
        r = self.exchange([frame(2, REQUEST), frame(1, POSITIVE)], True, True)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        self.assertIn('ECU_IDENTIFICATION_OK 62F150010203', r.stdout)

    def test_ack_is_not_an_ecu_response(self):
        self.assertEqual(self.exchange([frame(2, REQUEST)]).returncode, 2)

    def test_trace_distinguishes_router_ack_ecu_and_assistant(self):
        cases = [
            (b'', ('peer closed TCP connection', 'no ack/response'), 'HSFZ ACK\n'),
            (frame(2, REQUEST), ('HSFZ ACK', 'no response after ack'), 'DDE positive response'),
            (frame(2, REQUEST) + frame(1, POSITIVE),
             ('HSFZ ACK', 'DDE positive response'), 'no response after ack'),
            (frame(1, bytes.fromhex('f0f471010f0b1200037f2212')),
             ('DDE negative response NRC 12',), 'TAS negative response'),
            (frame(1, bytes.fromhex('f0f47f3122')),
             ('TAS negative response NRC 22',), 'DDE negative response'),
            (frame(0xff, b''), ('HSFZ NACK',), 'TAS negative response'),
            (frame(1, bytes.fromhex('f0f471010f0b12000762f150010203')),
             ('invalid TAS/DDE response',), 'DDE positive response'),
        ]
        for reply, expected, absent in cases:
            with self.subTest(reply=reply.hex()):
                def server(s):
                    self.assertEqual(receive(s), (1, REQUEST))
                    if reply:
                        s.sendall(reply)
                result = self.run_driver('once', server)
                self.assertIn('tx ', result.stderr)
                for message in expected:
                    self.assertIn(message, result.stderr)
                self.assertNotIn(absent, result.stderr)

    def test_inner_negative_is_dde_nrc(self):
        r = self.exchange([frame(1, bytes.fromhex('f0f471010f0b1200037f2212'))])
        self.assertEqual(r.returncode, 1, r.stdout)
        self.assertIn('nrc=12', r.stdout)
        self.assertIn('gateway_nrc=00', r.stdout)

    def test_outer_negative_is_gateway_failure(self):
        r = self.exchange([frame(1, bytes.fromhex('f0f47f3122'))])
        self.assertEqual(r.returncode, 4, r.stdout)
        self.assertIn('nrc=00', r.stdout)
        self.assertIn('gateway_nrc=22', r.stdout)

    def test_outer_and_inner_pending_then_positive(self):
        r = self.exchange([frame(1, bytes.fromhex('f0f47f3178')),
                           frame(1, bytes.fromhex('f0f471010f0b1200037f2278')),
                           frame(1, POSITIVE)])
        self.assertEqual(r.returncode, 0, r.stdout)

    def test_foreign_ecu_and_outer_addresses_ignored(self):
        wrong_ecu = bytearray(POSITIVE)
        wrong_ecu[6] = 0x13
        r = self.exchange([frame(1, bytes.fromhex('f1f471010f0b12000662f150010203')),
                           frame(1, bytes.fromhex('f0f571010f0b12000662f150010203')),
                           frame(1, bytes(wrong_ecu)), frame(1, POSITIVE)])
        self.assertEqual(r.returncode, 0, r.stdout)

    def test_malformed_tas_frames_rejected(self):
        for data in ('f0f471010f0b12000762f150010203',  # length too large
                     'f0f471010f0b12000562f150010203',  # trailing data
                     'f0f471010f0c12000662f150010203',  # different routine
                     'f0f471020f0b12000662f150010203',  # wrong subfunction
                     'f0f471010f0b120000',              # empty result
                     'f0f471010f0b12000362f150',        # DID without data
                     'f0f471010f0b12000662f151010203',  # wrong DID
                     'f0f471010f0b',                    # truncated envelope
                     'f0f47f31'):                       # truncated gateway NRC
            with self.subTest(data=data):
                r = self.exchange([frame(1, bytes.fromhex(data))])
                self.assertEqual(r.returncode, 3, r.stdout)

    def test_maximum_inner_payload_and_overflow(self):
        body = bytes.fromhex('62f150') + bytes(509)
        envelope = bytes.fromhex('f0f471010f0b12') + struct.pack('>H', len(body)) + body
        self.assertEqual(self.exchange([frame(1, envelope)]).returncode, 0)
        self.assertEqual(self.exchange([frame(1, envelope + b'x')]).returncode, 3)

    def test_nack_still_a_gateway_failure(self):
        self.assertEqual(self.exchange([frame(0xff, b'')]).returncode, 4)

    def run_driver(self, mode, handler):
        errors = []
        with socket.socket() as server:
            server.bind(('127.0.0.1', 0))
            server.listen(1)
            server.settimeout(3)

            def work():
                try:
                    with server.accept()[0] as s:
                        s.settimeout(3)
                        handler(s)
                except Exception as error:
                    errors.append(error)

            thread = threading.Thread(target=work)
            thread.start()
            result = subprocess.run([str(self.driver), str(server.getsockname()[1]), mode],
                                    capture_output=True, text=True, timeout=5)
            thread.join(4)
            self.assertFalse(thread.is_alive())
            if errors:
                raise errors[0]
            return result

    def test_persistent_session_and_readonly_guard(self):
        for mode, count in (('twice', 2), ('denied', 1)):
            def server(s):
                for _ in range(count):
                    self.assertEqual(receive(s), (1, REQUEST))
                    s.sendall(frame(1, POSITIVE))
                self.assertEqual(s.recv(1), b'')
            r = self.run_driver(mode, server)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            self.assertIn('opened=1', r.stdout)

    def test_expired_budget_sends_nothing(self):
        def server(s):
            self.assertEqual(s.recv(1), b'')
        r = self.run_driver('expired', server)
        self.assertEqual(r.returncode, 2, r.stdout)
        self.assertIn('opened=0', r.stdout)

    def test_outer_pending_does_not_extend_total_budget(self):
        def server(s):
            self.assertEqual(receive(s), (1, REQUEST))
            for _ in range(10):
                try:
                    s.sendall(frame(1, bytes.fromhex('f0f47f3178')))
                    time.sleep(.04)
                except (BrokenPipeError, ConnectionResetError, ConnectionAbortedError):
                    break
        started = time.monotonic()
        r = self.run_driver('pending-deadline', server)
        self.assertEqual(r.returncode, 2, r.stdout)
        self.assertIn('opened=0', r.stdout)
        self.assertIn('TAS response pending', r.stderr)
        self.assertIn('read timeout', r.stderr)
        self.assertLess(time.monotonic() - started, 1.5)


if __name__ == '__main__':
    unittest.main()
