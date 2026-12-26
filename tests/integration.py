"""Run with dbus-run-session -- /usr/bin/python3 tests/integration.py in X11."""
import datetime
import json
import os
import sqlite3
import subprocess
import tempfile
from pathlib import Path

import dbus
import dbus.service
from dbus.mainloop.glib import DBusGMainLoop
from gi.repository import GLib

DBusGMainLoop(set_as_default=True)
bus = dbus.SessionBus()
loop = GLib.MainLoop()
watcher = "org.kde.StatusNotifierWatcher"
alerts = "org.freedesktop.Notifications"
assert not bus.name_has_owner(watcher) and not bus.name_has_owner(alerts)
seen = set()


class Sink(dbus.service.Object):
    @dbus.service.method("org.freedesktop.DBus.Introspectable", in_signature="", out_signature="s")
    def Introspect(self):
        return """<node><interface name="org.kde.StatusNotifierWatcher">
          <property name="IsStatusNotifierHostRegistered" type="b" access="read"/>
          <method name="RegisterStatusNotifierItem"><arg type="s" direction="in"/></method>
          </interface></node>"""

    @dbus.service.method(watcher, in_signature="s", out_signature="")
    def RegisterStatusNotifierItem(self, item):
        seen.add("tray")
        print("tray", item, flush=True)

    @dbus.service.method("org.freedesktop.DBus.Properties", in_signature="ss", out_signature="v")
    def Get(self, interface, key):
        return dbus.Boolean(True)

    @dbus.service.method(alerts, in_signature="susssasa{sv}i", out_signature="u")
    def Notify(self, app, replaces, icon, summary, body, actions, hints, timeout):
        if "测试任务" in body:
            seen.add("notification")
        return 1


with tempfile.TemporaryDirectory() as tmp:
    os.environ.update(XDG_RUNTIME_DIR=tmp, XDG_DATA_HOME=tmp, XDG_CONFIG_HOME=tmp, GSETTINGS_BACKEND="memory")
    exe = str(Path("build/daynote").resolve())
    data = Path(tmp) / "daynote"
    data.mkdir()
    (data / "settings.ini").write_text("[General]\nkeys=, , \n")
    db = sqlite3.connect(data / "daynote.db")
    db.execute("CREATE TABLE tasks(id TEXT PRIMARY KEY,d TEXT,s TEXT,data TEXT)")
    today = datetime.date.today().isoformat()
    sample = dict(id="1", date=today, time="00:00", title="测试任务")
    db.execute("INSERT INTO tasks VALUES(?,?,?,?)", ("1", today, "", json.dumps(sample)))
    db.commit()
    services = [Sink(bus, "/StatusNotifierWatcher"), Sink(bus, "/org/freedesktop/Notifications")]
    bus.request_name(alerts)
    app = subprocess.Popen([exe, "--background"])
    try:
        GLib.timeout_add(900, lambda: (bus.request_name(watcher), False)[1])
        GLib.timeout_add(3300, loop.quit)
        loop.run()
        assert app.poll() is None
        assert seen == {"tray", "notification"}, seen
    finally:
        subprocess.run([exe, "--quit"], check=True)
        app.wait(timeout=4)
