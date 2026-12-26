#pragma once
int tests() {
    int checks = 0;
#define VERIFY(x)                                                                                       \
    do {                                                                                                \
        if (!(x))                                                                                       \
            throw S("失败 %1: %2").arg(__LINE__).arg(#x);                                               \
        checks++;                                                                                       \
    } while (0)
    auto task = parse("明天下午3点开组会 #科研 !高", today());
    VERIFY(str(task, "time") == "15:00");
    VERIFY(day(task) == today().addDays(1));
    VERIFY(str(task, "tag") == "科研");
    VERIFY(str(task, "title") == "开组会");
    VERIFY(task["priority"].toInt() == 2);
    VERIFY(!work(D(2027, 2, 5)));
    VERIFY(work(D(2027, 2, 14)));
    VERIFY(lunar(D(2026, 2, 17), true) == "正月初一");
    J monthly = parse("每月记账", D(2024, 1, 31));
    VERIFY(nextDay(monthly, day(monthly)) == D(2024, 2, 29));
    VERIFY(nextDay(monthly, D(2024, 2, 29)) == D(2024, 3, 31));
    VERIFY(nextDay(parse("每年纪念日", D(2024, 2, 29)), D(2024, 2, 29)) == D(2025, 2, 28));
    monthly["until"] = "2024-03-31";
    store.save(monthly);
    store.expand(today());
    VERIFY(store.rows().size() == 3);
    auto two = store.rows()[1];
    resetDone(two, true);
    store.put(two);
    VERIFY(!store.rows().first()["done"].toBool());
    store.save(store.rows().last(), 1, true);
    VERIFY(store.rows().last().contains("deleted"));
    store.backup(dir + "/test.db");
    store.sql("DELETE FROM tasks");
    store.restore(dir + "/test.db");
    VERIFY(store.rows().size() == 3);
    store.sql("DELETE FROM tasks");
    store.sql("DELETE FROM rules");
    for (auto s : {"整理实验数据 #科研", "下午3点修改论文 !高 #科研", "晚上8点跑步 #生活",
                   "阅读文献 #科研", "核对周计划 #工作"}) {
        J t = parse(s, today());
        if (str(t, "title").startsWith("阅读"))
            resetDone(t, true);
        if (str(t, "title").startsWith("整理"))
            t["date"] = iso(today().addDays(-1));
        store.put(t);
    }
    store.put(task);
    exportFile(dir + "/test.ics");
    VERIFY(importICS(dir + "/test.ics").size() == 6);
    exportFile(dir + "/test.csv");
    exportFile(dir + "/test.json");
    VERIFY(queryList("今天", today()).size() == 5);
    refresh();
    openMain();
    qApp->processEvents();
    mainWin->grab().save("build/main.png");
    auto n = notes[""];
    n->grab().save("build/note.png");
    VERIFY(n->width() == 320 && n->height() == 420);
    n->toggle("mini");
    qApp->processEvents();
    VERIFY(n->height() == 60);
    n->toggle("mini");
    qApp->processEvents();
    VERIFY(n->height() == 420);
    auto t = store.rows().first();
    finish(t);
    qApp->processEvents();
    VERIFY(store.get(str(t, "id"))["done"].toBool());
    undo();
    qApp->processEvents();
    VERIFY(!store.get(str(t, "id"))["done"].toBool());
    t["pin"] = true;
    commit(t);
    qApp->processEvents();
    VERIFY(notes.size() == 2);
    for (S s : {"近七天", "明天", "重要", "已完成", "统计", "回收站", "今天"}) {
        choose(today(), s);
        qApp->processEvents();
    }
    QTimer::singleShot(100, [] {
        auto w = QApplication::activeModalWidget();
        if (w) {
            w->grab().save("build/edit.png");
            w->close();
        }
    });
    edit();
    QTimer::singleShot(50, [] {
        auto w = QApplication::activeModalWidget();
        if (!w)
            return;
        auto input = w->findChild<QLineEdit *>();
        input->setText("明天下午3点开会 #示例");
        w->findChild<QPushButton *>("primary")->click();
    });
    edit();
    qApp->processEvents();
    VERIFY(store.rows("json_extract(data,'$.title')='开会'").size() == 1);
    auto simulate = [n](QPoint at, QPoint delta) {
        QPoint global = n->mapToGlobal(at);
        QMouseEvent press(QEvent::MouseButtonPress, at, global, Qt::LeftButton, Qt::LeftButton,
                          Qt::NoModifier);
        qApp->sendEvent(n, &press);
        QMouseEvent move(QEvent::MouseMove, at + delta, global + delta, Qt::NoButton, Qt::LeftButton,
                         Qt::ShiftModifier);
        qApp->sendEvent(n, &move);
        QMouseEvent release(QEvent::MouseButtonRelease, at + delta, global + delta, Qt::LeftButton,
                            Qt::NoButton, Qt::NoModifier);
        qApp->sendEvent(n, &release);
    };
    QPoint initial = n->pos();
    simulate({45, 21}, {-50, 12});
    VERIFY(n->pos() == initial + QPoint(-50, 12));
    simulate({318, 418}, {30, 35});
    VERIFY(n->size() == QSize(350, 455));
    auto saved = n->geometry();
    n->move(0, 0);
    n->place();
    VERIFY(n->geometry() == saved);
    n->toggle("lock");
    simulate({45, 21}, {-50, 12});
    VERIFY(saved == n->geometry());
    n->toggle("lock");
    auto sample = store.rows().last();
    sample["sub"] = A{J{{"title", "A"}}, J{{"title", "B"}}};
    store.put(sample);
    finish(sample, 0);
    VERIFY(!store.get(str(sample, "id"))["done"].toBool());
    finish(sample, 1);
    VERIFY(store.get(str(sample, "id"))["done"].toBool());
    set("theme", 2);
    style();
    refresh();
    qApp->processEvents();
    qApp->processEvents();
    mainWin->grab().save("build/dark.png");
    auto s = parse("每天测试", today());
    s["until"] = iso(today().addDays(3));
    store.save(s);
    auto series = store.rows("s IS NOT NULL AND s<>''");
    VERIFY(series.size() == 4);
    auto one = series[0];
    resetDone(one, true);
    store.put(one);
    auto laterDay = series[1];
    laterDay["title"] = "新标题";
    store.save(laterDay, 2);
    VERIFY(store.rows("json_extract(data,'$.title')='新标题'").size() == 4);
    VERIFY(
        store.rows("json_extract(data,'$.title')='新标题' AND json_extract(data,'$.done')=1").size() ==
        1);
    auto second = store.rows("json_extract(data,'$.title')='新标题'")[1];
    second["title"] = "后续";
    store.save(second, 1);
    VERIFY(store.rows("json_extract(data,'$.title')='后续'").size() == 3);
    store.daily();
    VERIFY(QFile::exists(dir + "/backups/" + iso() + ".db"));
    qInfo() << checks << "checks passed";
    return 0;
}
