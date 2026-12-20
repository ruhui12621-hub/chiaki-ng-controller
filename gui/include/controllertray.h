#pragma once

#include "sessionmanager.h"
#include "qmlmainwindow.h"
#include <QGuiApplication>
#include <QMenu>
#include "menuapi.h"
#include <QSystemTrayIcon>
#include <QTimer>
#include <memory>
#include <iterator>
#include <windows.h>
#include <QWinEventNotifier>
#include <QLocalServer>
#include <QLocalSocket>
#include <QFileInfo>
#include <QSet>
#include <QLockFile>
#include <QStandardPaths>
#include <QDir>

namespace {
using WinHandle = std::unique_ptr<void, decltype(&CloseHandle)>;

WinHandle openObs(DWORD pid)
{
    WinHandle process(OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid), CloseHandle);
    DWORD current = 0, owner = 0;
    wchar_t path[32768];
    DWORD size = static_cast<DWORD>(std::size(path));
    if (!process || !ProcessIdToSessionId(GetCurrentProcessId(), &current)
        || !ProcessIdToSessionId(pid, &owner) || current != owner
        || !QueryFullProcessImageNameW(process.get(), 0, path, &size)
        || WaitForSingleObject(process.get(), 0) != WAIT_TIMEOUT)
        return WinHandle(nullptr, CloseHandle);

    const auto name = QFileInfo(QString::fromWCharArray(path, int(size))).fileName().toLower();
    if (name != "obs64.exe" && name != "obs32.exe" && name != "obs.exe")
        process.reset();
    return process;
}

class ControllerTray final : public QObject
{
    SessionManager engine;
    std::unique_ptr<QmlMainWindow> window;
    bool pin_required = false;
    MenuApi menuApi{[this]{auto *s=engine.currentSession(); return s && s->IsConnected() && !pin_required;},
        [this](ChiakiControllerState state) {
            if(auto *s=engine.currentSession()) s->SetMenuState(state);
        }};
    QMenu menu;
    QSystemTrayIcon tray;
    QLocalServer owners;
    QSet<DWORD> active;
    QTimer grace;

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
            window.reset(new QmlMainWindow(engine));
            window->installEventFilter(this);
            window->show();
        } else if (window->windowState() == Qt::WindowMinimized) {
            window->showNormal();
        } else {
            window->setVisible(true);
        }
        window->raise();
        window->requestActivate();
        if (pin_required && engine.currentSession()) {
            pin_required = false;
            QTimer::singleShot(0, &engine, &SessionManager::sessionPinDialogRequested);
        }
    }

    bool watch(DWORD pid)
    {
        if (active.contains(pid))
            return true;
        auto process = openObs(pid);
        if (!process)
            return false;

        if (grace.isActive())
            engine.pauseObsDiscovery(false);
        grace.stop();
        active.insert(pid);
        auto *notifier = new QWinEventNotifier(process.release(), this);
        connect(notifier, &QObject::destroyed, [handle = notifier->handle()] { CloseHandle(handle); });
        connect(notifier, &QWinEventNotifier::activated, this, [this, notifier, pid] {
            notifier->setEnabled(false);
            notifier->deleteLater();
            active.remove(pid);
            if (active.isEmpty()) {
                engine.pauseObsDiscovery(true);
                grace.start(3000);
            }
        });
        return true;
    }

    void finish()
    {
        owners.close();
        engine.cancelObsConnection();
        if (!engine.connectedPS5()) {
            QCoreApplication::exit(0);
            return;
        }
        engine.requestStandby();
        connect(&engine, &SessionManager::sessionChanged, this, [](StreamSession *session) {
            if (!session)
                QCoreApplication::exit(0);
        });
        QTimer::singleShot(1200, this, [this] { engine.stopSession(false); });
        QTimer::singleShot(4500, this, [] { QCoreApplication::exit(0); });
    }

public:
    bool follow(DWORD pid, const QString &endpoint)
    {
        grace.setSingleShot(true);
        connect(&grace, &QTimer::timeout, this, &ControllerTray::finish);
        if (!watch(pid))
            return false;
        owners.setSocketOptions(QLocalServer::UserAccessOption);
        connect(&owners, &QLocalServer::newConnection, this, [this] {
            while (auto *peer = owners.nextPendingConnection()) {
                peer->setReadBufferSize(16);
                connect(peer, &QLocalSocket::disconnected, peer, &QObject::deleteLater);
                auto receive = [this, peer] {
                    if (!peer->canReadLine())
                        return;
                    if (watch(peer->readLine().trimmed().toUInt()))
                        peer->write("OK");
                    peer->disconnectFromServer();
                };
                connect(peer, &QLocalSocket::readyRead, this, receive);
                QTimer::singleShot(3000, peer, &QObject::deleteLater);
                receive();
            }
        });
        if (!owners.listen(endpoint))
            return false;

        tray.setToolTip(QStringLiteral("chiaki-ng · OBS"));
        connect(&engine, &SessionManager::obsRetriesExhausted, this, [this] {
            tray.showMessage(QStringLiteral("chiaki-ng"), QStringLiteral("连接 PS5 失败，请从托盘打开并手动重试。"));
        });
        engine.startObsConnection();
        return true;
    }

    explicit ControllerTray(Settings *settings, bool managed)
        : engine(settings, managed ? SessionManager::Mode::Managed : SessionManager::Mode::Tray), tray(QGuiApplication::windowIcon())
    {
        tray.setToolTip(QStringLiteral("chiaki-ng"));
        menu.addAction(QStringLiteral("打开 chiaki-ng"), this, &ControllerTray::openWindow);
        menu.addAction(QStringLiteral("退出 chiaki-ng"), this, [] { QCoreApplication::exit(0); });
        auto *api = menu.addAction(QStringLiteral("AI Menu API"));
        api->setCheckable(true);
        connect(api, &QAction::toggled, this, [this,api](bool on){
            if(!on) { menuApi.stop(); return; }
            auto path = QCoreApplication::applicationDirPath()+QStringLiteral("/menu.endpoint");
            if(!menuApi.start(path)) api->setChecked(false);
        });
        connect(&engine,&SessionManager::sessionChanged,this,[this](StreamSession *s){
            menuApi.cancel();
            if(s) connect(s,&StreamSession::ConnectedChanged,&menuApi,[this](bool online){
                if(!online) menuApi.cancel();
            });
        });
        api->setChecked(managed);
        tray.setContextMenu(&menu);
        connect(&tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
            if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick)
                openWindow();
        });
        connect(&engine, &SessionManager::sessionChanged, this, [this](StreamSession *session) {
            if (!session)
                pin_required = false;
        });
        connect(&engine, &SessionManager::sessionPinDialogRequested, this, [this] {
            if (!window || !window->isVisible()) {
                pin_required = !window;
                menuApi.cancel();
                tray.showMessage(QStringLiteral("chiaki-ng"), QStringLiteral("请点击托盘图标输入主机 PIN"));
            }
        });
        connect(&engine, &SessionManager::wakeupStartFailed, this, [this] {
            if (!window)
                engine.stopAutoConnect();
        });
        tray.show();
    }
};

int runControllerTray(QGuiApplication &app, Settings *settings, DWORD pid)
{
    DWORD session = 0;
    if (!ProcessIdToSessionId(GetCurrentProcessId(), &session))
        return 1;
    const QString endpoint = QStringLiteral("ChiakiForge.Owner.v1.%1").arg(session);
    QLockFile lock(QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation)).filePath(endpoint + ".lock"));
    lock.setStaleLockTime(0);
    if (!lock.tryLock()) {
        // A standalone instance deliberately has no owner endpoint.
        if (pid) {
            for (int attempt = 0; attempt < 20; ++attempt) {
                QLocalSocket peer;
                peer.connectToServer(endpoint);
                if (peer.waitForConnected(150)) {
                    peer.write(QByteArray::number(qulonglong(pid)) + '\n');
                    peer.flush();
                    if ((peer.bytesAvailable() || peer.waitForReadyRead(1500)) && peer.readAll() == "OK")
                        return 0;
                }
                QThread::msleep(100);
                if (lock.tryLock())
                    break;
            }
        }
        if (!lock.isLocked())
            return 0;
    }
    app.setQuitOnLastWindowClosed(false);
    ControllerTray controller(settings, pid != 0);
    if (pid && !controller.follow(pid, endpoint))
        return 1;
    return app.exec();
}
}
