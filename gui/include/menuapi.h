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
    std::function<void(ChiakiControllerState)> send;
    QString file;
    uint32_t mask = 0;
    int remaining = 0, duration = 0;
    bool held = false, driving = false;
    static ChiakiControllerState neutral() {
        ChiakiControllerState state{};
        chiaki_controller_state_set_idle(&state);
        return state;
    }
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
        if(held) { held = false; send(neutral()); }
        remaining = 0;
        driving = false;
        reply(peer, result);
    }
    void step() {
        if(!owner || !ready()) { finish("OFFLINE"); return; }
        if(driving) return finish("TIMEOUT");
        if(held) {
            held = false;
            send(neutral());
            if(--remaining == 0) finish("OK");
            else tick.start(95);
        } else {
            held = true;
            tick.start(duration);
            auto state = neutral();
            state.buttons = mask;
            send(state);
        }
    }
    void invalid(QLocalSocket *s) {
        if(owner == s) finish("INVALID");
        else reply(s, "INVALID");
    }
    void parse(QLocalSocket *s) {
        if(s->bytesAvailable()>96) return invalid(s);
        if(!s->canReadLine()) return;
        const auto a = s->readLine().trimmed().split(' ');
        // One request per acknowledgement. Only the live owner can refresh its lease.
        if(s->bytesAvailable() || (owner == s && (!driving || a[0] != "drive")))
            return invalid(s);
        if(a.size()==1 && a[0]=="status")
            return reply(s,!ready() ? "OFFLINE" : owner ? "BUSY" : "READY");
        if(a.size()==1 && a[0]=="stop") { cancel(); return reply(s,"OK"); }
        if(!ready()) {
            if(owner == s) return finish("OFFLINE");
            return reply(s,"OFFLINE");
        }
        if(owner && owner != s) return reply(s,"BUSY");
        static const QHash<QByteArray,uint32_t> keys{
            {"up",CHIAKI_CONTROLLER_BUTTON_DPAD_UP},{"down",CHIAKI_CONTROLLER_BUTTON_DPAD_DOWN},
            {"left",CHIAKI_CONTROLLER_BUTTON_DPAD_LEFT},{"right",CHIAKI_CONTROLLER_BUTTON_DPAD_RIGHT},
            {"cross",CHIAKI_CONTROLLER_BUTTON_CROSS},{"circle",CHIAKI_CONTROLLER_BUTTON_MOON},
            {"square",CHIAKI_CONTROLLER_BUTTON_BOX},{"triangle",CHIAKI_CONTROLLER_BUTTON_PYRAMID},
            {"l1",CHIAKI_CONTROLLER_BUTTON_L1},{"r1",CHIAKI_CONTROLLER_BUTTON_R1},
            {"options",CHIAKI_CONTROLLER_BUTTON_OPTIONS}
        };
        if(a[0] == "drive") {
            if(a.size() != 5 && a.size() != 6) return invalid(s);
            int values[4];
            for(int i = 0; i < 4; ++i) {
                bool ok = false;
                values[i] = a[i+1].toInt(&ok);
                if(!ok || QByteArray::number(values[i]) != a[i+1]) return invalid(s);
            }
            const auto [steer, throttle, brake, lease] = values;
            if(steer < -32768 || steer > 32767 || throttle < 0 || throttle > 255 ||
               brake < 0 || brake > 255 || lease < 50 || lease > 500) return invalid(s);
            uint32_t btn_mask = 0;
            if(a.size() == 6) {
                if(!keys.contains(a[5]) || a[5] == "options") return invalid(s);
                btn_mask = keys.value(a[5]);
            }
            auto state = neutral();
            state.left_x = steer;
            state.r2_state = throttle;
            state.l2_state = brake;
            state.buttons = btn_mask;
            owner = s;
            driving = held = true;
            tick.start(lease);
            send(state);
            if(owner == s) s->write("OK\n");
            return;
        }
        if(a.size()!=4 || a[0]!="press" || !keys.contains(a[1])) return reply(s,"INVALID");
        int ms=a[2].toInt(), n=a[3].toInt();
        if(ms<60 || ms>1500 || n<1 || n>50 || (ms+95)*n>12000 ||
           (n>1 && (keys.value(a[1])<16 || a[1]=="options"))) return reply(s,"INVALID");
        owner=s; mask=keys.value(a[1]); duration=ms; remaining=n;
        step();
    }
public:
    MenuApi(std::function<bool()> available, std::function<void(ChiakiControllerState)> output)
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
                    if(epoch!=generation) s->abort();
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
