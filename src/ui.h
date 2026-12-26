#pragma once
using Fn = std::function<void()>;
QSettings *cfg;
QVariant opt(S k, QVariant def = {}) {
    return cfg->value(k, def);
}
void set(S k, QVariant v) {
    cfg->setValue(k, v);
}
QPushButton *btn(S text, Fn f, S name = "") {
    auto b = new QPushButton(text);
    b->setObjectName(name);
    b->setCursor(Qt::PointingHandCursor);
    b->setAutoDefault(false);
    QObject::connect(b, &QPushButton::clicked, b, [f] { f(); });
    return b;
}
QLabel *label(S s, S name = "") {
    auto l = new QLabel(s);
    l->setTextFormat(Qt::PlainText);
    l->setObjectName(name);
    return l;
}
QHBoxLayout *line(QBoxLayout *parent) {
    auto l = new QHBoxLayout;
    parent->addLayout(l);
    return l;
}
QAction *act(QMenu *menu, S s, Fn f) {
    return menu->addAction(s, menu, [f] { f(); });
}
QAction *check(QMenu *menu, S s, bool value, Fn f) {
    auto a = act(menu, s, f);
    a->setCheckable(true);
    a->setChecked(value);
    return a;
}
D today() {
    return D::currentDate();
}
S fmt(D d) {
    return d.toString("M月d日") + "  周" + S("一二三四五六日").mid(d.dayOfWeek() - 1, 1);
}
bool dark;
GSettings *desktopPrefs = nullptr;
bool preferDark() {
    if (!desktopPrefs)
        return false;
    gchar *scheme = g_settings_get_string(desktopPrefs, "color-scheme");
    bool value = QString::fromUtf8(scheme) == "prefer-dark";
    g_free(scheme);
    return value;
}
QColor accent("#2a9d8f");
QStringList themes = {"跟随系统", "浅色", "深色"};
QStringList papers = {"#fff2b3", "#fffdf6", "#dcf5e6", "#dfeefc", "#efE6fc", "#fce4ea", "#32383e"};
void style() {
    int theme = opt("theme", 0).toInt();
    dark = theme == 2 || (!theme && preferDark());
    S bg = dark ? "#202124" : "#f8f9fa", fg = dark ? "#eef3f4" : "#233636",
      card = dark ? "#2c3034" : "#ffffff", border = dark ? "#42464c" : "#e3e9ea",
      hover = dark ? "#365552" : "#e2f4f0";
    QPalette palette = QApplication::style()->standardPalette();
    if (dark) {
        palette.setColor(QPalette::Window, QColor(bg));
        palette.setColor(QPalette::Base, QColor(card));
        palette.setColor(QPalette::Button, QColor(card));
        for (auto role : {QPalette::Text, QPalette::WindowText, QPalette::ButtonText})
            palette.setColor(role, QColor(fg));
    }
    palette.setColor(QPalette::Highlight, accent);
    qApp->setPalette(palette);
    qApp->setStyleSheet(S(R"(
 QWidget{font-size:14px;color:%1} QMainWindow,QDialog,QMenu,QWidget#base{background:%2}
 QWidget#panel,QWidget#nav,QAbstractItemView,QMenu{background:%3}
 QWidget#panel,QWidget#nav{border-radius:14px}
 QLabel#big{font-size:21px;font-weight:600} QLabel#brand{font-size:20px;color:#259e8a;font-weight:bold}
 QLabel#muted,QPushButton#muted{color:%6;font-size:13px}
 QPushButton,QToolButton{border:none;background:transparent;padding:7px 10px;border-radius:7px}
 QPushButton:hover,QToolButton:hover,QMenu::item:selected,QPushButton#selected{background:%5;color:%1}
 QPushButton#primary{background:#208c7e;color:white;padding:9px 14px;font-weight:600}
 QPushButton#primary:hover{background:#157a6e} QPushButton#navitem,QPushButton#selected{text-align:left;padding:10px 14px}
 QPushButton#selected{color:#239d89;font-weight:bold}
 QLineEdit,QTextEdit,QComboBox,QSpinBox,QDateTimeEdit,QKeySequenceEdit{background:%3;border:1px solid %4;border-radius:6px;padding:6px}
 QLineEdit:focus,QTextEdit:focus{border-color:#2a9d8f}
 QMenu{border:1px solid %4;padding:5px}QMenu::item{padding:7px 26px;border-radius:5px}
 QMenu::separator{height:1px;background:%4;margin:4px}
 QScrollArea,QListWidget{background:transparent;border:none}QScrollBar:vertical{width:6px;background:transparent}
 QScrollBar::handle:vertical{background:#a6bdb7;border-radius:3px;min-height:18px}
 QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical{height:0}
 QWidget#body{background:transparent}
 QCheckBox::indicator{width:14px;height:14px;border:1px solid #81938d;border-radius:4px;background:rgba(255,255,255,80)}
 QCheckBox::indicator:checked{background:#208c7e;border-color:#208c7e;image:url(:/check.svg)}
 QCheckBox::indicator:hover{border-color:#178c7e}
 QProgressBar{background:%4;border:none;border-radius:3px;max-height:6px}QProgressBar::chunk{background:#2a9d8f;border-radius:3px}
 )")
                            .arg(fg, bg, card, border, hover, dark ? "#b2bec2" : "#677c80"));
}
struct Month : QWidget {
    D selected, first;
    QMap<D, QPair<int, int>> counts;
    std::function<void(D)> pick;
    Month(D d, std::function<void(D)> cb) : selected(d), pick(cb) {
        first = D(d.year(), d.month(), 1);
        first = first.addDays(1 - first.dayOfWeek());
        for (auto t : store.rows("d BETWEEN ? AND ? AND json_extract(data,'$.deleted') IS NULL",
                                 {iso(first), iso(first.addDays(41))})) {
            auto &p = counts[day(t)];
            p.first++;
            p.second += t["done"].toBool();
        }
        setMinimumSize(360, 340);
        setCursor(Qt::PointingHandCursor);
    }
    void mouseReleaseEvent(QMouseEvent *e) override {
        if (e->y() >= 34)
            pick(first.addDays(qMin(5, (e->y() - 34) * 6 / (height() - 34)) * 7 +
                               qMin(6, e->x() * 7 / width())));
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QColor muted = dark ? "#a2acb5" : "#728489", ink = dark ? "#f0f5f5" : "#293d40",
               weekend = dark ? "#ffad93" : "#c56a4f";
        for (int i = 0; i < 7; i++) {
            p.setPen(i >= 5 ? weekend : muted);
            p.drawText(QRect(i * width() / 7, 0, width() / 7, 28), Qt::AlignCenter,
                       S("一二三四五六日").mid(i, 1));
        }
        for (int i = 0; i < 42; i++) {
            D d = first.addDays(i);
            bool sel = d == selected, now = d == today(), other = d.month() != selected.month();
            QRect r(i % 7 * width() / 7, 34 + i / 7 * (height() - 34) / 6, width() / 7 - 3,
                    (height() - 34) / 6 - 3);
            p.setPen(now ? QPen(accent, 1.6) : QPen(Qt::NoPen));
            p.setBrush(sel   ? QColor("#218d7e")
                       : now ? QColor(dark ? "#234b47" : "#e3f5f1")
                             : QColor(Qt::transparent));
            p.drawRoundedRect(r.adjusted(1, 1, -1, -1), 10, 10);
            p.setOpacity(other && !sel ? .42 : 1);
            p.setPen(sel ? QColor(Qt::white) : i % 7 >= 5 ? weekend : ink);
            QFont f = font();
            f.setPixelSize(17);
            f.setBold(sel || now);
            p.setFont(f);
            p.drawText(r.translated(0, -11), Qt::AlignCenter, S::number(d.day()));
            f.setPixelSize(11);
            f.setBold(false);
            p.setFont(f);
            S h = opt("holiday", true).toBool() ? holidays.value(d) : S();
            p.setPen(sel ? QColor(Qt::white) : h.isEmpty() ? muted : weekend);
            p.drawText(r.translated(0, 8), Qt::AlignCenter,
                       !h.isEmpty()                  ? (h == "班" ? h : h + "休")
                       : opt("lunar", true).toBool() ? lunar(d)
                                                     : S());
            auto c = counts.value(d);
            if (c.first) {
                int x = r.center().x() - 16, y = r.bottom() - 10;
                p.setPen(
                    QPen(sel ? QColor("#88ccbc") : QColor("#bddbd6"), 3, Qt::SolidLine, Qt::RoundCap));
                p.drawLine(x, y, x + 20, y);
                if (c.second) {
                    p.setPen(QPen(sel ? QColor(Qt::white) : accent, 3, Qt::SolidLine, Qt::RoundCap));
                    p.drawLine(x, y, x + 20 * c.second / c.first, y);
                }
                p.setPen(sel ? QColor(Qt::white) : muted);
                p.drawText(QRect(x + 23, y - 9, 23, 18), Qt::AlignLeft | Qt::AlignVCenter,
                           S::number(c.first));
            }
            p.setOpacity(1);
        }
    }
};
struct Note;
struct MainWindow : QMainWindow {
    void closeEvent(QCloseEvent *) override { set("mainGeometry", saveGeometry()); }
    void resizeEvent(QResizeEvent *e) override {
        QMainWindow::resizeEvent(e);
        if (auto n = findChild<QWidget *>("nav"))
            n->setVisible(width() >= 1040 && !opt("collapse").toBool());
    }
};
MainWindow *mainWin = nullptr;
QMap<S, Note *> notes;
QSystemTrayIcon *tray = nullptr;
D selected;
S view = "今天", search;
bool hidden = false, testing = false;
QSet<S> folds;
void refresh();
void openMain();
void edit(J t = {}, D d = today());
void settings();
void showNote(S id);
void toggleNotes();
void bindKeys();
void schedule();
void later(Fn fn) {
    QTimer::singleShot(0, qApp, fn);
}
void changed() {
    static bool pending = false;
    if (pending)
        return;
    pending = true;
    later([] {
        pending = false;
        refresh();
    });
}
void commit(J t) {
    store.put(t);
    changed();
}
void choose(D d, S name = "日历") {
    selected = d;
    view = name;
    search.clear();
    changed();
}
void popup(S s) {
    QMessageBox::information(QApplication::activeWindow(), "日笺", s);
}
int scopeFor(J t) {
    if (str(t, "series").isEmpty())
        return 0;
    QDialog dlg(QApplication::activeWindow());
    dlg.setWindowTitle("重复任务");
    QVBoxLayout box(&dlg);
    box.addWidget(label("将操作应用到哪些任务？", "big"));
    int n = 0;
    for (S s : {"仅本次", "本次及以后", "整个系列"}) {
        box.addWidget(btn(s, [&, n] { dlg.done(n + 1); }));
        n++;
    }
    return dlg.exec() - 1;
}
void trash(J t) {
    int scope = scopeFor(t);
    if (scope < 0)
        return;
    store.atomic([&] { store.save(t, scope, true); });
    changed();
}
void edit(J t, D d) {
    bool fresh = t.isEmpty();
    if (!fresh)
        d = day(t);
    QDialog dlg(QApplication::activeWindow());
    dlg.setWindowTitle(fresh ? "新建待办" : "编辑待办");
    dlg.setMinimumWidth(480);
    QVBoxLayout box(&dlg);
    box.setContentsMargins(24, 20, 24, 20);
    box.setSpacing(10);
    box.addWidget(label(fresh ? "添加待办" : "编辑待办", "big"));
    QLineEdit title(str(t, "title"));
    title.setPlaceholderText("明天下午3点开组会 #科研 !高");
    box.addWidget(&title);
    QLabel preview;
    preview.setTextFormat(Qt::PlainText);
    preview.setObjectName("muted");
    preview.setWordWrap(true);
    if (fresh)
        box.addWidget(&preview);
    auto a = line(&box);
    QDateEdit dateEdit(d);
    dateEdit.setCalendarPopup(true);
    dateEdit.setDisplayFormat("yyyy-MM-dd");
    dateEdit.calendarWidget()->setFirstDayOfWeek(Qt::Monday);
    a->addWidget(&dateEdit);
    QCheckBox timed("定时");
    timed.setChecked(!str(t, "time").isEmpty());
    a->addWidget(&timed);
    QTimeEdit tm(timed.isChecked() ? QTime::fromString(str(t, "time"), "HH:mm") : QTime(9, 0));
    tm.setDisplayFormat("HH:mm");
    a->addWidget(&tm);
    QComboBox priority;
    for (S s : levels)
        priority.addItem(s + "优先级");
    priority.setCurrentIndex(t["priority"].toInt(1));
    a->addWidget(&priority);
    auto b = line(&box);
    QComboBox rep;
    rep.addItems(repeats);
    rep.setCurrentIndex(t["repeat"].toInt());
    b->addWidget(&rep);
    QSpinBox interval;
    interval.setRange(1, 3660);
    interval.setValue(t["interval"].toInt(2));
    b->addWidget(&interval);
    QCheckBox limit("截止");
    limit.setChecked(!str(t, "until").isEmpty());
    b->addWidget(&limit);
    QDateEdit until(limit.isChecked() ? date(str(t, "until")) : d.addYears(1));
    until.setCalendarPopup(true);
    until.setDisplayFormat("yyyy-MM-dd");
    b->addWidget(&until);
    auto c = line(&box);
    c->addWidget(label("提醒"));
    QComboBox mode, advance;
    mode.addItems(modes);
    mode.setCurrentIndex(t["mode"].toInt());
    c->addWidget(&mode);
    for (int m : {0, 5, 10, 15, 30, 60})
        advance.addItem(m ? S("提前 %1 分钟").arg(m) : S("准时"), m);
    advance.setCurrentIndex(advance.findData(t["advance"].toInt()));
    c->addWidget(&advance);
    QLineEdit tag(str(t, "tag"));
    tag.setPlaceholderText("标签，如 科研");
    c->addWidget(&tag);
    QTextEdit memo, sub;
    memo.setAcceptRichText(false);
    sub.setAcceptRichText(false);
    memo.setPlainText(str(t, "note"));
    memo.setPlaceholderText("备注");
    memo.setFixedHeight(74);
    box.addWidget(&memo);
    QStringList lines;
    for (auto it : t["sub"].toArray())
        lines << str(it.toObject(), "title");
    sub.setPlainText(lines.join("\n"));
    sub.setPlaceholderText("子任务，每行一项");
    sub.setFixedHeight(80);
    box.addWidget(&sub);
    auto state = [&] {
        interval.setVisible(rep.currentIndex() == 6);
        limit.setEnabled(rep.currentIndex() > 0);
        until.setEnabled(limit.isChecked() && limit.isEnabled());
        tm.setEnabled(timed.isChecked());
        mode.setEnabled(timed.isChecked());
        advance.setEnabled(timed.isChecked());
    };
    QObject::connect(&rep, &QComboBox::currentTextChanged, &dlg, state);
    QObject::connect(&timed, &QCheckBox::toggled, &dlg, state);
    QObject::connect(&limit, &QCheckBox::toggled, &dlg, state);
    state();
    QObject::connect(&priority, &QComboBox::currentTextChanged, &dlg,
                     [&] { mode.setCurrentIndex(priority.currentIndex() == 2); });
    QCheckBox smart("识别时间、重复、标签与优先级");
    smart.setChecked(fresh);
    if (fresh)
        box.addWidget(&smart);
    J previous;
    auto parseInput = [&] {
        J v = parse(title.text(), d);
        if (!smart.isChecked()) {
            preview.clear();
            v = {};
        }
        if (previous.contains("time") && !v.contains("time"))
            timed.setChecked(false);
        if (previous.contains("tag") && !v.contains("tag"))
            tag.clear();
        if (previous.contains("repeat") && !v.contains("repeat"))
            rep.setCurrentIndex(0);
        if (day(previous).isValid() && day(previous) != d && (!day(v).isValid() || day(v) == d))
            dateEdit.setDate(d);
        if (previous["priority"].toInt(1) != 1 && v["priority"].toInt(1) == 1)
            priority.setCurrentIndex(1);
        previous = v;
        if (!smart.isChecked())
            return;
        if (day(v) != d)
            dateEdit.setDate(day(v));
        if (v.contains("repeat"))
            rep.setCurrentIndex(v["repeat"].toInt());
        if (v.contains("tag"))
            tag.setText(str(v, "tag"));
        if (title.text().contains('!'))
            priority.setCurrentIndex(v["priority"].toInt());
        if (v.contains("time")) {
            timed.setChecked(true);
            tm.setTime(QTime::fromString(str(v, "time"), "HH:mm"));
        }
        preview.setText("保存标题   " + str(v, "title"));
    };
    QObject::connect(&title, &QLineEdit::textChanged, &dlg, parseInput);
    QObject::connect(&smart, &QCheckBox::toggled, &dlg, parseInput);
    auto foot = line(&box);
    foot->addStretch();
    foot->addWidget(btn("取消", [&] { dlg.reject(); }));
    auto ok = btn(
        "保存",
        [&] {
            S name = smart.isChecked() ? str(parse(title.text(), d), "title") : title.text().trimmed();
            if (name.isEmpty()) {
                popup("请输入待办标题");
                return;
            }
            if (limit.isEnabled() && limit.isChecked() && until.date() < dateEdit.date()) {
                popup("截止日期早于开始日期");
                return;
            }
            t["title"] = name;
            dlg.accept();
        },
        "primary");
    ok->setDefault(true);
    foot->addWidget(ok);
    title.setFocus();
    if (!dlg.exec())
        return;
    if (!fresh) {
        J current = store.get(str(t, "id"));
        if (current.isEmpty() || current.contains("deleted"))
            return;
        current["title"] = t["title"];
        t = current;
    }
    int scope = scopeFor(t);
    if (scope < 0)
        return;
    if (!str(t, "series").isEmpty() && scope == 0 && rep.currentIndex() != t["repeat"].toInt()) {
        popup("仅本次修改将保留原系列的重复规则。");
        rep.setCurrentIndex(t["repeat"].toInt());
    }
    if (str(t, "date") != iso(dateEdit.date()) ||
        str(t, "time") != (timed.isChecked() ? tm.time().toString("HH:mm") : S()) ||
        t["advance"].toInt() != advance.currentData().toInt()) {
        t.remove("fired");
        t.remove("snooze");
    }
    t["date"] = iso(dateEdit.date());
    t["time"] = timed.isChecked() ? tm.time().toString("HH:mm") : S();
    t["priority"] = priority.currentIndex();
    t["note"] = memo.toPlainText();
    t["tag"] = tag.text().trimmed();
    t["repeat"] = rep.currentIndex();
    t["interval"] = interval.value();
    t["until"] = limit.isEnabled() && limit.isChecked() ? iso(until.date()) : S();
    t["advance"] = advance.currentData().toInt();
    t["mode"] = mode.currentIndex();
    A children;
    bool all = true;
    for (S s : sub.toPlainText().split('\n', Qt::SkipEmptyParts)) {
        if (s.trimmed().isEmpty())
            continue;
        int i = lines.indexOf(s.trimmed());
        bool done = i >= 0 && t["sub"].toArray().at(i).toObject()["done"].toBool();
        children.append(J{{"title", s.trimmed()}, {"done", done}});
        all &= done;
    }
    t["sub"] = children;
    if (children.size() && all != t["done"].toBool()) {
        t["done"] = all;
        t["completed"] = all ? iso() : S();
    }
    store.atomic([&] { store.save(t, scope); });
    changed();
}
