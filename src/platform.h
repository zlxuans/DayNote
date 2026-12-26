#pragma once
#include <unistd.h>
#include <sys/timerfd.h>
#include <sys/stat.h>
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/keysym.h>
#undef None
#undef Status
#undef Bool
#undef KeyPress
#undef KeyRelease
#undef FocusIn
#undef FocusOut
#undef FontChange
#undef Unsorted
#undef CursorShape
Display *xd = nullptr;
bool grabError = false;
int onXError(Display *, XErrorEvent *) {
    grabError = true;
    return 0;
}
struct Keys {
    QMap<QPair<int, int>, int> map;
    QStringList bind(QStringList combos, std::function<void(int)> fn) {
        if (!xd)
            return {};
        auto root = DefaultRootWindow(xd);
        XUngrabKey(xd, AnyKey, AnyModifier, root);
        map.clear();
        static QSocketNotifier *watch = nullptr;
        if (!watch) {
            watch = new QSocketNotifier(ConnectionNumber(xd), QSocketNotifier::Read, qApp);
            QObject::connect(watch, &QSocketNotifier::activated, qApp, [=] {
                while (XPending(xd)) {
                    XEvent e;
                    XNextEvent(xd, &e);
                    if (e.type == 2) {
                        auto pair =
                            qMakePair(int(e.xkey.keycode), int(e.xkey.state & ~(LockMask | Mod2Mask)));
                        if (map.contains(pair))
                            fn(map[pair]);
                    }
                }
            });
        }
        auto old = XSetErrorHandler(onXError);
        QStringList bad;
        for (int i = 0; i < combos.size(); ++i) {
            S s = combos[i];
            if (s.isEmpty())
                continue;
            int k = QKeySequence(s)[0],
                mod = ((k & Qt::CTRL) ? ControlMask : 0) | ((k & Qt::ALT) ? Mod1Mask : 0) |
                      ((k & Qt::SHIFT) ? ShiftMask : 0) | ((k & Qt::META) ? Mod4Mask : 0);
            int sym = k & ~Qt::KeyboardModifierMask;
            if (sym >= Qt::Key_F1 && sym <= Qt::Key_F12)
                sym = XK_F1 + sym - Qt::Key_F1;
            int code = XKeysymToKeycode(xd, sym);
            if (!mod || !code || map.contains({code, mod})) {
                bad << s;
                continue;
            }
            grabError = false;
            for (int mask : {0, LockMask, Mod2Mask, LockMask | Mod2Mask})
                XGrabKey(xd, code, mod | mask, root, False, GrabModeAsync, GrabModeAsync);
            XSync(xd, False);
            if (grabError) {
                bad << s;
                for (int mask : {0, LockMask, Mod2Mask, LockMask | Mod2Mask})
                    XUngrabKey(xd, code, mod | mask, root);
            } else
                map[{code, mod}] = i;
        }
        XSetErrorHandler(old);
        XFlush(xd);
        return bad;
    }
} keys;
void desktop(QWidget *w, bool all) {
    if (!xd)
        return;
    XEvent e{};
    e.xclient.type = ClientMessage;
    e.xclient.display = xd;
    e.xclient.window = w->winId();
    e.xclient.message_type = XInternAtom(xd, "_NET_WM_DESKTOP", False);
    e.xclient.format = 32;
    unsigned long desk = 0xffffffff;
    if (!all) {
        Atom type;
        int format;
        unsigned long n, left;
        unsigned char *data = nullptr;
        XGetWindowProperty(xd, DefaultRootWindow(xd), XInternAtom(xd, "_NET_CURRENT_DESKTOP", False), 0,
                           1, False, XA_CARDINAL, &type, &format, &n, &left, &data);
        desk = data && n ? *(unsigned long *)data : 0;
        if (data)
            XFree(data);
    }
    e.xclient.data.l[0] = desk;
    e.xclient.data.l[1] = 1;
    XSendEvent(xd, DefaultRootWindow(xd), False, SubstructureNotifyMask | SubstructureRedirectMask, &e);
    XFlush(xd);
}
struct Alarm {
    int fd = timerfd_create(CLOCK_REALTIME, TFD_NONBLOCK | TFD_CLOEXEC);
    void init(std::function<void()> f) {
        auto n = new QSocketNotifier(fd, QSocketNotifier::Read, qApp);
        QObject::connect(n, &QSocketNotifier::activated, qApp, [=] {
            uint64_t count;
            auto result = ::read(fd, &count, sizeof count);
            Q_UNUSED(result);
            f();
        });
    }
    void arm(DT target) {
        itimerspec ts{};
        ts.it_value.tv_sec = target.toSecsSinceEpoch();
        timerfd_settime(fd, TFD_TIMER_ABSTIME | TFD_TIMER_CANCEL_ON_SET, &ts, nullptr);
    }
} alarmClock;
