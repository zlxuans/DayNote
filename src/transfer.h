#pragma once
S escapeICS(S s) {
    return s.replace("\\", "\\\\").replace("\n", "\\n").replace(",", "\\,").replace(";", "\\;");
}
S unescapeICS(S s) {
    S out;
    for (int i = 0; i < s.size(); i++) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            ++i;
            out += s[i] == 'n' ? QChar('\n') : s[i];
        } else
            out += s[i];
    }
    return out;
}
void exportFile(S file) {
    QSaveFile f(file);
    if (!f.open(QFile::WriteOnly))
        throw f.errorString();
    QByteArray data;
    A json;
    bool csv = file.endsWith(".csv", Qt::CaseInsensitive),
         ics = file.endsWith(".ics", Qt::CaseInsensitive);
    if (csv)
        data = "\xef\xbb\xbf日期,时间,标题,备注,标签,优先级,完成\r\n";
    if (ics)
        data = "BEGIN:VCALENDAR\r\nVERSION:2.0\r\nPRODID:-//DayNote//CN//ZH\r\n";
    for (J t : store.rows("json_extract(data,'$.deleted') IS NULL")) {
        json.append(t);
        if (csv) {
            QStringList cells = {str(t, "date"),
                                 str(t, "time"),
                                 str(t, "title"),
                                 str(t, "note"),
                                 str(t, "tag"),
                                 levels.value(t["priority"].toInt()),
                                 t["done"].toBool() ? "是" : "否"};
            for (S &s : cells) {
                if (!s.isEmpty() && S("=+-@").contains(s[0]))
                    s.prepend("'");
                s = "\"" + s.replace("\"", "\"\"") + "\"";
            }
            data += (cells.join(",") + "\r\n").toUtf8();
        }
        if (ics) {
            S time = str(t, "time").remove(':');
            S dt = (time.isEmpty() ? S(";VALUE=DATE:") : S(":")) + day(t).toString("yyyyMMdd") +
                   (time.isEmpty() ? S() : "T" + time + "00");
            data += ("BEGIN:VEVENT\r\nUID:" + str(t, "id") +
                     "@daynote\r\nDTSTAMP:" + DT::currentDateTimeUtc().toString("yyyyMMdd'T'HHmmss'Z'") +
                     "\r\nDTSTART" + dt + "\r\nSUMMARY:" + escapeICS(str(t, "title")) +
                     "\r\nDESCRIPTION:" + escapeICS(str(t, "note")) + "\r\nEND:VEVENT\r\n")
                        .toUtf8();
        }
    }
    if (ics)
        data += "END:VCALENDAR\r\n";
    else if (!csv)
        data = QJsonDocument(json).toJson();
    if (f.write(data) != data.size() || !f.commit())
        throw f.errorString();
}
QList<J> importICS(S file) {
    QFile f(file);
    if (!f.open(QFile::ReadOnly))
        throw f.errorString();
    S s = QString::fromUtf8(f.readAll()).replace("\r", "").remove(QRegularExpression("\n[ \\t]"));
    QList<J> list;
    J t;
    for (S line : s.split('\n')) {
        int k = line.indexOf(':');
        S prop = line.left(k), key = prop.section(';', 0, 0), v = line.mid(k + 1);
        if (key == "BEGIN") {
            if (v == "VEVENT" || v == "VTODO")
                t = J{{"priority", 1}};
            continue;
        }
        if (key == "SUMMARY")
            t["title"] = unescapeICS(v);
        if (key == "DESCRIPTION")
            t["note"] = unescapeICS(v);
        if (key == "UID")
            t["external"] = v;
        if (key == "DTSTART" || (key == "DUE" && !t.contains("date"))) {
            D d = D::fromString(v.left(8), "yyyyMMdd");
            if (v.contains("T")) {
                DT dt(d, QTime::fromString(v.mid(9, 4), "HHmm"));
                if (v.endsWith("Z"))
                    dt.setTimeSpec(Qt::UTC);
                else if (prop.contains("TZID=")) {
                    QTimeZone zone(prop.section("TZID=", 1).section(';', 0, 0).toUtf8());
                    if (zone.isValid())
                        dt.setTimeZone(zone);
                }
                d = dt.toLocalTime().date();
                t["time"] = dt.toLocalTime().time().toString("HH:mm");
            }
            t["date"] = iso(d);
        }
        if (key == "END" && (v == "VEVENT" || v == "VTODO") && day(t).isValid() &&
            !str(t, "title").isEmpty())
            list << t;
    }
    return list;
}
