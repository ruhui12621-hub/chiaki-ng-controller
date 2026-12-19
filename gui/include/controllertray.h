#pragma once

#include "qmlbackend.h"
#include <QMenu>
#include <QSystemTrayIcon>
#include <QTimer>
#include <memory>
#include <windows.h>
#include <tlhelp32.h>

namespace {
enum class ObsState { Unknown, Running, Absent };

ObsState queryObs()
{
    DWORD desktop;
    if (!ProcessIdToSessionId(GetCurrentProcessId(), &desktop))
        return ObsState::Unknown;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE)
        return ObsState::Unknown;
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    ObsState result = ObsState::Absent;
    BOOL more = Process32FirstW(snapshot, &entry);
    while (more) {
        if (!_wcsicmp(entry.szExeFile, L"obs64.exe") || !_wcsicmp(entry.szExeFile, L"obs32.exe")
            || !_wcsicmp(entry.szExeFile, L"obs.exe")) {
            DWORD id;
            if (!ProcessIdToSessionId(entry.th32ProcessID, &id))
                result = ObsState::Unknown;
            else if (id == desktop) {
                result = ObsState::Running;
                break;
            }
        }
        more = Process32NextW(snapshot, &entry);
    }
    if (!more && GetLastError() != ERROR_NO_MORE_FILES)
        result = ObsState::Unknown;
    CloseHandle(snapshot);
    return result;
}

class ControllerTray final : public QObject
{
    Settings *settings;
    QmlBackend backend;
    std::unique_ptr<QmlMainWindow> window;
    QMenu menu;
    QSystemTrayIcon tray;
    QTimer poll;
    bool seen = false;
    bool pending = false;
    bool pin_required = false;
    int missing = 0;
    int searches = 0;

    bool eventFilter(QObject *object, QEvent *event) override
    {
        if (object == window.get() && event->type() == QEvent::Close) {
            event->ignore();
            window->hide();
            return true;
        }
        return false;
    }

    void openWindow()
    {
        if (!window) {
            window.reset(new QmlMainWindow(settings, false, &backend));
            window->installEventFilter(this);
            window->show();
        } else if (window->windowState() == Qt::WindowMinimized) {
            window->showNormal();
        } else {
            window->setVisible(true);
        }
        window->raise();
        window->requestActivate();
        if (pin_required && backend.qmlSession()) {
            pin_required = false;
            QTimer::singleShot(0, &backend, &QmlBackend::sessionPinDialogRequested);
        }
    }

    void checkObs()
    {
        switch (queryObs()) {
        case ObsState::Unknown:
            missing = 0;
            return;
        case ObsState::Running:
            missing = 0;
            if (!seen) {
                seen = true;
                pending = true;
                tray.setToolTip(QStringLiteral("chiaki-ng · OBS"));
            }
            // Discovery can take several seconds. Prefer LAN over manual/PSN.
            if (pending && backend.tryLastPS5(++searches >= 6))
                pending = false;
            return;
        case ObsState::Absent:
            if (!seen || ++missing < 3)
                return;
            poll.stop();
            if (!backend.connectedPS5()) {
                QCoreApplication::exit(0);
                return;
            }
            // Let the control thread transmit standby before stopping the session.
            backend.qmlSession()->GoToBed();
            connect(&backend, &QmlBackend::sessionChanged, this, [](StreamSession *session) {
                if (!session)
                    QCoreApplication::exit(0);
            });
            QTimer::singleShot(1200, this, [this] { backend.stopSession(false); });
            QTimer::singleShot(4500, this, [] { QCoreApplication::exit(0); });
            return;
        }
    }

public:
    explicit ControllerTray(Settings *settings)
        : settings(settings), backend(settings, nullptr), tray(QGuiApplication::windowIcon())
    {
        tray.setToolTip(QStringLiteral("chiaki-ng · 等待 OBS"));
        menu.addAction(QStringLiteral("打开 chiaki-ng"), this, &ControllerTray::openWindow);
        menu.addAction(QStringLiteral("退出 chiaki-ng"), this, [] { QCoreApplication::exit(0); });
        tray.setContextMenu(&menu);
        connect(&tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
            if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick)
                openWindow();
        });
        connect(&backend, &QmlBackend::sessionChanged, this, [this](StreamSession *session) {
            if (session)
                pending = false;
            else
                pin_required = false;
        });
        connect(&backend, &QmlBackend::sessionPinDialogRequested, this, [this] {
            if (!window) {
                pin_required = true;
                tray.showMessage(QStringLiteral("chiaki-ng"), QStringLiteral("请点击托盘图标输入主机 PIN"));
            }
        });
        connect(&backend, &QmlBackend::wakeupStartFailed, this, [this] {
            if (!window)
                backend.stopAutoConnect();
        });
        connect(&poll, &QTimer::timeout, this, &ControllerTray::checkObs);
        tray.show();
        poll.start(1000);
        checkObs();
    }
};
}
