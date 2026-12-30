<p align="center"><img src="assets/daynote.svg" alt="日笺图标" width="88"></p>
<h1 align="center">日笺 DayNote</h1>
<p align="center">在月历里安排每一天，把今天要做的事贴在桌面上。</p>
<p align="center">
  <a href="https://github.com/zlxuans/DayNote/releases/latest">下载最新版</a> ·
  <a href="docs/WebDAV.md">WebDAV 备份指南</a> ·
  <a href="https://github.com/zlxuans/DayNote/issues/new?template=platform.yml">申请其他版本</a> ·
  <a href="https://github.com/zlxuans/DayNote/issues">反馈问题</a> ·
  <a href="LICENSE">MIT 开源许可</a>
</p>

日笺是一款免费开源的 Linux 桌面日历、待办清单和便签应用。无需注册，离线可用。你可以在月历上安排任务，把重要事项单独贴出来，在桌面上直接勾选完成。日历和便签会同步更新。

**当前发行版面向 Ubuntu 22.04 LTS（amd64）、GNOME 42 和 X11。** 使用其他系统、发行版或架构？欢迎[提交适配请求](https://github.com/zlxuans/DayNote/issues/new?template=platform.yml)。我们会根据需求安排后续版本开发。已有相同请求时，也可以在对应 Issue 下补充使用场景或点 👍。

![日笺浅色主界面，左侧导航、中间月历和右侧当天清单](docs/images/main.png)

## 三步开始使用

1. 从 [GitHub Releases](https://github.com/zlxuans/DayNote/releases/latest) 下载适合系统的 `.deb` 包。在下载目录打开终端，安装 v1.2.0 可执行以下命令。

   ```bash
   sudo apt install ./daynote_1.2.0_amd64.deb
   ```

2. 从应用菜单打开「日笺 DayNote」，按 `Ctrl + Alt + N` 输入 `明天下午3点开组会 #科研 !高`。确认识别出的日期、时间、标签和优先级后保存。
3. 点击任务旁的 **⋯ → 单独贴到桌面**，拖动标题栏移动便签，拖动边角调整大小。关闭主窗口后，便签和提醒继续运行。

想自己编译或只安装到当前用户目录？请看[源码安装说明](#安装开发和验证)。

## 桌面便签与快速添加

| 今日清单 | 新建待办 |
| :---: | :---: |
| <img src="docs/images/note.png" width="300" alt="奶油黄桌面便签，包含逾期任务和今日进度"> | <img src="docs/images/edit.png" width="405" alt="可设置时间、重复规则、提醒与子任务的编辑器"> |
| 双击顶栏收起为迷你模式，支持置顶、锁定和调节透明度。 | 支持中文时间识别、重复任务和一级子任务。 |

### 分条备忘录

在今日便签底部展开「备忘录」，随手记下几句话或几段文字。点「完成」后，新记录会排在列表末尾。备忘录跨天保留，不计入待办进度。

| 只显示标题，点击查看全文 | 标题可留空，默认使用正文首行 |
| :---: | :---: |
| <img src="docs/images/memo.png" width="300" alt="今日便签底部的两条备忘录"> | <img src="docs/images/memo-editor.png" width="398" alt="输入标题和多段正文后点击完成"> |

<details>
<summary>查看深色模式</summary>

![深色模式下的日历和任务列表](docs/images/dark.png)

</details>

截图使用示例任务。首次打开时清单为空。

## 轻量、本地运行

日笺采用 C++17、Qt 5 Widgets、SQLite 和 ICU。提醒按下一个时间点唤醒，空闲时无需定时轮询。日历与清单无需 Python，使用云端备份时才会启动一次性 Python 进程。

v1.0.0 在一台 Ubuntu 22.04 电脑上，锁屏、空清单、仅保留今日便签的 30 秒采样中，进程 RSS 约 49.2 MiB，按共享比例分摊后的 PSS 约 26.8 MiB，未测到新增 CPU 计时。实际占用随使用情况变化。详见[性能与测试记录](验证记录.md)。

## 打开与退出

使用用户安装脚本后，如果 GNOME Dock 仍显示灰色齿轮，可运行 `touch "$HOME/.local/share/icons/hicolor"` 刷新图标。v1.1.1 的安装和卸载脚本已自动执行此操作。

从应用菜单打开「日笺 DayNote」。主窗口关闭后仍可使用便签、快捷键和提醒。点击顶栏计数图标可快速添加、隐藏、找回便签或退出。若系统暂时没有托盘，可运行 `~/.local/bin/daynote --quit` 退出用户版。开机自启只显示便签，在设置中可关闭。

| 默认快捷键 | 操作 |
| --- | --- |
| Ctrl + Alt + N | 快速添加 |
| Ctrl + Alt + C | 打开日历 |
| Ctrl + Alt + H | 显示或隐藏全部便签 |

设置中可修改、清除单组快捷键。推荐使用修饰键加英文字母。已被其他程序占用的组合会提示冲突。X11 功能不保证可用于 Wayland。

## 日历和待办

- 点击月历日期，右侧显示当天清单。月历数字为任务总数，短条为完成比例。今天清单额外包含逾期项，因此进度可能与月历不同。侧栏可进入近七天、重要、标签、统计、已完成和回收站。窄窗口用左上角菜单切换。
- 新建时可输入「明天下午3点开组会 #科研 !高」「每天晚上8点跑步」「周五提交论文 !高」。支持一个标签，周几默认取今天或下一次相应星期。时间识别采用本地规则，保存前核对标题预览和各字段。要保留原文可关闭识别并手动调整。
- 子任务一行一项。勾选所有子项会完成父任务。勾选后约 5 秒内可以撤销。双击标题改名，拖动行调整同组顺序。右键或 ⋯ 打开完整编辑、移到今天或明天、单独贴出、删除。回收站中右键恢复单次任务。
- 重复任务按日期生成独立实例，默认预生成未来 42 天，浏览较远月份时继续生成。支持每天、每周、每月、每年、工作日及每隔若干天。短月使用月末，后续月份按原始日期计算。修改系列会影响相应范围的实例，建议批量改动前手动备份。结束系列后从回收站恢复单项不会重新启用整条规则。
- 支持标题、备注和标签搜索，输入后按回车。完成统计按实际勾选日统计，今日完成率按今天安排的任务统计。
- 提醒依赖日笺运行。普通提醒走 GNOME 通知中心，系统关闭横幅时可能不弹出。重要提醒使用应用弹窗，可推迟 10 分钟。静默提醒只高亮。休眠后合并处理已过时间的事项。退出后下次启动会处理尚未提醒的定时任务。

## 操作便签

- 点击今日便签底部的「▸ 备忘录」展开，点击「＋ 写备忘录」，输入一段或多段文字，点「完成」追加到列表底部。标题可选，留空取正文首行。点击标题查看、修改或删除单条记录。取消会放弃未保存的修改。再次点击即可折叠。内容跨天保留，不计入任务、进度或提醒。数据库备份包含备忘录，恢复旧版无备忘录的备份时保留当前文字。

- 拖动顶栏移动，拖边或角缩放。Shift 暂停 12 像素边缘吸附。双击顶栏切换迷你模式，双击空白处新增。Ctrl 加滚轮调整字号。
- 悬停顶栏后点菱形切换置顶，右上角菜单可锁定、设置尺寸、颜色、透明度及工作区。解除锁定后才能改尺寸。默认背景为 92% 不透明奶油黄。
- 默认处于普通窗口下方。GNOME「显示桌面」可能隐藏工具窗口。可以用快捷键或设置中的「找回全部便签」重新定位。全屏应用可盖住置顶窗口。
- 独立便签和原任务共用一条记录。完成后自动隐藏，关闭仅取消独立展示。显示器断开时回退到主屏，未手动移动时重连可恢复原位置。

## WebDAV 云端备份

**[查看 WebDAV 备份指南](docs/WebDAV.md)** · 坚果云配置示例、首次备份、自动清理、换机恢复与故障排查。

云备份默认关闭。在「设置 → 数据与备份 → 云端备份」中配置。需要支持 HTTPS、Basic 认证、PROPFIND、PUT 和 GET 的 WebDAV 服务。请先在网盘创建专用目录，填写其最终地址（例如 `https://example.org/dav/DayNote/`）、账号和网盘生成的应用密码。客户端校验证书并拒绝重定向。

1. 点击「测试连接 / 刷新」检查目录读取权限。另设一个至少 12 个字符的独立备份口令，输入两次并妥善保管。**丢失口令将无法解密，修改口令不会重新加密历史文件。**
2. 点击「立即备份」生成本机数据库快照，先加密再上传，回读比对通过才算成功。手动操作不要求保存配置。单份数据库上限 64 MiB，备份包括待办、重复规则和备忘录，不包括设置和凭据。
3. 若需要每天自动备份，勾选后点击「保存配置」。账号和目录保存在本机 settings.ini，应用密码与口令存入 GNOME 系统密钥环。只保存一组配置，切换账号或目录会替换原凭据。启动或跨日后执行，已成功备份的当天跳过。失败可在云端备份页查看并手动重试。「清除配置」移除凭据并关闭自动备份，保留云端文件。
4. 恢复时刷新列表，选择本地时间显示的历史版本，填写当时的备份口令，点击「恢复所选版本」。确认后在本机解密并校验，恢复前保留当前数据库副本。云端版本不会自动合并。
5. 默认不删除历史文件。可选只保留本机最近 30 份，启用后每次上传校验成功会尝试删除本机更早的版本，需要 DELETE 权限。请勿在不同设备间复制 settings.ini 中的设备标识。

云端文件使用 [PyNaCl Aead](https://pynacl.readthedocs.io/en/latest/secret/)（XChaCha20-Poly1305）和 [Argon2id](https://doc.libsodium.org/password_hashing/default_phf)（64 MiB、2 次迭代），每份单独生成盐和随机 nonce。文件名含 UTC 时间和随机设备标识，网盘仍可见大小。原始数据库、本机快照和原有本地备份保持明文。

## 数据和备份

用户数据默认位于 `~/.local/share/daynote/`，含 daynote.db、settings.ini、backups/。数据以当前用户权限在本机明文保存。设置中可打开目录、备份和恢复数据库。每天首次启动或跨日时备份，自动备份和回收站保留 30 天。恢复会替换任务、重复规则和备忘录（恢复 v1.0.0 备份会保留当前备忘录），原数据库另存为 before-*.db。恢复前副本和自行导出的文件需自行保管。外观和窗口位置保存在 settings.ini，数据库恢复不影响它们。

JSON、CSV、ICS 导出已生成的未删除实例。ICS 读入常规 VEVENT 和 VTODO 的日期、时间、标题、备注，按 UID 跳过重复导入。仅交换单次实例，忽略外部 RRULE、附件和提醒。完整迁移请用数据库备份。

农历使用 ICU。放假与补班数据依据国务院办公厅 [2026 年通知](https://www.beijing.gov.cn/cs/gncs/zcwj/202603/t20260327_4568275.html) 和 [2027 年通知](https://chinajob.mohrss.gov.cn/h5/c/2026-11-09/635850.shtml)。其余年份暂按周一至周五。更新可参照 assets/days.txt 在数据目录添加 days.txt，每行写年份、MMDD-MMDD节名、补班日期 MMDD，用空格分开。重启后按全年覆盖，已生成的实例不会自动改期。

## 安装、开发和验证

当前用户安装和系统安装任选一种。用户版执行 `./install.sh`，卸载执行 `./uninstall.sh`，会保留个人数据。系统安装可使用 dist 下的 deb 包，首次运行自动创建当前用户的自启项。移除系统包前建议在设置中关闭自启。

在 Ubuntu 22.04 上编译需 build-essential、pkg-config、qtbase5-dev、qtbase5-dev-tools、libx11-dev、libicu-dev、libglib2.0-dev。运行还需要 libqt5sql5-sqlite、libqt5svg5 和 GNOME 设置架构。云端备份另需 python3、python3-nacl（至少 1.5）、python3-defusedxml、python3-gi、gir1.2-secret-1，保存凭据需要可用的系统密钥环。安装包以 ICU 70 为目标。执行以下命令：

```sh
make
make test
make deb
```

构建后在 Ubuntu 上执行 `tests/cloud-keyring.sh`，用临时密钥环、独立会话总线和本机 HTTPS 服务测试云备份。测试还需要 openssl、dbus-run-session 和 gnome-keyring-daemon。

make test 使用临时数据和无头窗口，生成 build/main.png、dark.png、note.png、edit.png。X11 桌面下可在退出日笺后运行 `dbus-run-session -- /usr/bin/python3 tests/integration.py`，通过私有总线模拟延迟注册的托盘与通知服务，依赖 python3-dbus 和 python3-gi。性能采样可用 `python3 tests/idle.py 进程号 30`。进程上下文切换数不能直接等同于定时器唤醒数。

主要源码在 src/。model.h 处理存储与日期，platform.h 负责 X11 和单次计时器，ui.h、window.h、list.h、note.h 实现界面，runtime.h 管理进程和提醒，transfer.h 处理文件交换，tests.h 包含隔离测试。

## 开源与反馈

日笺以 [MIT 许可证](LICENSE) 免费开源，欢迎使用、修改、分发和贡献代码。第三方依赖遵循各自的许可证。

- [申请其他版本](https://github.com/zlxuans/DayNote/issues/new?template=platform.yml) 时请注明操作系统、版本、架构和需要的功能。
- [报告问题](https://github.com/zlxuans/DayNote/issues/new) 时请附上日笺版本、复现步骤和预期结果。截图前请遮挡个人信息，请勿上传真实任务数据库。
