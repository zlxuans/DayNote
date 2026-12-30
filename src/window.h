#pragma once
#include <malloc.h>
QStringList defaults = {"Ctrl+Alt+N", "Ctrl+Alt+C", "Ctrl+Alt+H"};
S autopath() {
    return QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) +
           "/autostart/daynote.desktop";
}
void autostart(bool active) {
    S path = autopath();
    if (!active) {
        QFile::remove(path);
        return;
    }
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QFile::WriteOnly))
        throw f.errorString();
    f.write(("[Desktop Entry]\nType=Application\nName=日笺 DayNote\nExec=\"" +
             QCoreApplication::applicationFilePath() +
             "\" --background\nIcon=daynote\nX-GNOME-Autostart-enabled=true\n")
                .toUtf8());
    if (!f.commit())
        throw f.errorString();
}
void settings() {
    QDialog dlg(mainWin);
    dlg.setWindowTitle("日笺设置");
    dlg.setMinimumWidth(490);
    QVBoxLayout box(&dlg);
    box.setContentsMargins(22, 20, 22, 20);
    box.addWidget(label("外观与启动", "big"));
    QComboBox theme;
    theme.addItems(themes);
    theme.setCurrentIndex(opt("theme").toInt());
    box.addWidget(&theme);
    QCheckBox moon("显示农历"), holiday("显示节假日和补班"), autoStart("登录时自动启动");
    moon.setChecked(opt("lunar", true).toBool());
    holiday.setChecked(opt("holiday", true).toBool());
    autoStart.setChecked(QFile::exists(autopath()));
    auto row = line(&box);
    for (auto c : {&moon, &holiday, &autoStart})
        row->addWidget(c);
    box.addSpacing(10);
    box.addWidget(label("全局快捷键", "big"));
    QStringList binds = opt("keys", defaults).toStringList();
    QList<QKeySequenceEdit *> editors;
    for (S s : {"快速添加", "打开日历", "显示或隐藏便签"}) {
        auto r = line(&box);
        r->addWidget(label(s));
        r->addStretch();
        auto ed = new QKeySequenceEdit(QKeySequence(binds.value(editors.size())));
        editors << ed;
        r->addWidget(ed);
        r->addWidget(btn("清除", [ed] { ed->clear(); }));
    }
    box.addSpacing(10);
    box.addWidget(label("数据与备份", "big"));
    auto files = line(&box);
    files->addWidget(btn("云端备份", [&] { Cloud::settings(&dlg); }));
    files->addWidget(btn("立即备份", [&] {
        S f = QFileDialog::getSaveFileName(&dlg, "备份到新文件", "DayNote-" + iso() + ".db",
                                           "数据库 (*.db)");
        if (!f.isEmpty()) {
            if (QFile::exists(f)) {
                popup("请使用新文件名");
                return;
            }
            store.backup(f);
            popup("备份已保存");
        }
    }));
    files->addWidget(btn("恢复备份", [&] {
        S f = QFileDialog::getOpenFileName(&dlg, "恢复备份", dir + "/backups", "数据库 (*.db)");
        if (!f.isEmpty() &&
            QMessageBox::question(&dlg, "恢复备份",
                                  "替换全部任务、重复规则和备忘录？不含备忘录功能的旧备份会保留当前备忘录。恢复前会自动保留一份副本。") ==
                QMessageBox::Yes) {
            store.restore(f);
            notes[""]->reloadMemo();
            undoTask = {};
            changed();
            popup("已恢复");
        }
    }));
    files->addWidget(btn("数据目录", [] { QDesktopServices::openUrl(QUrl::fromLocalFile(dir)); }));
    auto transfer = line(&box);
    for (S suffix : {"json", "csv", "ics"})
        transfer->addWidget(btn("导出 " + suffix.toUpper(), [&, suffix] {
            S f = QFileDialog::getSaveFileName(&dlg, "导出任务", "DayNote-" + iso() + "." + suffix,
                                               "*." + suffix);
            if (!f.isEmpty()) {
                if (!f.endsWith("." + suffix))
                    f += "." + suffix;
                exportFile(f);
            }
        }));
    transfer->addWidget(btn("导入 ICS", [&] {
        S f = QFileDialog::getOpenFileName(&dlg, "导入日历", {}, "日历 (*.ics)");
        if (f.isEmpty())
            return;
        auto items = importICS(f);
        if (QMessageBox::question(
                &dlg, "导入日历",
                S("找到 %1 项。仅导入单次日期、时间、标题、备注，忽略重复规则。是否继续？")
                    .arg(items.size())) == QMessageBox::Yes) {
            store.atomic([&] {
                for (auto t : items)
                    if (str(t, "external").isEmpty() ||
                        store.rows("json_extract(data,'$.external')=?", {str(t, "external")}).isEmpty())
                        store.put(t);
            });
            changed();
        }
    }));
    box.addWidget(label("自动备份与回收站保留 30 天。导出仅含已生成的任务。", "muted"));
    box.addSpacing(10);
    auto end = line(&box);
    end->addWidget(btn("找回全部便签", recover));
    end->addStretch();
    end->addWidget(btn("取消", [&] { dlg.reject(); }));
    end->addWidget(btn("保存", [&] { dlg.accept(); }, "primary"));
    if (!dlg.exec())
        return;
    QStringList seq;
    for (auto ed : editors)
        seq << ed->keySequence().toString().section(',', 0, 0);
    set("keys", seq);
    set("theme", theme.currentIndex());
    set("holiday", holiday.isChecked());
    set("lunar", moon.isChecked());
    if (!testing) {
        autostart(autoStart.isChecked());
        bindKeys();
    }
    style();
    changed();
}
struct Chart : QWidget {
    QMap<D, int> values;
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        int max = 1;
        for (int i = 0; i < 30; i++)
            max = qMax(max, values.value(today().addDays(-i)));
        for (int i = 0; i < 30; i++) {
            int n = values.value(today().addDays(i - 29)), h = (height() - 32) * n / max,
                x = width() * i / 30;
            p.setBrush(accent);
            p.setPen(Qt::NoPen);
            p.drawRoundedRect(x + 2, height() - h - 4, width() / 30 - 5, h + 2, 3, 3);
            if (n) {
                p.setPen(dark ? Qt::white : Qt::black);
                p.drawText(QRect(x, height() - h - 26, width() / 30, 20), Qt::AlignCenter, S::number(n));
            }
        }
    }
};
void stats(QVBoxLayout *box) {
    QMap<S, int> tags;
    int week = 0, month = 0, streak = 0, done = 0, total = 0;
    auto chart = new Chart;
    for (J t : store.rows("json_extract(data,'$.deleted') IS NULL")) {
        if (day(t) == today()) {
            total++;
            done += t["done"].toBool();
        }
        if (!t["done"].toBool())
            continue;
        D d = date(str(t, "completed"));
        chart->values[d]++;
        week += d >= today().addDays(1 - today().dayOfWeek()) && d <= today();
        month += d >= D(today().year(), today().month(), 1) && d <= today();
        tags[str(t, "tag").isEmpty() ? "未分类" : str(t, "tag")]++;
    }
    D d = today();
    if (!chart->values.value(d))
        d = d.addDays(-1);
    while (chart->values.value(d)) {
        ++streak;
        d = d.addDays(-1);
    }
    box->addWidget(label("完成统计", "big"));
    progress(box, done, total);
    box->addWidget(label(
        S("本周  %1 项          本月  %2 项          连续完成  %3 天").arg(week).arg(month).arg(streak),
        "big"));
    box->addWidget(label("最近 30 天  ·  每日完成数", "muted"));
    box->addWidget(chart, 1);
    box->addWidget(label("按标签统计  ·  已完成", "muted"));
    auto list = new QListWidget;
    for (S tag : tags.keys())
        list->addItem(tag + "     " + S::number(tags[tag]));
    box->addWidget(list);
    box->addWidget(btn("查看历史完成记录", [] { choose(today(), "已完成"); }));
}
QIcon navGlyph(S name, bool active) {
    QPixmap icon(40, 40);
    icon.fill(Qt::transparent);
    QPainter p(&icon);
    p.scale(2, 2);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(active ? accent : QColor(dark ? "#becbc9" : "#648080"), 1.5, Qt::SolidLine,
                  Qt::RoundCap, Qt::RoundJoin));
    if (name == "今天") {
        p.drawEllipse(2, 2, 16, 16);
        p.setBrush(accent);
        p.setPen(Qt::NoPen);
        p.drawEllipse(7, 7, 6, 6);
    } else if (name == "明天") {
        p.drawEllipse(2, 2, 16, 16);
        p.drawLine(10, 5, 10, 10);
        p.drawLine(10, 10, 14, 12);
    } else if (name == "已完成") {
        p.drawEllipse(2, 2, 16, 16);
        p.drawPolyline(QPolygon({{6, 10}, {9, 13}, {14, 7}}));
    } else if (name == "统计") {
        for (int i = 0; i < 3; i++)
            p.drawRoundedRect(2 + i * 6, 11 - i * 4, 3, 6 + i * 4, 1, 1);
    } else if (name == "重要")
        p.drawPolygon(QPolygon({{10, 2},
                                {13, 7},
                                {18, 8},
                                {14, 12},
                                {15, 18},
                                {10, 15},
                                {5, 18},
                                {6, 12},
                                {2, 8},
                                {7, 7}}));
    else if (name == "回收站") {
        p.drawLine(2, 5, 18, 5);
        p.drawLine(8, 2, 12, 2);
        p.drawRoundedRect(5, 5, 10, 13, 2, 2);
        p.drawLine(9, 9, 9, 14);
        p.drawLine(12, 9, 12, 14);
    } else if (name.startsWith("#")) {
        p.setBrush(QColor::fromHsv(qHash(name) % 360, 105, 197));
        p.setPen(Qt::NoPen);
        p.drawEllipse(5, 5, 10, 10);
    } else {
        p.drawRoundedRect(2, 4, 16, 14, 2, 2);
        p.drawLine(6, 2, 6, 6);
        p.drawLine(14, 2, 14, 6);
        p.drawLine(2, 8, 18, 8);
        if (name == "近七天")
            p.drawLine(6, 13, 14, 13);
        else {
            p.drawPoint(7, 13);
            p.drawPoint(13, 13);
        }
    }
    return QIcon(icon);
}
void drawMain() {
    if (!mainWin)
        return;
    auto base = new QWidget;
    base->setObjectName("base");
    auto all = new QVBoxLayout(base);
    all->setContentsMargins(16, 8, 16, 16);
    all->setSpacing(12);
    auto bar = line(all);
    bar->addWidget(btn("☰", [] {
        if (mainWin->width() < 1040) {
            QMenu menu;
            for (S name : {"今天", "明天", "近七天", "日历", "重要", "已完成", "统计", "回收站"})
                act(&menu, name,
                    [name] { choose(name == "明天" ? today().addDays(1) : today(), name); });
            menu.exec(QCursor::pos());
        } else {
            set("collapse", !opt("collapse").toBool());
            changed();
        }
    }));
    auto logo = new QLabel;
    logo->setPixmap(qApp->windowIcon().pixmap(32));
    bar->addWidget(logo);
    bar->addWidget(label("日笺", "brand"));
    bar->addWidget(label("  DayNote", "muted"));
    bar->addStretch();
    auto find = new QLineEdit(search);
    find->setPlaceholderText("搜索任务、备注或标签  ↵");
    find->setClearButtonEnabled(true);
    find->setFixedWidth(235);
    QObject::connect(find, &QLineEdit::returnPressed, [find] {
        search = find->text().trimmed();
        view = search.isEmpty() ? "日历" : "搜索";
        changed();
    });
    bar->addWidget(find);
    bar->addWidget(btn(hidden ? "显示便签" : "隐藏便签", toggleNotes));
    bar->addWidget(btn("设置", settings));
    auto content = line(all);
    content->setSpacing(12);
    auto panel = [&](S name, int stretch) {
        auto w = new QWidget;
        w->setObjectName(name);
        auto b = new QVBoxLayout(w);
        b->setContentsMargins(16, 18, 16, 16);
        b->setSpacing(10);
        content->addWidget(w, stretch);
        return b;
    };
    auto nav = panel("nav", 0);
    nav->parentWidget()->setFixedWidth(180);
    nav->parentWidget()->setVisible(mainWin->width() >= 1040 && !opt("collapse").toBool());
    auto add = [=] { edit({}, selected); };
    nav->addWidget(btn("＋   新建待办", add, "primary"));
    nav->addSpacing(6);
    auto navigate = [&](S name, D d) {
        auto b = btn("  " + name, [name, d] { choose(d, name); }, view == name ? "selected" : "navitem");
        b->setIcon(navGlyph(name, view == name));
        b->setIconSize(QSize(18, 18));
        return b;
    };
    for (S name : {"今天", "明天", "近七天", "日历", "重要", "已完成", "统计"})
        nav->addWidget(navigate(name, name == "明天"   ? today().addDays(1)
                                      : name == "日历" ? selected
                                                       : today()));
    nav->addSpacing(8);
    nav->addWidget(label("    我的标签", "muted"));
    auto scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    auto tagPanel = new QWidget;
    tagPanel->setStyleSheet("background:transparent");
    auto tags = new QVBoxLayout(tagPanel);
    tags->setContentsMargins(0, 0, 0, 0);
    auto q = store.sql("SELECT DISTINCT json_extract(data,'$.tag') FROM tasks WHERE "
                       "json_extract(data,'$.deleted') IS NULL ORDER BY 1");
    while (q.next())
        if (!q.value(0).toString().isEmpty())
            tags->addWidget(navigate("#" + q.value(0).toString(), today()));
    tags->addStretch();
    scroll->setWidget(tagPanel);
    nav->addWidget(scroll, 1);
    nav->addWidget(navigate("回收站", today()));
    bool calendar = QStringList{"今天", "明天", "日历"}.contains(view);
    if (calendar) {
        auto cal = panel("panel", 1);
        auto head = line(cal);
        head->addWidget(label(selected.toString("yyyy年  M月"), "big"));
        head->addStretch();
        head->addWidget(btn("‹", [] { choose(selected.addMonths(-1)); }));
        head->addWidget(btn("今天", [] { choose(today(), "今天"); }));
        head->addWidget(btn("›", [] { choose(selected.addMonths(1)); }));
        cal->addWidget(new Month(selected, [](D d) { choose(d); }), 1);
        cal->addWidget(label(years.contains(selected.year())
                                 ? "进度条表示当日完成比例，数字为任务总数"
                                 : "该年度暂无调休数据，工作日暂按周一至周五",
                             "muted"));
    }
    auto right = panel("panel", calendar ? 0 : 1);
    if (calendar)
        right->parentWidget()->setFixedWidth(340);
    if (view == "统计")
        stats(right);
    else {
        right->addWidget(label(calendar ? fmt(selected) : view, "big"));
        if (calendar && opt("lunar", true).toBool())
            right->addWidget(label("农历 " + lunar(selected, true) + "   " +
                                       (opt("holiday", true).toBool() ? holidays.value(selected) : S()),
                                   "muted"));
        taskList(right, queryList(view, selected), selected, false);
    }
    int sy = 0;
    if (auto old = mainWin->takeCentralWidget()) {
        if (auto a = old->findChild<QWidget *>("body"))
            sy = static_cast<QScrollArea *>(a->parentWidget()->parentWidget())
                     ->verticalScrollBar()
                     ->value();
        old->hide();
        old->deleteLater();
    }
    mainWin->setCentralWidget(base);
    base->show();
    if (sy)
        if (auto w = base->findChild<QWidget *>("body")) {
            auto a = static_cast<QScrollArea *>(w->parentWidget()->parentWidget());
            QTimer::singleShot(0, a, [=] { a->verticalScrollBar()->setValue(sy); });
        }
}
void openMain() {
    if (!mainWin) {
        mainWin = new MainWindow;
        mainWin->setWindowTitle("日笺 DayNote");
        mainWin->setAttribute(Qt::WA_DeleteOnClose);
        mainWin->setMinimumSize(800, 580);
        mainWin->resize(1200, 760);
        mainWin->restoreGeometry(opt("mainGeometry").toByteArray());
        QObject::connect(mainWin, &QObject::destroyed, [] {
            mainWin = nullptr;
            QTimer::singleShot(150, qApp, [] { malloc_trim(0); });
        });
        drawMain();
    }
    if (mainWin->isMinimized())
        mainWin->showNormal();
    else
        mainWin->show();
    mainWin->raise();
    mainWin->activateWindow();
}
