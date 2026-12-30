"""Run with /usr/bin/python3 tests/cloud.py. No Internet or desktop credentials needed."""
import base64
import contextlib
import http.server
import importlib.util
import json
import os
from pathlib import Path
import sqlite3
import ssl
import subprocess
import tempfile
import threading
import unittest
import uuid

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("worker", ROOT / "src/cloud.py")
worker = importlib.util.module_from_spec(spec)
spec.loader.exec_module(worker)


class Server(http.server.BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def reply(self, code, data=b""):
        self.send_response(code)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def request_file(self):
        if self.headers.get("Authorization") != "Basic " + base64.b64encode(b"user:token").decode():
            self.reply(401)
            return None
        if self.path.startswith("/redirect/"):
            self.reply(302)
            return None
        assert self.path.startswith("/test%20folder/")
        return self.path.split("/")[-1]

    def do_PROPFIND(self):
        if self.request_file() is None:
            return
        assert self.headers.get("Depth") == "1"
        entries = "".join(f"<d:response><d:href>/test%20folder/{name}</d:href></d:response>"
                          for name in self.server.files)
        self.reply(207, f'<d:multistatus xmlns:d="DAV:">{entries}</d:multistatus>'.encode())

    def do_PUT(self):
        name = self.request_file()
        if name:
            assert self.headers["If-None-Match"] == "*"
            self.server.files[name] = self.rfile.read(int(self.headers["Content-Length"]))
            self.reply(201)

    def do_GET(self):
        name = self.request_file()
        if name:
            self.reply(200, self.server.files[name] + (b"x" if self.server.damage else b""))

    def do_DELETE(self):
        name = self.request_file()
        if name:
            del self.server.files[name]
            self.reply(204)


class Cloud(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.folder = Path(cls.tmp.name)
        cert, key = cls.folder / "cert.pem", cls.folder / "key.pem"
        subprocess.run(["openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes", "-days", "1",
                        "-subj", "/CN=localhost", "-addext", "subjectAltName=IP:127.0.0.1",
                        "-keyout", key, "-out", cert], stderr=subprocess.DEVNULL, check=True)
        cls.server = http.server.HTTPServer(("127.0.0.1", 0), Server)
        ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        ctx.load_cert_chain(cert, key)
        cls.server.socket = ctx.wrap_socket(cls.server.socket, server_side=True)
        cls.thread = threading.Thread(target=cls.server.serve_forever, daemon=True)
        cls.thread.start()
        cls.env = dict(os.environ, SSL_CERT_FILE=str(cert))
        cls.url = f"https://127.0.0.1:{cls.server.server_port}/test folder"
        cls.db = cls.folder / "test.db"
        with contextlib.closing(sqlite3.connect(cls.db)) as db:
            db.execute("CREATE TABLE memos(body TEXT)")
            db.execute("INSERT INTO memos VALUES('sample private memo')")
            db.commit()

    @classmethod
    def tearDownClass(cls):
        cls.server.shutdown()
        cls.thread.join()
        cls.server.server_close()
        cls.tmp.cleanup()

    def setUp(self):
        self.server.files = {"unrelated.txt": b"important"}
        self.server.damage = False
        self.job = dict(url=self.url, user="user", token="token", password="dummy test phrase",
                        device="a" * 32, path=str(self.db))

    def call(self, action, **kw):
        proc = subprocess.run(["/usr/bin/python3", "-I", ROOT / "src/cloud.py"],
                              input=json.dumps(dict(self.job, action=action, **kw)), text=True,
                              env=self.env, capture_output=True, check=True, timeout=15)
        return json.loads(proc.stdout)

    def test_roundtrip(self):
        self.assertEqual(self.call("upload"), {})
        self.assertEqual(self.call("upload"), {})
        names = self.call("list")["files"]
        self.assertEqual(len(names), 2)
        encrypted = self.server.files[names[0]]
        self.assertNotIn(b"sample private memo", encrypted)
        self.assertNotEqual(encrypted, self.server.files[names[1]])
        target = self.folder / "restore.db"
        args = dict(path=str(target), file=names[0])
        self.assertIn("error", self.call("restore", password="another test pass", **args))
        self.server.damage = True
        self.assertIn("error", self.call("restore", **args))
        self.assertFalse(target.exists())
        self.server.damage = False
        self.assertEqual(self.call("restore", **args), {})
        self.assertEqual(self.db.read_bytes(), target.read_bytes())

    def test_transport(self):
        self.assertIn("error", self.call("list", token="bad"))
        self.assertIn("重定向", self.call("list", url=self.url.replace("test folder", "redirect"))["error"])
        self.assertIn("error", self.call("upload", password="short"))
        self.env = dict(os.environ)
        self.assertIn("证书", self.call("list")["error"])
        for url in ("http://host/", "https://user:pass@host/", "https://host/?token=secret"):
            self.assertRaises(worker.Error, worker.endpoint, url)

    def test_prune(self):
        for i in range(32):
            self.server.files[f"DayNote-20260101T1200{i:02d}Z-{'a'*32}-{uuid.uuid4().hex}.dnb"] = b"old"
        other = f"DayNote-20260101T120000Z-{'b'*32}-{uuid.uuid4().hex}.dnb"
        self.server.files[other] = b"other device"
        self.server.damage = True
        self.assertIn("error", self.call("upload", prune=True))
        self.assertEqual(len(self.server.files), 35)
        self.server.damage = False
        self.assertEqual(self.call("upload", prune=True), {})
        self.assertEqual(len(self.server.files), 32)
        self.assertIn(other, self.server.files)
        self.assertIn("unrelated.txt", self.server.files)

    def test_application(self):
        env = dict(self.env, QT_QPA_PLATFORM="offscreen", DAYNOTE_TEST_DAV=self.url)
        subprocess.run([ROOT / "build/daynote", "--test"], env=env, check=True, timeout=40, cwd=ROOT)


if __name__ == "__main__":
    unittest.main()
