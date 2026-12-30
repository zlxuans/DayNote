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
    store.sql("ALTER TABLE memos RENAME TO legacy_placeholder");
    store.backup(dir + "/old.db");
    store.sql("CREATE TABLE memo(id INTEGER PRIMARY KEY CHECK(id=1),body TEXT)");
    store.sql("INSERT INTO memo VALUES(1,?)", {"旧版第一段\n\n第二段"});
    store.backup(dir + "/single.db");
    store.sql("DROP TABLE memo");
    store.sql("ALTER TABLE legacy_placeholder RENAME TO memos");
    store.saveMemo(0, "", "保留");
    store.restore(dir + "/old.db");
    VERIFY(store.sql("SELECT 1 FROM memos WHERE body='保留'").next());
    store.restore(dir + "/single.db");
    VERIFY(store.sql("SELECT 1 FROM memos WHERE body=?", {"旧版第一段\n\n第二段"}).next());
    store.saveMemo(0, "标题", "另一条");
    store.backup(dir + "/test.db");
    store.sql("DELETE FROM memos");
    store.sql("DELETE FROM tasks");
    store.restore(dir + "/test.db");
    VERIFY(store.rows().size() == 3);
    VERIFY(store.sql("SELECT 1 FROM memos WHERE title='标题' AND body='另一条'").next());
    store.sql("DELETE FROM memos");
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
    VERIFY(!n->addMemo->isVisible());
    n->memoButton->click();
    VERIFY(n->addMemo->isVisible());
    S words = "记得慢一点，看看沿途的风景。\n\n灵感：用照片做一本旅行手账。";
    auto writeMemo = [&](S title, S text, bool cancel = false, int row = -1) {
        bool disabled = false;
        QTimer::singleShot(40, [&] {
            auto w = QApplication::activeModalWidget();
            auto done = w->findChild<QPushButton *>("primary");
            disabled = !done->isEnabled();
            w->findChild<QLineEdit *>()->setText(title);
            w->findChild<QPlainTextEdit *>()->setPlainText(text);
            w->grab().save("build/memo-editor.png");
            if (cancel)
                w->close();
            else
                done->click();
        });
        if (row < 0)
            n->addMemo->click();
        else {
            n->memos->itemClicked(n->memos->item(row));
            qApp->processEvents();
        }
        qApp->processEvents();
        return disabled;
    };
    VERIFY(writeMemo("", words));
    VERIFY(n->memos->count() == 1 && n->memos->item(0)->text() == "•   记得慢一点，看看沿途的风景。");
    VERIFY(store.sql("SELECT 1 FROM memos WHERE body=?", {words}).next());
    writeMemo("书单", "海边的卡夫卡");
    writeMemo("不保存", "取消", true);
    VERIFY(n->memos->count() == 2 && n->memos->item(1)->text() == "•   书单");
    writeMemo("旅行手账的灵感", words, false, 0);
    refresh();
    qApp->processEvents();
    VERIFY(n->memos->count() == 2 && n->memos->item(0)->text() == "•   旅行手账的灵感");
    VERIFY(queryList("今天", today()).size() == 5);
    n->grab().save("build/memo.png");
    n->put("color", 6);
    refresh();
    qApp->processEvents();
    n->grab().save("build/memo-dark.png");
    n->resize(240, 190);
    qApp->processEvents();
    n->grab().save("build/memo-small.png");
    VERIFY(n->memos->isVisible() && n->memos->height() >= 30);
    n->resize(320, 420);
    n->put("color", 0);
    n->memoButton->click();
    VERIFY(!n->memos->isVisible());
    n->memoButton->click();
    n->toggle("mini");
    qApp->processEvents();
    VERIFY(n->height() == 60);
    n->toggle("mini");
    qApp->processEvents();
    VERIFY(n->height() == 420);
    VERIFY(n->memos->isVisible() && n->memos->count() == 2);
    n->memoButton->click();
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
    n->put("color", 6);
    undoTask = {};
    store.sql("DELETE FROM tasks");
    store.sql("DELETE FROM rules");
    refresh();
    n->memoButton->click();
    qApp->processEvents();
    n->grab().save("build/memo-empty.png");
    for (int i = 0; i < 10; ++i)
        store.saveMemo(0, "记录", "正文");
    n->reloadMemo();
    writeMemo("最后一条", words);
    qApp->processEvents();
    auto bar = n->memos->verticalScrollBar();
    VERIFY(bar->maximum() > 0 && bar->value() == bar->maximum());
    VERIFY(n->memos->item(12)->text() == "•   最后一条");
    QTimer::singleShot(30, [] {
        auto dlg = QApplication::activeModalWidget();
        for (auto button : dlg->findChildren<QPushButton *>())
            if (button->text() == "删除") {
                QTimer::singleShot(30, [] {
                    auto confirm = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                    confirm->button(QMessageBox::Yes)->click();
                });
                button->click();
                return;
            }
    });
    n->editMemo(n->memos->item(12)->data(Qt::UserRole).toLongLong());
    VERIFY(n->memos->count() == 12 && !store.sql("SELECT 1 FROM memos WHERE title='最后一条'").next());
    store.daily();
    VERIFY(QFile::exists(dir + "/backups/" + iso() + ".db"));
    VERIFY(!Cloud::enabled("auto") && !Cloud::active);
    QTimer::singleShot(50, [] {
        auto w = QApplication::activeModalWidget();
        w->grab().save("build/cloud.png");
        w->close();
    });
    Cloud::settings(mainWin);
    S testUrl = qEnvironmentVariable("DAYNOTE_TEST_DAV");
    if (testUrl.startsWith("https://127.0.0.1:")) {
        auto perform = [&](S action, S file = "") {
            J result;
            QEventLoop loop;
            J job{{"action", action}, {"file", file}, {"url", testUrl}, {"user", "user"},
                  {"token", "token"}, {"password", "dummy test phrase"}};
            Cloud::start(job, [&](J response, S path) {
                result = response;
                if (action == "restore" && !response.contains("error"))
                    store.restore(path);
                loop.quit();
            });
            if (Cloud::active)
                loop.exec();
            if (result.contains("error"))
                throw str(result, "error");
            return result;
        };
        store.put(parse("云端验证", today()));
        perform("upload");
        auto files = perform("list")["files"].toArray();
        VERIFY(files.size() == 1);
        store.sql("DELETE FROM tasks");
        store.sql("DELETE FROM memos");
        perform("restore", files.first().toString());
        VERIFY(store.rows().size() == 1 && str(store.rows().first(), "title") == "云端验证");
        VERIFY(store.sql("SELECT 1 FROM memos WHERE title='旅行手账的灵感'").next());
        if (qEnvironmentVariableIsSet("DAYNOTE_TEST_PRIVATE_KEYRING")) {
            perform("save");
            set("cloud/url", testUrl);
            set("cloud/user", "user");
            set("cloud/auto", true);
            Cloud::daily();
            VERIFY(Cloud::active);
            QEventLoop loop;
            QObject::connect(Cloud::active, qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
                             &loop, &QEventLoop::quit);
            loop.exec();
            VERIFY(Cloud::value("last") == iso());
            Cloud::daily();
            VERIFY(!Cloud::active);
            VERIFY(perform("list")["files"].toArray().size() == 2);
            perform("forget");
        }
        VERIFY(!Cloud::active && !cfg->contains("cloud/password") && !cfg->contains("cloud/token"));
    }
    qInfo() << checks << "checks passed";
    return 0;
}
