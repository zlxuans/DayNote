#pragma once
J undoTask;
void undo() {
    if (undoTask.isEmpty())
        return;
    J t = store.get(str(undoTask, "id"));
    if (!t.isEmpty()) {
        for (S key : {"done", "completed", "sub", "pin"})
            t[key] = undoTask.value(key);
        commit(t);
    }
    undoTask = {};
    changed();
}
void finish(J t, int child = -1) {
    t = store.get(str(t, "id"));
    if (t.isEmpty())
        return;
    undoTask = t;
    static QTimer *timer = nullptr;
    if (!timer) {
        timer = new QTimer(qApp);
        timer->setSingleShot(true);
        QObject::connect(timer, &QTimer::timeout, [] {
            undoTask = {};
            changed();
        });
    }
    timer->start(5500);
    if (child < 0)
        resetDone(t, !t["done"].toBool());
    else {
        A a = t["sub"].toArray();
        if (child >= a.size())
            return;
        J item = a[child].toObject();
        item["done"] = !item["done"].toBool();
        a[child] = item;
        t["sub"] = a;
        bool all = true;
        for (auto v : a)
            all &= v.toObject()["done"].toBool();
        t["done"] = all;
        t["completed"] = all ? iso() : S();
    }
    if (t["done"].toBool() && t["pin"].toBool()) {
        S id = str(t, "id");
        QTimer::singleShot(1700, qApp, [id] {
            auto cur = store.get(id);
            if (cur["done"].toBool()) {
                cur["pin"] = false;
                commit(cur);
            }
        });
    }
    commit(t);
}
void context(J t, QPoint pos) {
    QMenu m;
    if (t.contains("deleted")) {
        act(&m, "恢复任务", [=]() mutable {
            t.remove("deleted");
            commit(t);
        });
    } else {
        act(&m, "编辑待办", [=] { edit(t); });
        act(&m, t["pin"].toBool() ? "取消独立便签" : "单独贴到桌面", [=]() mutable {
            t["pin"] = !t["pin"].toBool();
            hidden = false;
            commit(t);
        });
        for (int i : {0, 1})
            act(&m, i ? "移到明天" : "移到今天", [=]() mutable {
                t["date"] = iso(today().addDays(i));
                t.remove("fired");
                t.remove("snooze");
                commit(t);
            });
        m.addSeparator();
        act(&m, "移到回收站", [=] { trash(t); });
    }
    m.exec(pos);
}
struct TaskRow : QWidget {
    J t;
    QPoint start;
    QStringList ids;
    TaskRow(J task, QStringList group) : t(task), ids(group) { setAcceptDrops(true); }
    void contextMenuEvent(QContextMenuEvent *e) override { context(t, e->globalPos()); }
    void mouseDoubleClickEvent(QMouseEvent *) override {
        if (t.contains("deleted"))
            return;
        J copy = t;
        bool ok = false;
        S name =
            QInputDialog::getText(this, "修改标题", "标题", QLineEdit::Normal, str(copy, "title"), &ok);
        if (ok && !name.trimmed().isEmpty()) {
            copy["title"] = name.trimmed();
            commit(copy);
        }
    }
    void mousePressEvent(QMouseEvent *e) override { start = e->pos(); }
    void mouseMoveEvent(QMouseEvent *e) override {
        if (!(e->buttons() & Qt::LeftButton) ||
            (e->pos() - start).manhattanLength() < QApplication::startDragDistance())
            return;
        QDrag drag(qApp);
        auto mime = new QMimeData;
        mime->setData("application/x-daynote", str(t, "id").toUtf8());
        drag.setMimeData(mime);
        drag.exec(Qt::MoveAction);
    }
    void dragEnterEvent(QDragEnterEvent *e) override {
        if (ids.contains(S::fromUtf8(e->mimeData()->data("application/x-daynote"))))
            e->acceptProposedAction();
    }
    void dropEvent(QDropEvent *e) override {
        int i = ids.indexOf(S::fromUtf8(e->mimeData()->data("application/x-daynote"))),
            j = ids.indexOf(str(t, "id"));
        if (i < 0 || j < 0)
            return;
        ids.move(i, j);
        store.atomic([&] {
            int n = 0;
            for (S id : ids) {
                J v = store.get(id);
                v["order"] = ++n;
                store.put(v);
            }
        });
        e->acceptProposedAction();
        changed();
    }
};
struct Space : QWidget {
    D d;
    void mouseDoubleClickEvent(QMouseEvent *) override { edit({}, d); }
};
bool matches(J t, S name, D d) {
    if (name == "回收站")
        return t.contains("deleted");
    if (t.contains("deleted"))
        return false;
    if (name == "搜索")
        return (str(t, "title") + str(t, "note") + str(t, "tag") +
                S::fromUtf8(QJsonDocument(t["sub"].toArray()).toJson()))
            .contains(search, Qt::CaseInsensitive);
    if (name == "重要")
        return t["priority"].toInt() == 2 && !t["done"].toBool();
    if (name == "已完成")
        return t["done"].toBool();
    if (name == "近七天")
        return day(t) >= today() && day(t) < today().addDays(7);
    if (name.startsWith("#"))
        return str(t, "tag") == name.mid(1);
    return day(t) == d || (d == today() && day(t) < d && !t["done"].toBool());
}
void progress(QVBoxLayout *box, int done, int total) {
    auto row = line(box);
    row->addWidget(label(S("已完成  %1 / %2").arg(done).arg(total), "muted"));
    row->addStretch();
    int pct = total ? done * 100 / total : 0;
    row->addWidget(label(S::number(pct) + "%", "muted"));
    auto bar = new QProgressBar;
    bar->setRange(0, 100);
    bar->setValue(pct);
    bar->setTextVisible(false);
    box->addWidget(bar);
}
QList<J> queryList(S name, D d) {
    if (name == "今天" || name == "日历" || name == "明天")
        return store.rows("json_extract(data,'$.deleted') IS NULL AND (d=? OR (d<? AND NOT "
                          "coalesce(json_extract(data,'$.done'),0)))",
                          {iso(d), d == today() ? iso(d) : S("")});
    QList<J> list;
    for (auto t : store.rows())
        if (matches(t, name, d))
            list << t;
    return list;
}
void taskList(QVBoxLayout *box, QList<J> list, D d, bool sticky, S pin = "") {
    QList<J> done, late, current;
    for (J t : list) {
        if (!pin.isEmpty())
            current << t;
        else if (t["done"].toBool())
            done << t;
        else if (day(t) < today())
            late << t;
        else
            current << t;
    }
    if (pin.isEmpty())
        progress(box, done.size(), list.size());
    auto scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto body = new Space;
    body->d = d;
    body->setObjectName("body");
    auto rows = new QVBoxLayout(body);
    rows->setContentsMargins(0, 4, 4, 0);
    rows->setSpacing(3);
    scroll->setWidget(body);
    body->setAutoFillBackground(false);
    scroll->viewport()->setAutoFillBackground(false);
    box->addWidget(scroll, 1);
    auto section = [&](S title, QList<J> items, bool collapsed = false) {
        if (items.isEmpty())
            return;
        if (!title.isEmpty()) {
            S key = (sticky ? "note/" : "main/") + title;
            bool hide = folds.contains(key) != collapsed;
            auto header = btn((hide ? "▸  " : "▾  ") + title + S("   %1").arg(items.size()),
                              [key] {
                                  if (folds.contains(key))
                                      folds.remove(key);
                                  else
                                      folds.insert(key);
                                  changed();
                              },
                              "navitem");
            if (title == "逾期")
                header->setStyleSheet("color:#cb573e;font-weight:bold");
            rows->addWidget(header);
            if (hide)
                return;
        }
        std::stable_sort(items.begin(), items.end(),
                         [](J a, J b) { return a["order"].toInt(INT_MAX) < b["order"].toInt(INT_MAX); });
        QStringList ids;
        for (auto t : items)
            ids << str(t, "id");
        for (J t : items) {
            auto row = new TaskRow(t, ids);
            auto h = new QHBoxLayout(row);
            h->setContentsMargins(2, 4, 0, 4);
            h->setSpacing(6);
            bool checked = t["done"].toBool();
            auto mark = new QCheckBox;
            mark->setChecked(checked);
            mark->setEnabled(!t.contains("deleted"));
            mark->setCursor(Qt::PointingHandCursor);
            QObject::connect(mark, &QCheckBox::clicked, [t] { finish(t); });
            h->addWidget(mark);
            auto text = new QVBoxLayout;
            text->setSpacing(2);
            h->addLayout(text, 1);
            auto name = label(str(t, "title"));
            name->setWordWrap(true);
            name->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
            if (checked)
                name->setStyleSheet("text-decoration:line-through;color:#858e93");
            else if (t["priority"].toInt() == 2 || t["fired"].toBool())
                name->setStyleSheet("color:#c95139;font-weight:600");
            if (!checked && t["priority"].toInt() == 1 && !t["fired"].toBool())
                name->setStyleSheet("border-left:2px solid #e9a23b;padding-left:5px");
            name->setAttribute(Qt::WA_TransparentForMouseEvents);
            text->addWidget(name);
            QStringList meta;
            if (day(t) != d)
                meta << str(t, "date");
            if (!str(t, "time").isEmpty())
                meta << str(t, "time");
            if (!str(t, "tag").isEmpty())
                meta << "#" + str(t, "tag");
            if (t["repeat"].toInt())
                meta << "↻";
            if (t["pin"].toBool())
                meta << "◆";
            A sub = t["sub"].toArray();
            int n = 0;
            for (auto v : sub)
                n += v.toObject()["done"].toBool();
            if (sub.size())
                meta << S("%1/%2").arg(n).arg(sub.size());
            if (meta.size()) {
                auto l = label(meta.join("   "), "muted");
                l->setAttribute(Qt::WA_TransparentForMouseEvents);
                text->addWidget(l);
            }
            row->setToolTip(Qt::convertFromPlainText(str(t, "note")));
            S k = "sub/" + str(t, "id");
            if (sub.size())
                h->addWidget(btn(folds.contains(k) ? "▸" : "▾", [k] {
                    if (folds.contains(k))
                        folds.remove(k);
                    else
                        folds.insert(k);
                    changed();
                }));
            h->addWidget(btn("⋯", [t] { context(t, QCursor::pos()); }, "muted"));
            rows->addWidget(row);
            if (!folds.contains(k))
                for (int i = 0; i < sub.size(); i++) {
                    J v = sub[i].toObject();
                    auto cb = new QCheckBox(str(v, "title"));
                    cb->setStyleSheet("padding-left:22px;");
                    cb->setChecked(v["done"].toBool());
                    cb->setEnabled(!t.contains("deleted"));
                    QObject::connect(cb, &QCheckBox::clicked, [=] { finish(t, i); });
                    rows->addWidget(cb);
                }
            if (!pin.isEmpty() && !str(t, "note").isEmpty()) {
                auto note = label(str(t, "note"));
                note->setWordWrap(true);
                rows->addWidget(note);
            }
        }
    };
    QMap<S, QList<J>> grouped;
    for (const auto &item : late)
        if (!str(item, "series").isEmpty())
            grouped[str(item, "series")] << item;
    for (auto group : grouped)
        if (group.size() > 1) {
            S id = str(group[0], "series");
            late.erase(
                std::remove_if(late.begin(), late.end(), [&](auto v) { return str(v, "series") == id; }),
                late.end());
            section("逾期 · " + str(group.first(), "title").left(14), group, true);
        }
    section("逾期", late);
    section(late.size() ? "待办" : "", current);
    section("已完成", done, sticky);
    if (list.isEmpty()) {
        rows->addStretch();
        auto emblem = new QLabel;
        emblem->setAlignment(Qt::AlignCenter);
        emblem->setPixmap(qApp->windowIcon().pixmap(48));
        emblem->setAttribute(Qt::WA_TransparentForMouseEvents);
        rows->addWidget(emblem);
        auto empty = label(sticky ? "今天还没有待办" : "暂无待办", "muted");
        empty->setAttribute(Qt::WA_TransparentForMouseEvents);
        empty->setAlignment(Qt::AlignCenter);
        rows->addWidget(empty);
    }
    rows->addStretch();
    if (!undoTask.isEmpty())
        box->addWidget(btn("撤销上次勾选", undo));
    if (pin.isEmpty() && (sticky || view != "回收站"))
        box->addWidget(btn("＋   添加待办", [d] { edit({}, d); }, sticky ? "navitem" : "primary"));
}
