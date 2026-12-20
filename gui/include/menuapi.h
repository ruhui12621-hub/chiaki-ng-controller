// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
#pragma once
#include <chiaki/controller.h>
#include <QLocalServer>
#include <QLocalSocket>
#include <QPointer>
#include <QTimer>
#include <QSaveFile>
#include <QFile>
#include <QUuid>
#include <QHash>
#include <functional>
#include <windows.h>

class MenuApi final : public QObject {
    QLocalServer server;
    QPointer<QLocalSocket> owner;
    QTimer tick;
    std::function<bool()> ready;
    std::function<void(uint32_t)> send;
    QString file;
    uint32_t mask = 0;
    int remaining = 0, duration = 0;
    bool held = false;
    quint64 generation = 0;

    static void reply(QLocalSocket *s, QByteArray result) {
        if(s && s->state() == QLocalSocket::ConnectedState) {
            s->write(result + '\n');
            s->disconnectFromServer();
        }
    }
    void finish(const QByteArray &result) {
        tick.stop();
        auto peer = owner;
        owner.clear();
        if(held) { held = false; send(0); }
        remaining = 0;
        reply(peer, result);
    }
    void step() {
        if(!owner || !ready()) { finish("OFFLINE"); return; }
        if(held) {
            held = false;
            send(0);
            if(--remaining == 0) finish("OK");
            else tick.start(95);
        } else {
            held = true;
            tick.start(duration);
            send(mask);
        }
    }
    void parse(QLocalSocket *s) {
        if(s->bytesAvailable()>96) return reply(s,"INVALID");
        if(!s->canReadLine()) return;
        const auto a = s->readLine().trimmed().split(' ');
        if(a.size()==1 && a[0]=="status")
            return reply(s,!ready() ? "OFFLINE" : owner ? "BUSY" : "READY");
        if(a.size()==1 && a[0]=="stop") { cancel(); return reply(s,"OK"); }
        if(!ready()) return reply(s,"OFFLINE");
        if(owner) return reply(s,"BUSY");
        static const QHash<QByteArray,uint32_t> keys{
            {"up",CHIAKI_CONTROLLER_BUTTON_DPAD_UP},{"down",CHIAKI_CONTROLLER_BUTTON_DPAD_DOWN},
            {"left",CHIAKI_CONTROLLER_BUTTON_DPAD_LEFT},{"right",CHIAKI_CONTROLLER_BUTTON_DPAD_RIGHT},
            {"cross",CHIAKI_CONTROLLER_BUTTON_CROSS},{"circle",CHIAKI_CONTROLLER_BUTTON_MOON},
            {"square",CHIAKI_CONTROLLER_BUTTON_BOX},{"triangle",CHIAKI_CONTROLLER_BUTTON_PYRAMID},
            {"l1",CHIAKI_CONTROLLER_BUTTON_L1},{"r1",CHIAKI_CONTROLLER_BUTTON_R1}
        };
        if(a.size()!=4 || a[0]!="press" || !keys.contains(a[1])) return reply(s,"INVALID");
        int ms=a[2].toInt(), n=a[3].toInt();
        if(ms<60 || ms>1500 || n<1 || n>50 || (ms+95)*n>12000 ||
           (n>1 && keys.value(a[1])<16)) return reply(s,"INVALID");
        owner=s; mask=keys.value(a[1]); duration=ms; remaining=n;
        step();
    }
public:
    MenuApi(std::function<bool()> available, std::function<void(uint32_t)> output)
        : ready(available), send(output) {
        tick.setSingleShot(true);
        tick.setTimerType(Qt::PreciseTimer);
        connect(&tick,&QTimer::timeout,this,[this]{step();});
        server.setSocketOptions(QLocalServer::UserAccessOption);
        connect(&server,&QLocalServer::newConnection,this,[this]{
            while(auto *s=server.nextPendingConnection()) {
                ULONG sid=0; DWORD here=0;
                if(!GetNamedPipeClientSessionId(reinterpret_cast<HANDLE>(s->socketDescriptor()),&sid)
                    || !ProcessIdToSessionId(GetCurrentProcessId(),&here) || sid!=here) {
                    s->abort(); s->deleteLater(); continue;
                }
                s->setReadBufferSize(100);
                const auto epoch=generation;
                connect(s,&QLocalSocket::disconnected,this,[this,s]{
                    if(owner==s) finish("CANCELLED");
                    s->deleteLater();
                });
                connect(s,&QLocalSocket::readyRead,this,[this,s,epoch]{
                    if(epoch!=generation || owner==s) s->abort();
                    else parse(s);
                });
                QTimer::singleShot(1500,s,[this,s]{if(owner!=s) s->abort();});
                parse(s);
            }
        });
    }
    void cancel() { ++generation; finish("CANCELLED"); }
    void stop() {
        server.close(); cancel();
        if(!file.isEmpty()) { QFile::remove(file); file.clear(); }
    }
    bool start(const QString &path) {
        stop();
        const auto name=QStringLiteral("ChiakiForge.Menu.")+QUuid::createUuid().toString(QUuid::Id128);
        if(!server.listen(name)) return false;
        QSaveFile f(path);
        if(!f.open(QIODevice::WriteOnly) || f.write(name.toLatin1())!=name.size() || !f.commit()) {
            server.close(); return false;
        }
        file=path;
        return true;
    }
    ~MenuApi() override {
        for(auto *socket: server.findChildren<QLocalSocket *>())
            socket->disconnect(this);
        stop();
    }
};
