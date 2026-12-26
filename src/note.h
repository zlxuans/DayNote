#pragma once
QRect usable(QScreen *s) {
    QRect area = s->availableGeometry();
    if (xd && s == QGuiApplication::primaryScreen()) {
        Atom type;
        int fmt;
        unsigned long n, left;
        unsigned char *data = nullptr;
        XGetWindowProperty(xd, DefaultRootWindow(xd), XInternAtom(xd, "_NET_WORKAREA", False), 0, 4,
                           False, XA_CARDINAL, &type, &fmt, &n, &left, &data);
        if (n == 4 && data) {
            auto v = reinterpret_cast<long *>(data);
            auto r = area.intersected(QRect(v[0], v[1], v[2], v[3]));
            if (!r.isEmpty())
                area = r;
        }
        if (data)
            XFree(data);
    }
    return area;
}
struct Note : QWidget {
    S id, key;
    QTimer persist;
    QPoint anchor;
    QRect origin;
    Qt::Edges edges;
    bool moving = false, placing = false;
    QWidget *panel = nullptr;
    QVariant val(S k, QVariant def = {}) { return opt(key + k, def); }
    void put(S k, QVariant v) { set(key + k, v); }
    bool mini() { return val("mini").toBool(); }
    bool locked() { return val("lock").toBool(); }
    Note(S uid) : id(uid), key("paper/" + id + "/") {
        setAttribute(Qt::WA_TranslucentBackground);
        setMouseTracking(true);
        setWindowTitle(id.isEmpty() ? "日笺 · 今天" : "日笺 · 独立便签");
        flags();
        auto v = new QVBoxLayout(this);
        v->setContentsMargins(5, 5, 5, 5);
        v->setSizeConstraint(QLayout::SetNoConstraint);
        persist.setSingleShot(true);
        connect(&persist, &QTimer::timeout, this, [this] { savePos(); });
    }
    void flags() {
        setWindowFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint |
                       (val("top").toBool() ? Qt::WindowStaysOnTopHint : Qt::WindowStaysOnBottomHint));
    }
    void savePos() {
        if (placing || !isVisible())
            return;
        auto screen = QGuiApplication::screenAt(geometry().center());
        if (!screen)
            return;
        put("screen", screen->name());
        put("pos", pos() - usable(screen).topLeft());
        put("width", width());
        if (!mini())
            put("height", height());
    }
    void place(bool reset = false) {
        persist.stop();
        placing = true;
        auto s = QGuiApplication::primaryScreen();
        if (!reset)
            for (auto monitor : QGuiApplication::screens())
                if (monitor->name() == val("screen").toString())
                    s = monitor;
        QRect r = usable(s);
        int w = qBound(240, val("width", 320).toInt(), r.width()),
            h = mini() ? 60 : qBound(190, val("height", id.isEmpty() ? 420 : 230).toInt(), r.height());
        QPoint p(r.width() - w - 24, 24 + (notes.keys().indexOf(id) % 6) * 42);
        if (!reset)
            p = val("pos", p).toPoint();
        setMinimumSize(240, mini() ? 60 : 190);
        setMaximumHeight(mini() ? 60 : QWIDGETSIZE_MAX);
        setGeometry(r.x() + qBound(0, p.x(), r.width() - w), r.y() + qBound(0, p.y(), r.height() - h), w,
                    h);
        placing = false;
        if (reset)
            savePos();
    }
    void reveal() {
        show();
        desktop(this, val("all", true).toBool());
    }
    void toggle(S k) {
        put(k, !val(k, k == "all").toBool());
        if (k == "top") {
            flags();
            reveal();
        }
        if (k == "all")
            desktop(this, val(k).toBool());
        if (k == "mini")
            place();
        changed();
    }
    void dismiss() {
        if (id.isEmpty()) {
            hidden = true;
            changed();
        } else {
            auto t = store.get(id);
            if (!t.isEmpty()) {
                t["pin"] = false;
                commit(t);
            }
        }
    }
    void closeEvent(QCloseEvent *e) override {
        e->ignore();
        dismiss();
    }
    void menu() {
        QMenu m;
        act(&m, "打开日历", openMain);
        for (auto pair : QList<QPair<S, S>>{{"top", "始终置顶"},
                                            {"lock", "锁定位置和大小"},
                                            {"mini", "迷你模式"},
                                            {"all", "所有工作区"}})
            check(&m, pair.second, val(pair.first, pair.first == "all").toBool(),
                  [=] { toggle(pair.first); });
        auto colors = m.addMenu("纸张颜色");
        QStringList names = {"奶油黄", "奶白", "薄荷绿", "雾蓝", "淡紫", "浅粉", "深灰"};
        for (int i = 0; i < papers.size(); i++)
            check(colors, names[i], val("color", 0).toInt() == i, [=] {
                put("color", i);
                changed();
            });
        auto opacity = m.addMenu("背景不透明度");
        for (int i : {40, 55, 70, 80, 92, 100})
            check(opacity, S::number(i) + "%", val("alpha", 92).toInt() == i, [=] {
                put("alpha", i);
                changed();
            });
        act(&m, "设置尺寸…", [this] {
            bool ok;
            int w = QInputDialog::getInt(this, "便签尺寸", "宽度", width(), 240, 5000, 10, &ok);
            if (!ok)
                return;
            int h = QInputDialog::getInt(this, "便签尺寸", "完整高度", val("height", 420).toInt(), 190,
                                         4000, 10, &ok);
            if (ok && !locked()) {
                put("width", w);
                put("height", h);
                place();
            }
        });
        act(&m, "设置", settings);
        m.addSeparator();
        act(&m, id.isEmpty() ? "隐藏便签" : "取消独立展示", [this] { dismiss(); });
        m.exec(QCursor::pos());
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        for (int i = 4; i >= 1; i--) {
            p.setBrush(QColor(10, 25, 25, 8));
            p.drawRoundedRect(rect().adjusted(5 - i, 6 - i, i - 5, i - 4), 12 + i, 12 + i);
        }
        QColor c(papers.value(val("color", 0).toInt()));
        c.setAlphaF(val("alpha", 92).toInt() / 100.);
        p.setBrush(c);
        p.drawRoundedRect(rect().adjusted(5, 5, -5, -5), 12, 12);
    }
    void renderList() {
        int scroll = 0;
        if (panel) {
            auto area = panel->findChild<QScrollArea *>();
            if (area)
                scroll = area->verticalScrollBar()->value();
            layout()->removeWidget(panel);
            panel->hide();
            panel->deleteLater();
        }
        panel = new QWidget;
        layout()->addWidget(panel);
        auto box = new QVBoxLayout(panel);
        box->setContentsMargins(13, mini() ? 3 : 8, 10, mini() ? 3 : 10);
        box->setSpacing(5);
        bool night = val("color").toInt() == 6;
        panel->setStyleSheet(
            S("QWidget {color:%1;font-size:%2px} QScrollArea,QWidget#body{background:transparent} "
              "QLabel#muted,QPushButton#muted{color:%3;font-size:12px} QPushButton{padding:4px 6px} "
              "QPushButton:hover{background:rgba(100,100,80,30)} QLabel#heading{font-weight:bold} "
              "QProgressBar{background:rgba(70,70,70,32)}QProgressBar::chunk{background:#249985}")
                .arg(night ? "#fffdfa" : "#393827")
                .arg(val("font", 14).toInt())
                .arg(night ? "#c5cecc" : "#746f52"));
        auto items = id.isEmpty() ? queryList("今天", today()) : QList<J>{store.get(id)};
        int n = 0;
        for (auto t : items)
            n += !t["done"].toBool();
        auto top = line(box);
        S title = id.isEmpty()
                      ? (mini() ? S("今天   余 %1 项   %2%")
                                      .arg(n)
                                      .arg(items.size() ? 100 * (items.size() - n) / items.size() : 0)
                                : "今天  ·  " + today().toString("M月d日"))
                      : str(items.first(), "title");
        auto name = label("⠿   " + title, "heading");
        name->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        name->setToolTip(title);
        name->setAttribute(Qt::WA_TransparentForMouseEvents);
        top->addWidget(name, 1);
        auto pin = btn(val("top").toBool() ? "◆" : "◇", [this] { toggle("top"); });
        pin->setToolTip("切换置顶");
        pin->setObjectName("hover");
        pin->setVisible(underMouse());
        top->addWidget(pin);
        auto more = btn("•••", [this] { menu(); });
        more->setToolTip("便签菜单");
        top->addWidget(more);
        if (!mini())
            taskList(box, items, today(), true, id);
        panel->show();
        if (auto a = panel->findChild<QScrollArea *>())
            a->viewport()->installEventFilter(this);
        if (scroll)
            if (auto a = panel->findChild<QScrollArea *>())
                QTimer::singleShot(0, a, [a, scroll] { a->verticalScrollBar()->setValue(scroll); });
        update();
    }
    void enterEvent(QEvent *) override {
        if (auto b = panel->findChild<QPushButton *>("hover"))
            b->show();
    }
    void leaveEvent(QEvent *) override {
        if (auto b = panel->findChild<QPushButton *>("hover"))
            b->hide();
    }
    void contextMenuEvent(QContextMenuEvent *) override { menu(); }
    bool eventFilter(QObject *, QEvent *e) override {
        if (e->type() == QEvent::Wheel) {
            auto w = static_cast<QWheelEvent *>(e);
            if (w->modifiers() & Qt::ControlModifier) {
                wheelEvent(w);
                return true;
            }
        }
        return false;
    }
    void wheelEvent(QWheelEvent *e) override {
        if (e->modifiers() & Qt::ControlModifier) {
            put("font", qBound(11, val("font", 14).toInt() + (e->angleDelta().y() > 0 ? 1 : -1), 28));
            changed();
        }
    }
    void mouseDoubleClickEvent(QMouseEvent *e) override {
        moving = false;
        if (e->y() < 50)
            toggle("mini");
        else
            edit();
    }
    Qt::Edges hit(QPoint p) {
        Qt::Edges v;
        if (p.x() < 10)
            v |= Qt::LeftEdge;
        if (p.x() > width() - 10)
            v |= Qt::RightEdge;
        if (!mini()) {
            if (p.y() < 10)
                v |= Qt::TopEdge;
            if (p.y() > height() - 10)
                v |= Qt::BottomEdge;
        }
        return v;
    }
    void mousePressEvent(QMouseEvent *e) override {
        if (locked() || e->button() != Qt::LeftButton)
            return;
        anchor = e->globalPos();
        origin = geometry();
        edges = hit(e->pos());
        moving = edges || e->y() < 52;
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if (locked())
            return;
        if (!moving) {
            auto h = hit(e->pos());
            setCursor(!h                                        ? Qt::ArrowCursor
                      : h == Qt::TopEdge || h == Qt::BottomEdge ? Qt::SizeVerCursor
                      : h == Qt::LeftEdge || h == Qt::RightEdge ? Qt::SizeHorCursor
                      : h == (Qt::TopEdge | Qt::LeftEdge) || h == (Qt::BottomEdge | Qt::RightEdge)
                          ? Qt::SizeFDiagCursor
                          : Qt::SizeBDiagCursor);
            return;
        }
        auto diff = e->globalPos() - anchor;
        QRect r = origin;
        if (!edges) {
            r.translate(diff);
            auto s = QGuiApplication::screenAt(e->globalPos());
            if (s && !(e->modifiers() & Qt::ShiftModifier)) {
                auto g = usable(s);
                if (abs(r.left() - g.left()) <= 12)
                    r.moveLeft(g.left());
                if (abs(r.right() - g.right()) <= 12)
                    r.moveRight(g.right());
                if (abs(r.top() - g.top()) <= 12)
                    r.moveTop(g.top());
                if (abs(r.bottom() - g.bottom()) <= 12)
                    r.moveBottom(g.bottom());
            }
        }
        if (edges & Qt::LeftEdge)
            r.setLeft(qMin(origin.right() - minimumWidth() + 1, origin.left() + diff.x()));
        if (edges & Qt::RightEdge)
            r.setRight(origin.right() + diff.x());
        if (edges & Qt::TopEdge)
            r.setTop(qMin(origin.bottom() - minimumHeight() + 1, origin.top() + diff.y()));
        if (edges & Qt::BottomEdge)
            r.setBottom(origin.bottom() + diff.y());
        setGeometry(r);
        persist.start(350);
    }
    void mouseReleaseEvent(QMouseEvent *) override {
        if (moving)
            savePos();
        moving = false;
    }
};
void toggleNotes() {
    hidden = !hidden;
    changed();
}
void recover() {
    hidden = false;
    for (auto n : notes) {
        n->reveal();
        n->place(true);
    }
    changed();
}
