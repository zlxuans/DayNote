#pragma once
#include <QLocalServer>
#include <QLocalSocket>
#include <malloc.h>
D activeDate;
void bindKeys() {
    auto bad = keys.bind(opt("keys", defaults).toStringList(), [](int i) {
        if (!i)
            edit();
        else if (i == 1)
            openMain();
        else
            toggleNotes();
    });
    if (!bad.isEmpty())
        popup("以下快捷键已占用或不支持，请在设置中修改：" + bad.join("、"));
}
void notifySystem(S summary, S text) {
    auto m =
        QDBusMessage::createMethodCall("org.freedesktop.Notifications", "/org/freedesktop/Notifications",
                                       "org.freedesktop.Notifications", "Notify");
    m << S("日笺") << uint(0) << S("daynote") << summary << text.toHtmlEscaped() << QStringList()
      << QVariantMap() << int(8000);
    QDBusConnection::sessionBus().send(m);
}
void schedule() {
    if (testing)
        return;
    DT now = DT::currentDateTime(), next = today().addDays(1).startOfDay();
    QStringList normal, important, ids;
    for (J t : store.rows("d<=? AND json_extract(data,'$.time')<>'' AND json_extract(data,'$.deleted') "
                          "IS NULL AND NOT coalesce(json_extract(data,'$.done'),0) AND NOT "
                          "coalesce(json_extract(data,'$.fired'),0)",
                          {iso(today().addDays(1))})) {
        DT due =
            DT(day(t), QTime::fromString(str(t, "time"), "HH:mm")).addSecs(-60 * t["advance"].toInt());
        if (t.contains("snooze"))
            due = DT::fromSecsSinceEpoch(t["snooze"].toVariant().toLongLong());
        if (!due.isValid())
            continue;
        if (due > now) {
            next = qMin(next, due);
            continue;
        }
        t["fired"] = true;
        store.put(t);
        S item = str(t, "time") + "  " + str(t, "title");
        if (t["mode"].toInt() == 1) {
            important << item;
            ids << str(t, "id");
        } else if (!t["mode"].toInt())
            normal << item;
    }
    alarmClock.arm(next);
    if (normal.size())
        notifySystem("日笺 · 待办提醒",
                     normal.mid(0, 8).join("\n") +
                         (normal.size() > 8 ? S("\n共 %1 项").arg(normal.size()) : S()));
    if (important.size()) {
        auto m = new QMessageBox(QMessageBox::Information, "日笺 · 重要提醒", important.join("\n"),
                                 QMessageBox::Ok);
        m->setTextFormat(Qt::PlainText);
        m->setWindowFlag(Qt::WindowStaysOnTopHint);
        m->setAttribute(Qt::WA_DeleteOnClose);
        auto snooze = m->addButton("10 分钟后提醒", QMessageBox::ActionRole);
        QObject::connect(m, &QMessageBox::buttonClicked, [=](QAbstractButton *b) {
            if (b == snooze) {
                for (S id : ids) {
                    auto t = store.get(id);
                    if (t.isEmpty())
                        continue;
                    t["snooze"] = double(DT::currentSecsSinceEpoch() + 600);
                    t.remove("fired");
                    store.put(t);
                }
                changed();
            }
        });
        m->show();
    }
}
int lastCount = -1;
void refresh() {
    if (activeDate != today()) {
        if (selected == activeDate || view == "今天")
            selected = today();
        if (view == "明天")
            selected = today().addDays(1);
        activeDate = today();
        store.daily();
        if (!testing && Cloud::enabled("auto"))
            QTimer::singleShot(8000, qApp, Cloud::daily);
    }
    store.atomic([] { store.expand(qMax(today().addDays(42), selected.addDays(42))); });
    schedule();
    QSet<S> required = {""};
    for (auto t : store.rows("json_extract(data,'$.pin')=1 AND json_extract(data,'$.deleted') IS NULL"))
        required.insert(str(t, "id"));
    for (S id : notes.keys())
        if (!required.contains(id)) {
            auto n = notes.take(id);
            n->hide();
            n->deleteLater();
        }
    for (S id : required) {
        if (!notes.contains(id)) {
            auto n = new Note(id);
            notes[id] = n;
            n->place();
        }
        auto n = notes[id];
        if (hidden)
            n->hide();
        else {
            n->renderList();
            if (!n->isVisible())
                n->reveal();
        }
    }
    if (tray) {
        auto q = store.sql("SELECT count(*) FROM tasks WHERE d<=? AND json_extract(data,'$.deleted') IS "
                           "NULL AND NOT coalesce(json_extract(data,'$.done'),0)",
                           {iso()});
        q.next();
        int count = q.value(0).toInt();
        if (count != lastCount) {
            lastCount = count;
            S text = S("今天还有 %1 项待办（含逾期）").arg(count);
            tray->setToolTip(text);
            tray->contextMenu()->actions().first()->setText(text);
            QPixmap pix(64, 64);
            pix.fill(Qt::transparent);
            QPainter p(&pix);
            p.setRenderHint(QPainter::Antialiasing);
            p.setBrush(accent);
            p.setPen(Qt::NoPen);
            p.drawRoundedRect(1, 6, 62, 56, 11, 11);
            p.setPen(Qt::white);
            QFont f = p.font();
            f.setBold(true);
            f.setPixelSize(count < 100 ? 40 : 26);
            p.setFont(f);
            p.drawText(QRect(0, 6, 64, 56), Qt::AlignCenter, count > 99 ? "99+" : S::number(count));
            p.end();
            tray->setIcon(QIcon(pix));
        }
    }
    drawMain();
}
void initTray() {
    tray = new QSystemTrayIcon(qApp);
    auto m = new QMenu;
    act(m, "日笺", openMain)->setEnabled(false);
    m->addSeparator();
    act(m, "＋  快速添加", [] { edit(); });
    act(m, "打开日历", openMain);
    act(m, "显示 / 隐藏便签", toggleNotes);
    act(m, "切换今日便签置顶", [] { notes[""]->toggle("top"); });
    act(m, "找回全部便签", recover);
    m->addSeparator();
    act(m, "设置", settings);
    act(m, "退出", [] { qApp->quit(); });
    tray->setContextMenu(m);
    QObject::connect(tray, &QSystemTrayIcon::activated, [](auto reason) {
        if (reason == QSystemTrayIcon::Trigger)
            openMain();
    });
}
struct Application : QApplication {
    using QApplication::QApplication;
    bool notify(QObject *o, QEvent *e) override {
        try {
            return QApplication::notify(o, e);
        } catch (S msg) {
            qWarning() << msg;
            popup(msg);
            return false;
        }
    }
};
void monitors() {
    for (auto n : notes)
        n->place();
}
int tests();
int main(int argc, char **argv) {
    umask(0077);
    testing = argc > 1 && S(argv[1]) == "--test";
    // Pure raster widgets need neither the GPU driver nor the GTK platform theme.
    qputenv("QT_XCB_GL_INTEGRATION", "none");
    auto desktopName = qgetenv("XDG_CURRENT_DESKTOP");
    auto themeName = qgetenv("QT_QPA_PLATFORMTHEME");
    qputenv("XDG_CURRENT_DESKTOP", "DayNote");
    qunsetenv("QT_QPA_PLATFORMTHEME");
    Application app(argc, argv);
    qputenv("XDG_CURRENT_DESKTOP", desktopName);
    if (!themeName.isNull())
        qputenv("QT_QPA_PLATFORMTHEME", themeName);
    app.setStyle("Fusion");
    if (!testing) {
        desktopPrefs = g_settings_new("org.gnome.desktop.interface");
        g_signal_connect(desktopPrefs, "changed::color-scheme",
                         G_CALLBACK(+[](GSettings *, gchar *, gpointer) {
                             if (!opt("theme").toInt()) {
                                 style();
                                 changed();
                             }
                         }),
                         nullptr);
    }
    app.setApplicationName("daynote");
    app.setApplicationDisplayName("日笺");
    app.setDesktopFileName("daynote");
    app.setWindowIcon(QIcon(":/daynote.svg"));
    app.setQuitOnLastWindowClosed(false);
    QTranslator translator;
    translator.load("qt_zh_CN", QLibraryInfo::location(QLibraryInfo::TranslationsPath));
    app.installTranslator(&translator);
    std::unique_ptr<QTemporaryDir> tmp;
    if (testing)
        tmp.reset(new QTemporaryDir);
    dir = testing ? tmp->path() : QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    QSettings prefs(dir + "/settings.ini", QSettings::IniFormat);
    cfg = &prefs;
    QLocalServer server;
    try {
        if (!testing) {
            S name = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + "/daynote.sock";
            QLocalSocket socket;
            socket.connectToServer(name);
            if (socket.waitForConnected(300)) {
                socket.write(app.arguments().contains("--quit")         ? "quit"
                             : app.arguments().contains("--background") ? "bg"
                                                                        : "show");
                socket.waitForBytesWritten();
                return 0;
            }
            if (app.arguments().contains("--quit"))
                return 0;
            QLocalServer::removeServer(name);
            if (!server.listen(name))
                throw server.errorString();
            QObject::connect(&server, &QLocalServer::newConnection, [&] {
                auto c = server.nextPendingConnection();
                QObject::connect(c, &QLocalSocket::readyRead, c, [c] {
                    auto request = c->readAll();
                    if (request == "show")
                        openMain();
                    if (request == "quit")
                        qApp->quit();
                    c->deleteLater();
                });
            });
            xd = XOpenDisplay(nullptr);
        }
        selected = today();
        loadDays(":/days.txt");
        loadDays(dir + "/days.txt");
        store.open();
        style();
        if (testing)
            return tests();
        alarmClock.init(refresh);
        refresh();
        auto watcher =
            new QDBusServiceWatcher("org.kde.StatusNotifierWatcher", QDBusConnection::sessionBus(),
                                    QDBusServiceWatcher::WatchForRegistration, &app);
        // Qt caches the first tray capability lookup. Delay it until GNOME is ready.
        auto attachTray = [] {
            if (tray)
                return;
            QDBusInterface host("org.kde.StatusNotifierWatcher", "/StatusNotifierWatcher",
                                "org.kde.StatusNotifierWatcher", QDBusConnection::sessionBus());
            if (!host.property("IsStatusNotifierHostRegistered").toBool())
                return;
            initTray();
            lastCount = -1;
            refresh();
            tray->show();
        };
        QObject::connect(watcher, &QDBusServiceWatcher::serviceRegistered, [attachTray] {
            for (int ms : {200, 1000, 3000})
                QTimer::singleShot(ms, qApp, attachTray);
        });
        if (QDBusConnection::sessionBus().interface() &&
            QDBusConnection::sessionBus().interface()->isServiceRegistered(
                "org.kde.StatusNotifierWatcher"))
            attachTray();
        bindKeys();
        if (!cfg->contains("autostartInitialized")) {
            autostart(true);
            set("autostartInitialized", true);
            cfg->sync();
        }
        auto watch = [](QScreen *s) {
            QObject::connect(s, &QScreen::availableGeometryChanged, monitors);
        };
        for (auto s : app.screens())
            watch(s);
        QObject::connect(&app, &QGuiApplication::screenAdded, [watch](QScreen *s) {
            watch(s);
            monitors();
        });
        QObject::connect(&app, &QGuiApplication::screenRemoved, monitors);
        if (!app.arguments().contains("--background"))
            openMain();
        QTimer::singleShot(1100, qApp, [] { malloc_trim(0); });
        QObject::connect(&app, &QCoreApplication::aboutToQuit, [] {
            if (mainWin)
                set("mainGeometry", mainWin->saveGeometry());
            cfg->sync();
        });
        return app.exec();
    } catch (S e) {
        qCritical() << e;
        if (!testing)
            popup(e);
        return 1;
    }
}
