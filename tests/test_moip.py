"""Loopback fixture owns the endpoint for the full test. No BMW software needed."""
import os
from pathlib import Path
import socket
import subprocess
import unittest

ROOT = Path(__file__).resolve().parents[1]

class MoipTests(unittest.TestCase):
    def test_receive_only(self):
        exe = ROOT/'out/host/moip_driver.exe'
        exe.parent.mkdir(parents=True,exist_ok=True)
        cmd = ['gcc','-std=gnu99','-Wall','-Wextra','-Werror','-Iinclude',
               'src/transport.c','src/profile.c','src/core.c','tests/moip_driver.c',
               '-lm','-o',str(exe)]
        if os.name=='nt':
            cmd.append('-lws2_32')
        subprocess.run(cmd,cwd=ROOT,check=True)
        with socket.socket() as server:
            if os.name=='nt':
                server.setsockopt(socket.SOL_SOCKET,socket.SO_EXCLUSIVEADDRUSE,1)
            else:
                server.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1)
            server.bind(('127.0.0.1',10200))
            server.settimeout(3)
            # Bound without listen: no external service can answer.
            r=subprocess.run([exe],capture_output=True,timeout=4,check=True)
            self.assertEqual(r.stdout.strip(),b'-1')
            server.listen(1)
            for mode,expected in [('quiet',b'0'),('data',b'1'),('close',b'2')]:
                with self.subTest(mode=mode), subprocess.Popen([exe],stdout=subprocess.PIPE) as proc:
                    try:
                        conn,addr=server.accept()
                        with conn:
                            self.assertEqual(addr[0],'127.0.0.1')
                            conn.settimeout(2)
                            if mode=='data':
                                conn.sendall(b'fixture only, no protocol')
                            if mode=='close':
                                conn.shutdown(socket.SHUT_WR)
                            self.assertEqual(conn.recv(1),b'')
                        self.assertEqual(proc.communicate(timeout=2)[0].strip(),expected)
                        self.assertEqual(proc.returncode,0)
                    finally:
                        if proc.poll() is None:
                            proc.kill()
