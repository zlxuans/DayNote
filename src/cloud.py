"""DayNote's one-shot WebDAV worker. Receive configuration via stdin only."""
import base64
import hashlib
import http.client
import json
import re
import ssl
import sys
import uuid
from datetime import datetime, timezone
from pathlib import Path
from urllib.parse import quote, unquote, urlsplit

from defusedxml import ElementTree
from nacl import exceptions, pwhash, secret, utils

MAGIC = b"DayNote\x01"
LIMIT = 64 * 1024 * 1024
NAME = re.compile(r"DayNote-\d{8}T\d{6}Z-[0-9a-f]{32}-[0-9a-f]{32}\.dnb")


class Error(Exception):
    pass


def cipher(password, salt):
    # Version 1 fixes the KDF parameters, independent of future library defaults.
    key = pwhash.argon2id.kdf(secret.Aead.KEY_SIZE, password.encode(), salt,
                              opslimit=2, memlimit=64 * 1024 * 1024)
    return secret.Aead(key)


def encrypt(data, password):
    salt = utils.random(pwhash.argon2id.SALTBYTES)
    header = MAGIC + salt
    return header + cipher(password, salt).encrypt(data, header)


def decrypt(data, password):
    start = len(MAGIC) + pwhash.argon2id.SALTBYTES
    if not data.startswith(MAGIC) or len(data) < start + 40:
        raise Error("备份格式不支持或文件不完整")
    try:
        return cipher(password, data[len(MAGIC):start]).decrypt(data[start:], data[:start])
    except exceptions.CryptoError:
        raise Error("备份口令错误或文件已损坏，未恢复数据") from None


def endpoint(url):
    if not url or any(ord(ch) < 32 for ch in url) or "\\" in url:
        raise Error("请填写有效的 HTTPS 目录地址")
    u = urlsplit(url)
    if (u.scheme != "https" or not u.hostname or u.username is not None
            or u.query or u.fragment or u.port == 0):
        raise Error("仅支持 HTTPS 目录地址，请勿包含账号、密码、查询参数或片段")
    path = unquote(u.path, errors="strict")
    if any(part in (".", "..") for part in path.split("/")):
        raise Error("目录不能包含相对路径")
    return u, quote(path.rstrip("/") + "/", safe="/-._~")


def keyring(action, profile, value=None):
    import gi
    gi.require_version("Secret", "1")
    from gi.repository import Secret, GLib
    schema = Secret.Schema.new("org.daynote.WebDAV", Secret.SchemaFlags.NONE,
                               {"profile": Secret.SchemaAttributeType.STRING})
    attrs = {"profile": "default"}
    try:
        if action == "forget":
            Secret.password_clear_sync(schema, attrs, None)
        elif action == "save":
            if not Secret.password_store_sync(schema, attrs, Secret.COLLECTION_DEFAULT,
                                              "日笺 · WebDAV", json.dumps(dict(value, profile=profile)), None):
                raise Error("无法保存到系统密钥环")
        else:
            data = Secret.password_lookup_sync(schema, attrs, None)
            saved = json.loads(data) if data else {}
            return saved if saved.get("profile") == profile else {}
    except GLib.Error:
        raise Error("系统密钥环不可用，请解锁后重试") from None


class Dav:
    def __init__(self, url, user, token):
        self.u, self.path = endpoint(url)
        self.auth = "Basic " + base64.b64encode((user + ":" + token).encode()).decode()
        self.context = ssl.create_default_context()

    def request(self, method, name="", body=None, headers=None):
        if name and not NAME.fullmatch(name):
            raise Error("备份文件名无效")
        conn = http.client.HTTPSConnection(self.u.hostname, self.u.port, timeout=30,
                                            context=self.context)
        try:
            conn.request(method, self.path + name, body,
                         {"Authorization": self.auth, **(headers or {})})
            response = conn.getresponse()
            code = response.status
            if code in (401, 403):
                raise Error("登录失败或权限不足，请检查账号、应用密码和目录权限")
            if 300 <= code < 400:
                raise Error("已拒绝重定向，请填入最终 HTTPS 目录地址")
            if code == 404:
                raise Error("找不到目录或文件，请先在网盘创建备份目录")
            if code not in {"GET": (200,), "PUT": (200, 201, 204),
                            "PROPFIND": (207,), "DELETE": (200, 204)}[method]:
                raise Error(f"WebDAV 请求失败（HTTP {code}）")
            limit = LIMIT + 1024 if method == "GET" else 4 * 1024 * 1024
            data = response.read(limit + 1)
            if len(data) > limit:
                raise Error("服务器响应过大，请检查备份大小或使用单独目录")
            return data
        finally:
            conn.close()

    def history(self):
        xml = self.request("PROPFIND", body=b'<propfind xmlns="DAV:"><prop><resourcetype/></prop></propfind>',
                           headers={"Depth": "1", "Content-Type": "application/xml; charset=utf-8"})
        root = ElementTree.fromstring(xml, forbid_dtd=True)
        if root.tag != "{DAV:}multistatus":
            raise Error("服务器未返回 WebDAV 目录")
        items = set()
        for node in root.findall("{DAV:}response"):
            href = node.findtext("{DAV:}href") or ""
            name = unquote(urlsplit(href).path.rsplit("/", 1)[-1])
            if NAME.fullmatch(name):
                items.add(name)
        return sorted(items, reverse=True)


def run(job):
    action = job["action"]
    url, user = job["url"], job["user"]
    if action == "forget":
        keyring(action, None)
        return {}
    endpoint(url)
    if not user or ":" in user:
        raise Error("请填写有效的 WebDAV 账号")
    profile = hashlib.sha256((url + "\0" + user).encode()).hexdigest()
    token, password = job.get("token"), job.get("password")
    needs_key = action in ("save", "upload", "restore")
    if not token or (needs_key and not password):
        saved = keyring("load", profile)
        token = token or saved.get("token")
        password = password or saved.get("password")
    if not token:
        raise Error("请填写网盘应用密码")
    if needs_key and (not password or len(password.strip()) < 12 or password == token):
        raise Error("请使用独立的备份口令，至少 12 个字符")
    if action == "save":
        keyring(action, profile, {"token": token, "password": password})
        return {}
    dav = Dav(url, user, token)
    if action == "list":
        return {"files": dav.history()}
    path = Path(job["path"])
    if action == "restore":
        data = decrypt(dav.request("GET", job["file"]), password)
        if not data.startswith(b"SQLite format 3\0"):
            raise Error("无效的日笺数据库")
        with path.open("xb") as output:
            output.write(data)
        return {}
    if action != "upload" or not re.fullmatch("[a-f0-9]{32}", job["device"]):
        raise Error("备份配置无效")
    if path.stat().st_size > LIMIT:
        raise Error("数据库超过 64 MiB，未上传")
    payload = encrypt(path.read_bytes(), password)
    stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ")
    device = job["device"]
    name = f"DayNote-{stamp}-{device}-{uuid.uuid4().hex}.dnb"
    dav.request("PUT", name, payload, {"If-None-Match": "*", "Content-Type": "application/octet-stream"})
    if dav.request("GET", name) != payload:
        raise Error("上传后回读校验失败，未清理历史备份")
    if job.get("prune"):
        try:
            previous = [f for f in dav.history() if f != name and f.split("-")[2] == device]
            for old in previous[29:]:
                dav.request("DELETE", old)
        except Exception:
            return {"warning": "上传已验证，部分历史备份未清理"}
    return {}


if __name__ == "__main__":
    try:
        result = run(json.load(sys.stdin))
    except Error as exc:
        result = {"error": str(exc)}
    except ssl.SSLError:
        result = {"error": "HTTPS 连接或证书校验失败"}
    except (OSError, http.client.HTTPException):
        result = {"error": "无法连接网盘或读写备份，请检查网络、地址与权限"}
    except Exception:
        result = {"error": "处理失败，请检查地址、系统密钥环及 WebDAV 响应"}
    print(json.dumps(result))
