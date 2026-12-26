"""Isolated idle sample with 1000 completed tasks and 8 today."""
import datetime
import json
import os
import sqlite3
import subprocess
import sys
import tempfile
from pathlib import Path

with tempfile.TemporaryDirectory() as tmp:
    os.environ.update(XDG_RUNTIME_DIR=tmp, XDG_DATA_HOME=tmp, XDG_CONFIG_HOME=tmp,
                      GSETTINGS_BACKEND="memory")
    data = Path(tmp) / "daynote"
    data.mkdir()
    (data / "settings.ini").write_text("[General]\nkeys=, , \n")
    exe = str(Path("build/daynote").resolve())
    db = sqlite3.connect(data / "daynote.db")
    db.execute("CREATE TABLE tasks(id TEXT PRIMARY KEY,d TEXT,s TEXT,data TEXT)")
    for number in range(1008):
        day = (datetime.date.today() - datetime.timedelta(days=(number // 8))).isoformat()
        task = dict(id=str(number), title=f"性能测试 {number}", date=day, done=number >= 8)
        db.execute("INSERT INTO tasks VALUES(?,?,?,?)", (str(number), day, "", json.dumps(task)))
    db.commit()
    app = subprocess.Popen([exe, "--background"])
    try:
        import time
        time.sleep(2)
        subprocess.run([sys.executable, "tests/idle.py", str(app.pid), "15"], check=True)
    finally:
        subprocess.run([exe, "--quit"], check=True)
        app.wait(timeout=5)
