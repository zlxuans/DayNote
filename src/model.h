#pragma once
#include <gio/gio.h>
#include <QtWidgets>
#include <QtSql>
#include <QtDBus>
// Ubuntu 22.04 links Qt to ICU 70. Only the stable C calendar API is used.
#ifdef DAYNOTE_ICU70
#define U_ICU_ENTRY_POINT_RENAME(x) x##_70
#endif
#include <unicode/ucal.h>
using J = QJsonObject;
using S = QString;
using D = QDate;
using DT = QDateTime;
using A = QJsonArray;
S dir;
S iso(D d = D::currentDate()) {
    return d.toString(Qt::ISODate);
}
D date(S s) {
    return D::fromString(s, Qt::ISODate);
}
S str(J t, S k) {
    return t[k].toString();
}
D day(J t) {
    return date(str(t, "date"));
}
S uid() {
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}
QMap<D, S> holidays;
QSet<int> years;
void loadDays(S file) {
    QFile f(file);
    if (!f.open(QFile::ReadOnly))
        return;
    while (!f.atEnd()) {
        auto a = QString::fromUtf8(f.readLine()).simplified().split(' ');
        S y = a.takeFirst();
        if (y.size() != 4 || !y.toInt())
            continue;
        years.insert(y.toInt());
        for (auto it = holidays.begin(); it != holidays.end();)
            if (it.key().year() == y.toInt())
                it = holidays.erase(it);
            else
                ++it;
        for (S s : a) {
            D d = D::fromString(y + s.left(4), "yyyyMMdd"),
              e = D::fromString(y + s.mid(5, 4), "yyyyMMdd");
            if (!d.isValid())
                continue;
            if (s.size() == 4)
                holidays[d] = "班";
            else
                for (; d <= e; d = d.addDays(1))
                    holidays[d] = s.mid(9);
        }
    }
}
bool work(D d) {
    return holidays.contains(d) ? holidays.value(d) == "班" : d.dayOfWeek() < 6;
}
S lunar(D d, bool full = false) {
    static UErrorCode err = U_ZERO_ERROR;
    static UCalendar *cal = ucal_open(nullptr, 0, "zh_CN@calendar=chinese", UCAL_DEFAULT, &err);
    if (U_FAILURE(err))
        return {};
    ucal_setMillis(cal, DT(d, QTime(12, 0)).toMSecsSinceEpoch(), &err);
    int m = ucal_get(cal, UCAL_MONTH, &err), n = ucal_get(cal, UCAL_DATE, &err);
    if (m < 0 || m > 11 || n < 1 || n > 30)
        return {};
    S digits = "一二三四五六七八九十";
    S month = (ucal_get(cal, UCAL_IS_LEAP_MONTH, &err) ? S("闰") : S()) +
              S("正二三四五六七八九十冬腊").mid(m, 1) + "月";
    S name = n == 20   ? "二十"
             : n == 30 ? "三十"
                       : S("初十廿").mid((n - 1) / 10, 1) + digits.mid((n - 1) % 10, 1);
    return full ? month + name : n == 1 ? month : name;
}
QStringList repeats = {"不重复", "每天", "每周", "每月", "每年", "工作日", "自定义间隔（天）"};
QStringList levels = {"低", "中", "高"}, modes = {"普通", "重要", "静默"};
J parse(S s, D d) {
    J t{{"priority", 1}};
    auto take = [&](S pattern) {
        auto m = QRegularExpression(pattern).match(s);
        if (m.hasMatch())
            s.remove(m.capturedStart(), m.capturedLength());
        return m.captured(1);
    };
    S tag = take("#([^\\s!]+)");
    if (!tag.isEmpty())
        t["tag"] = tag;
    S p = take("!(高|中|低)");
    if (!p.isEmpty())
        t["priority"] = levels.indexOf(p);
    S r = take("(每个工作日|每工作日|每天|每周|每月|每年)");
    if (!r.isEmpty())
        t["repeat"] = r.contains("工作") ? 5 : repeats.indexOf(r);
    S when = take("(今天|明天|后天|(?:下周|周|星期)[一二三四五六日天])");
    D now = D::currentDate();
    if (!when.isEmpty()) {
        int i = QStringList{"今天", "明天", "后天"}.indexOf(when);
        if (i >= 0)
            d = now.addDays(i);
        else {
            int offset = qMin(6, S("一二三四五六日天").indexOf(when.right(1))) + 1 - now.dayOfWeek();
            d = now.addDays(offset + (when.startsWith("下") || offset < 0 ? 7 : 0));
        }
    }
    auto m =
        QRegularExpression(
            R"((上午|下午|晚上|中午|早上)?\s*(?<!\d)([01]?\d|2[0-3])(?:[:：]([0-5]\d)|点(半|[0-5]?\d分?)?))")
            .match(s);
    if (m.hasMatch()) {
        int h = m.captured(2).toInt();
        if (h < 12 && QStringList{"下午", "晚上", "中午"}.contains(m.captured(1)))
            h += 12;
        t["time"] =
            QTime(h, m.captured(4) == "半" ? 30 : S(m.captured(3) + m.captured(4)).remove("分").toInt())
                .toString("HH:mm");
        s.remove(m.capturedStart(), m.capturedLength());
    }
    t["title"] = s.simplified();
    t["date"] = iso(d);
    t["mode"] = int(t["priority"].toInt() == 2);
    return t;
}
D nextDay(J t, D prev) {
    D anchor = day(t);
    switch (t["repeat"].toInt()) {
    case 1:
        return prev.addDays(1);
    case 2:
        return prev.addDays(7);
    case 3:
        return anchor.addMonths((prev.year() - anchor.year()) * 12 + prev.month() - anchor.month() + 1);
    case 4:
        return anchor.addYears(prev.year() - anchor.year() + 1);
    case 5:
        do
            prev = prev.addDays(1);
        while (prev.isValid() && !work(prev));
        return prev;
    default:
        return prev.addDays(qMax(1, t["interval"].toInt()));
    }
}
void resetDone(J &t, bool done) {
    t["done"] = done;
    t["completed"] = done ? iso() : S();
    A sub = t["sub"].toArray();
    for (int i = 0; i < sub.size(); i++) {
        auto v = sub[i].toObject();
        v["done"] = done;
        sub[i] = v;
    }
    t["sub"] = sub;
}
struct Store {
    QSqlDatabase db;
    QSqlQuery sql(S query, QVariantList args = {}) {
        QSqlQuery q(db);
        if (!q.prepare(query))
            throw q.lastError().text();
        for (auto a : args)
            q.addBindValue(a);
        if (!q.exec())
            throw q.lastError().text();
        return q;
    }
    void open() {
        QDir().mkpath(dir + "/backups");
        db = QSqlDatabase::addDatabase("QSQLITE");
        db.setDatabaseName(dir + "/daynote.db");
        if (!db.open())
            throw db.lastError().text();
        sql("PRAGMA cache_size=-1024");
        sql("CREATE TABLE IF NOT EXISTS tasks(id TEXT PRIMARY KEY,d TEXT,s TEXT,data TEXT)");
        sql("CREATE INDEX IF NOT EXISTS byday ON tasks(d)");
        sql("CREATE INDEX IF NOT EXISTS series ON tasks(s)");
        sql("CREATE INDEX IF NOT EXISTS pins ON tasks(json_extract(data,'$.pin'))");
        sql("CREATE INDEX IF NOT EXISTS active ON tasks(d) WHERE json_extract(data,'$.deleted') IS NULL "
            "AND NOT coalesce(json_extract(data,'$.done'),0)");
        sql("CREATE TABLE IF NOT EXISTS memos(id INTEGER PRIMARY KEY,title TEXT,body TEXT)");
        if (hasTable("main", "memo"))
            atomic([&] {
                importLegacyMemo("main");
                sql("DROP TABLE main.memo");
            });
        sql("CREATE TABLE IF NOT EXISTS rules(id TEXT PRIMARY KEY,data TEXT)");
    }
    bool hasTable(S schema, S name) {
        return sql("SELECT 1 FROM " + schema + ".sqlite_master WHERE type='table' AND name=?", {name}).next();
    }
    void importLegacyMemo(S schema) {
        auto q = sql("SELECT body FROM " + schema + ".memo WHERE id=1");
        if (q.next() && !q.value(0).toString().trimmed().isEmpty())
            saveMemo(0, "", q.value(0).toString());
    }
    void saveMemo(qint64 id, S title, S body) {
        if (id)
            sql("UPDATE memos SET title=?,body=? WHERE id=?", {title, body, id});
        else
            sql("INSERT INTO memos(title,body) VALUES(?,?)", {title, body});
    }
    QList<J> rows(S filter = "1", QVariantList args = {}, bool rules = false) {
        QList<J> out;
        auto q = sql("SELECT data FROM " + S(rules ? "rules" : "tasks") + " WHERE " + filter +
                         (rules ? "" : " ORDER BY d, rowid"),
                     args);
        while (q.next())
            out << QJsonDocument::fromJson(q.value(0).toByteArray()).object();
        return out;
    }
    J get(S id) { return rows("id=?", {id}).value(0); }
    void put(J t, bool rule = false) {
        if (str(t, "id").isEmpty())
            t["id"] = uid();
        S data = QString::fromUtf8(QJsonDocument(t).toJson(QJsonDocument::Compact));
        if (rule)
            sql("INSERT OR REPLACE INTO rules VALUES(?,?)", {str(t, "id"), data});
        else
            sql("INSERT INTO tasks VALUES(?,?,?,?) ON CONFLICT(id) DO UPDATE SET "
                "d=excluded.d,s=excluded.s,data=excluded.data",
                {str(t, "id"), str(t, "date"), str(t, "series"), data});
    }
    void atomic(std::function<void()> fn) {
        sql("BEGIN IMMEDIATE");
        try {
            fn();
            sql("COMMIT");
        } catch (...) {
            db.rollback();
            throw;
        }
    }
    void expand(D end) {
        for (J r : rows("1", {}, true)) {
            D d = date(str(r, "next")), until = date(str(r, "until"));
            if (!d.isValid() || d > end)
                continue;
            while (d.isValid() && d <= end && (!until.isValid() || d <= until)) {
                if ((r["repeat"].toInt() != 5 || work(d)) && !r["skip"].toObject().contains(iso(d))) {
                    J t = r;
                    t.remove("next");
                    t.remove("skip");
                    t["series"] = r["id"];
                    t["id"] = uid();
                    t["date"] = iso(d);
                    t["original"] = iso(d);
                    put(t);
                }
                d = nextDay(r, d);
            }
            r["next"] = until.isValid() && d > until ? S() : iso(d);
            put(r, true);
        }
    }
    void save(J t, int scope = 0, bool remove = false) {
        S series = str(t, "series");
        J skip;
        D horizon = qMax(day(t), D::currentDate().addDays(42));
        if (!series.isEmpty() && scope) {
            J rule = rows("id=?", {series}, true).value(0);
            D start = date(str(t, "original"));
            if (!remove && day(rule).isValid() && day(t) == start && rule["repeat"] == t["repeat"] &&
                rule["interval"] == t["interval"] && str(rule, "until") == str(t, "until") &&
                scope == 2) {
                // Keep instance identity, exceptions, and completion history for metadata edits.
                for (J old : rows("s=?", {series})) {
                    for (S key : {"title", "tag", "note", "priority", "time", "advance", "mode"}) {
                        if (key == "time" && old[key] != t[key])
                            old.remove("fired");
                        old[key] = t.value(key);
                    }
                    if (!old["done"].toBool())
                        old["sub"] = t.value("sub");
                    put(old);
                }
                for (S key : {"title", "tag", "note", "priority", "time", "advance", "mode", "sub"})
                    rule[key] = t.value(key);
                resetDone(rule, false);
                put(rule, true);
                return;
            }
            if (scope == 2 || day(rule) >= start)
                sql("DELETE FROM rules WHERE id=?", {series});
            else {
                rule["until"] = iso(start.addDays(-1));
                put(rule, true);
            }
            if (!remove && scope == 2 && day(rule).isValid())
                t["date"] = iso(day(rule).addDays(start.daysTo(day(t))));
            for (J old : rows("s=?", {series})) {
                if (scope == 1 && date(str(old, "original")) < start)
                    continue;
                horizon = qMax(horizon, day(old));
                if (!remove && (old["done"].toBool() || old.contains("deleted"))) {
                    skip[str(old, "original")] = true;
                    old.remove("series");
                    old["repeat"] = 0;
                    old.remove("original");
                    put(old);
                    continue;
                }
                if (remove) {
                    old["deleted"] = iso();
                    old.remove("series");
                    old["repeat"] = 0;
                    put(old);
                } else
                    sql("DELETE FROM tasks WHERE id=?", {str(old, "id")});
            }
            if (remove)
                return;
            t.remove("series");
            t.remove("original");
            t.remove("id");
            resetDone(t, false);
        }
        if (remove)
            t["deleted"] = iso();
        if (!remove && str(t, "series").isEmpty() && t["repeat"].toInt() > 0) {
            if (!str(t, "id").isEmpty())
                sql("DELETE FROM tasks WHERE id=?", {str(t, "id")});
            t["id"] = uid();
            t["next"] = t["date"];
            t.remove("pin");
            t.remove("fired");
            t.remove("snooze");
            t["skip"] = skip;
            resetDone(t, false);
            put(t, true);
            expand(horizon);
        } else
            put(t);
    }
    void backup(S path) { sql("VACUUM INTO ?", {path}); }
    void daily() {
        S path = dir + "/backups/" + iso() + ".db";
        if (!QFile::exists(path))
            backup(path);
        S cutoff = iso(D::currentDate().addDays(-30));
        QDir folder(dir + "/backups");
        for (S f : folder.entryList({"*-*-*.db"}, QDir::Files))
            if (date(f.left(10)).isValid() && f.size() == 13 && f.left(10) <= cutoff)
                folder.remove(f);
        sql("DELETE FROM tasks WHERE json_extract(data,'$.deleted')<=?", {cutoff});
    }
    void restore(S path) {
        sql("ATTACH DATABASE ? AS saved", {path});
        try {
            auto q = sql("PRAGMA saved.integrity_check");
            if (!q.next() || q.value(0) != "ok")
                throw S("备份损坏");
            q.finish();
            backup(dir + "/before-" + uid() + ".db");
            atomic([&] {
                for (S table : {"tasks", "rules"}) {
                    sql("DELETE FROM main." + table);
                    sql("INSERT INTO main." + table + " SELECT * FROM saved." + table);
                    auto bad = sql(
                        "SELECT 1 FROM main." + table +
                        " WHERE NOT json_valid(data) OR json_extract(data,'$.title') IS NULL LIMIT 1");
                    if (bad.next())
                        throw S("无效数据");
                }
                // Backups made before the memo feature contain only tasks and rules.
                if (hasTable("saved", "memos")) {
                    sql("DELETE FROM main.memos");
                    sql("INSERT INTO main.memos SELECT id,title,body FROM saved.memos");
                } else if (hasTable("saved", "memo")) {
                    sql("DELETE FROM main.memos");
                    importLegacyMemo("saved");
                }
            });
        } catch (...) {
            sql("DETACH saved");
            throw;
        }
        sql("DETACH saved");
    }
} store;
