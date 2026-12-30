#pragma once
namespace Cloud {
QProcess *active = nullptr;
S prefix = "cloud/";
S value(S k) { return opt(prefix + k).toString(); }
bool enabled(S k) { return opt(prefix + k).toBool(); }
J config() {
    return {{"url", value("url")}, {"user", value("user")}, {"prune", enabled("prune")}};
}
S now() { return DT::currentDateTime().toString("yyyy-MM-dd HH:mm"); }
void start(J job, std::function<void(J, S)> done) {
    if (active)
        throw S("已有云端操作正在进行");
    QFile worker(":/cloud.py");
    if (!worker.open(QIODevice::ReadOnly))
        throw S("未找到云端备份组件");
    auto temp = std::make_shared<QTemporaryDir>(dir + "/.cloud-XXXXXX");
    if (!temp->isValid())
        throw S("无法创建临时目录");
    S path = temp->filePath("snapshot.db");
    job["path"] = path;
    if (str(job, "action") == "upload") {
        if (value("device").isEmpty())
            set(prefix + "device", uid().remove('-'));
        job["device"] = value("device");
        store.backup(path);
    }
    auto p = new QProcess(qApp);
    active = p;
    p->setStandardErrorFile(QProcess::nullDevice());
    auto finish = [p, temp, done, path] {
        if (active != p)
            return;
        active = nullptr;
        p->deleteLater();
        auto output = QJsonDocument::fromJson(p->readAllStandardOutput());
        J result = output.object();
        if (p->exitStatus() != QProcess::NormalExit || p->exitCode() || !output.isObject())
            result = J{{"error", p->property("timeout").toBool() ? "操作超时，请稍后重试" :
                        "备份组件异常，请检查 Python 3、PyNaCl、defusedxml 和系统密钥环"}};
        done(result, path);
    };
    QObject::connect(p, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), p, finish);
    QObject::connect(p, &QProcess::errorOccurred, p, [finish](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            finish();
    });
    QTimer::singleShot(180000, p, [p] {
        if (p->state() != QProcess::NotRunning) {
            p->setProperty("timeout", true);
            p->kill();
        }
    });
    p->start("/usr/bin/python3", {"-I", "-c", S::fromUtf8(worker.readAll())});
    p->write(QJsonDocument(job).toJson(QJsonDocument::Compact));
    p->closeWriteChannel();
}
S uploadStatus(J result) {
    if (result.contains("error"))
        return "备份失败 · " + str(result, "error");
    return result.contains("warning") ? str(result, "warning") : "备份已上传并校验";
}
void record(J result) {
    set(prefix + "status", now() + "  " + uploadStatus(result));
    if (!result.contains("error"))
        set(prefix + "last", iso());
}
void daily() {
    if (!enabled("auto") || value("last") == iso())
        return;
    if (active) {
        QTimer::singleShot(60000, qApp, daily);
        return;
    }
    J job = config();
    job["action"] = "upload";
    try {
        start(job, [](J result, S) { record(result); });
    } catch (S) {
        record({{"error", "无法创建本机快照"}});
    }
}
void settings(QWidget *parent) {
    if (active) {
        QMessageBox::information(parent, "云端备份", "后台备份正在进行，请稍后再试。");
        return;
    }
    QDialog dlg(parent);
    dlg.setWindowTitle("日笺 · 云端备份");
    dlg.setMinimumWidth(490);
    QVBoxLayout box(&dlg);
    box.setContentsMargins(20, 18, 20, 18);
    box.setSpacing(9);
    box.addWidget(label("WebDAV 云端备份", "big"));
    box.addWidget(label("仅上传加密后的数据库。请自行保管口令，遗失后无法恢复。", "muted"));
    auto form = new QFormLayout;
    box.addLayout(form);
    QLineEdit url(value("url")), user(value("user")), token, pass, confirm;
    url.setPlaceholderText("https://网盘地址/已有的备份目录/");
    token.setPlaceholderText("网盘应用密码");
    pass.setPlaceholderText("独立口令，至少 12 个字符");
    confirm.setPlaceholderText("再次输入新口令");
    for (auto e : {&token, &pass, &confirm})
        e->setEchoMode(QLineEdit::Password);
    form->addRow("目录地址", &url);
    form->addRow("网盘账号", &user);
    form->addRow("应用密码", &token);
    form->addRow("备份口令", &pass);
    form->addRow("确认口令", &confirm);
    box.addWidget(label("点「保存配置」存入系统密钥环。同一地址和账号可留空沿用密码。", "muted"));
    QCheckBox automatic("每天首次启动或跨日时自动备份"), prune("上传校验成功后，仅保留本机最近 30 份云备份");
    automatic.setChecked(enabled("auto"));
    prune.setChecked(enabled("prune"));
    box.addWidget(&automatic);
    box.addWidget(&prune);
    auto status = label(value("status").isEmpty() ? "尚未备份，先测试连接或手动上传。" : value("status"), "muted");
    status->setWordWrap(true);
    box.addWidget(status);
    QComboBox history;
    history.setPlaceholderText("测试连接后可选择历史版本");
    history.setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    box.addWidget(&history);
    auto actions = line(&box);
    auto bottom = line(&box);
    auto restore = new QPushButton("恢复所选版本");
    restore->setAutoDefault(false);
    restore->setEnabled(false);
    auto clearList = [&] {
        history.clear();
        restore->setEnabled(false);
    };
    for (auto field : {&url, &user})
        QObject::connect(field, &QLineEdit::textChanged, &dlg, clearList);
    auto execute = [&](S action) {
        S address = url.text().trimmed(), account = user.text().trimmed();
        if (action == "restore") {
            if (history.currentData().toString().isEmpty() ||
                QMessageBox::question(&dlg, "恢复云备份",
                    "将用所选版本替换全部待办、重复规则和备忘录。恢复前会保留本机副本。继续吗？",
                    QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
                return;
        }
        if ((action == "save" || action == "upload") && pass.text() != confirm.text()) {
            status->setText("两次备份口令不一致");
            return;
        }
        if (action == "forget") {
            if (QMessageBox::question(&dlg, "清除配置", "关闭自动备份并移除已保存的凭据？云端文件会保留。",
                                      QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
                return;
            address = value("url");
            account = value("user");
        }
        if (action == "save" && !automatic.isChecked() && enabled("auto")) {
            set(prefix + "auto", false);
            cfg->sync();
        }
        J job{{"url", address}, {"user", account}, {"token", token.text()}, {"password", pass.text()},
              {"action", action}, {"file", history.currentData().toString()}, {"prune", prune.isChecked()}};
        QPointer<QDialog> guard(&dlg);
        start(job, [&, guard, action, address, account](J result, S path) {
            if (!guard)
                return;
            dlg.setEnabled(true);
            if (result.contains("error")) {
                if (action == "list")
                    clearList();
                status->setText(str(result, "error"));
                return;
            }
            if (action == "list") {
                clearList();
                for (auto item : result["files"].toArray()) {
                    S name = item.toString();
                    DT dt = DT::fromString(name.mid(8, 15), "yyyyMMdd'T'hhmmss");
                    dt.setTimeSpec(Qt::UTC);
                    history.addItem(dt.toLocalTime().toString("yyyy-MM-dd HH:mm:ss") + "  ·  " +
                                    name.mid(25, 6) + " / " + name.mid(58, 6), name);
                }
                restore->setEnabled(history.count() > 0);
                if (history.count())
                    history.setCurrentIndex(0);
                status->setText(S("连接成功，找到 %1 份备份").arg(history.count()));
            } else if (action == "upload") {
                if (address == value("url") && account == value("user"))
                    record(result);
                status->setText(now() + "  " + uploadStatus(result));
                clearList();
            } else if (action == "restore") {
                try {
                    store.restore(path);
                } catch (S) {
                    status->setText("恢复失败，请检查数据库格式和本机剩余空间");
                    return;
                }
                notes[""]->reloadMemo();
                undoTask = {};
                changed();
                status->setText("恢复完成，原数据已另存为本机副本");
            } else {
                token.clear();
                pass.clear();
                confirm.clear();
                if (action == "forget") {
                    for (S key : {"url", "user", "status", "last", "auto", "prune"})
                        cfg->remove(prefix + key);
                    url.clear();
                    user.clear();
                    automatic.setChecked(false);
                    prune.setChecked(false);
                    status->setText("已清除配置");
                } else {
                    if (address != value("url") || account != value("user")) {
                        cfg->remove(prefix + "last");
                        cfg->remove(prefix + "status");
                    }
                    set(prefix + "url", address);
                    set(prefix + "user", account);
                    set(prefix + "auto", automatic.isChecked());
                    set(prefix + "prune", prune.isChecked());
                    status->setText("配置已保存");
                }
                cfg->sync();
            }
        });
        status->setText("正在处理，请稍候…");
        dlg.setEnabled(false);
    };
    actions->addWidget(btn("测试连接 / 刷新", [&] { execute("list"); }));
    actions->addWidget(btn("立即备份", [&] { execute("upload"); }, "primary"));
    actions->addWidget(restore);
    QObject::connect(restore, &QPushButton::clicked, &dlg, [&] { execute("restore"); });
    bottom->addWidget(btn("清除配置", [&] { execute("forget"); }));
    bottom->addStretch();
    bottom->addWidget(btn("关闭", [&] { dlg.reject(); }));
    bottom->addWidget(btn("保存配置", [&] { execute("save"); }, "primary"));
    dlg.exec();
}
} // namespace Cloud
