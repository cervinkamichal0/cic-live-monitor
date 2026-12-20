import os
from pathlib import Path
import socket
import struct
import subprocess
import threading
import time
import unittest

ROOT = Path(__file__).resolve().parents[1]
def frame(kind, data):
    return struct.pack('>IH', len(data), kind) + data

class DiagTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.exe = ROOT / ('out/host/probe.exe' if os.name == 'nt' else 'out/host/probe')
        cls.exe.parent.mkdir(parents=True, exist_ok=True)
        cmd = ['gcc','-std=c99','-Wall','-Wextra','-Werror','-Iinclude',
               'src/transport.c','src/profile.c','src/core.c','tools/probe.c','-lm','-o',str(cls.exe)]
        if os.name == 'nt': cmd += ['-lws2_32']
        subprocess.run(cmd,cwd=ROOT,check=True)

    def exchange(self, packets, fragment=False, hold=0):
        errors=[]
        with socket.socket() as server:
            server.bind(('127.0.0.1',0));server.listen(1);server.settimeout(3)
            def work():
                try:
                    with server.accept()[0] as s:
                        s.settimeout(3)
                        data=b''
                        while len(data)<11:
                            chunk=s.recv(11-len(data))
                            if not chunk:break
                            data+=chunk
                        self.assertEqual(data,frame(1,bytes.fromhex('f41222f150')))
                        payload=b''.join(packets)
                        if fragment:
                            for byte in payload:s.sendall(bytes([byte]))
                        else:s.sendall(payload)
                        if hold:time.sleep(hold)
                except Exception as e: errors.append(e)
            thread=threading.Thread(target=work);thread.start()
            result=subprocess.run([str(self.exe),'--direct-hsfz','--port',str(server.getsockname()[1])],
                                  cwd=ROOT,capture_output=True,text=True,timeout=5)
            thread.join(4)
            if errors: raise errors[0]
            return result

    def test_fragmented_positive(self):
        r=self.exchange([frame(2,bytes.fromhex('f41222f150')),
                         frame(1,bytes.fromhex('12f462f150010203'))],True)
        self.assertEqual(r.returncode,0,r.stdout+r.stderr)
        self.assertIn('ECU_IDENTIFICATION_OK',r.stdout)

    def test_ack_is_not_identification(self):
        r=self.exchange([frame(2,bytes.fromhex('f41222f150'))])
        self.assertEqual(r.returncode,2,r.stdout+r.stderr)

    def test_negative(self):
        r=self.exchange([frame(1,bytes.fromhex('12f47f2212'))])
        self.assertEqual(r.returncode,1,r.stdout+r.stderr)

    def test_pending_then_positive(self):
        r=self.exchange([frame(1,bytes.fromhex('12f47f2278')),
                         frame(1,bytes.fromhex('12f462f150010203'))])
        self.assertEqual(r.returncode,0,r.stdout+r.stderr)

    def test_wrong_ecu_not_accepted(self):
        r=self.exchange([frame(1,bytes.fromhex('62f462f150010203'))])
        self.assertEqual(r.returncode,2,r.stdout+r.stderr)

    def test_wrong_did_rejected(self):
        r=self.exchange([frame(1,bytes.fromhex('12f462f18a010203'))])
        self.assertNotEqual(r.returncode,0)

    def test_header_without_identity_data_rejected(self):
        r=self.exchange([frame(1,bytes.fromhex('12f462f150'))])
        self.assertNotEqual(r.returncode,0)

    def test_empty_ack_rejected(self):
        self.assertEqual(self.exchange([frame(2,b'')]).returncode,3)

    def test_oversized_or_truncated(self):
        self.assertEqual(self.exchange([struct.pack('>IH',513,1)]).returncode,3)
        self.assertEqual(self.exchange([struct.pack('>IH',8,1)+b'ab']).returncode,2)

    def test_partial_frame_has_global_deadline(self):
        started=time.monotonic()
        r=self.exchange([struct.pack('>IH',8,1)+b'ab'],hold=2.3)
        self.assertEqual(r.returncode,2,r.stdout+r.stderr)
        self.assertLess(time.monotonic()-started,3.5)

if __name__=='__main__':unittest.main()
