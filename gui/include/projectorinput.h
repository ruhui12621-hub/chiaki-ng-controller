// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
#pragma once

#include <chiaki/controller.h>
#include <QCryptographicHash>
#include <QDir>
#include <QLocalServer>
#include <QLocalSocket>
#include <QTimer>
#include <QtEndian>
#include <functional>

// Lives on the GUI thread for the lifetime of one connected Remote Play session.
class ProjectorInput final : public QObject
{
	QLocalServer server;
	QTimer watchdog;
	QLocalSocket *owner = nullptr;
	ChiakiControllerState &state;
	int8_t touch = -1;
	float width, height;
	std::function<void()> changed;

	void releaseInput()
	{
		if(!owner)
			return;
		watchdog.stop();
		owner = nullptr;
		state.buttons = 0;
		if(touch >= 0)
			chiaki_controller_state_stop_touch(&state, uint8_t(touch));
		touch = -1;
		changed();
	}

	void receive(QLocalSocket *peer)
	{
		// A complete state per frame: opcode and two normalized little-endian uint16 coordinates.
		while(peer->bytesAvailable() >= 5)
		{
			const auto frame = peer->read(5);
			if(frame.size() != 5)
				return;
			if(owner && peer != owner)
				continue;
			uint32_t button = 0;
			switch(frame[0])
			{
				case 0: releaseInput(); continue;
				case 'P': button = CHIAKI_CONTROLLER_BUTTON_PS; break;
				case 'S': button = CHIAKI_CONTROLLER_BUTTON_SHARE; break;
				case 'O': button = CHIAKI_CONTROLLER_BUTTON_OPTIONS; break;
				case 'C': button = CHIAKI_CONTROLLER_BUTTON_TOUCHPAD; break;
				case 'T': break;
				default: peer->abort(); return;
			}
			owner = peer;
			watchdog.start();
			state.buttons = button;
			if(!button)
			{
				const auto x = uint16_t(qRound(qFromLittleEndian<quint16>(frame.constData()+1) * width / 65535.0f));
				const auto y = uint16_t(qRound(qFromLittleEndian<quint16>(frame.constData()+3) * height / 65535.0f));
				if(touch < 0)
					touch = chiaki_controller_state_start_touch(&state, x, y);
				else
					chiaki_controller_state_set_touch_pos(&state, uint8_t(touch), x, y);
			}
			else if(touch >= 0)
			{
				chiaki_controller_state_stop_touch(&state, uint8_t(touch));
				touch = -1;
			}
			changed();
		}
	}

public:
	ProjectorInput(QObject *parent, ChiakiControllerState &output, float maxX, float maxY,
	               std::function<void()> callback)
		: QObject(parent), state(output), width(maxX), height(maxY), changed(callback)
	{
		watchdog.setSingleShot(true);
		watchdog.setInterval(1250);
		connect(&watchdog, &QTimer::timeout, this, [this]{ releaseInput(); });
		server.setSocketOptions(QLocalServer::UserAccessOption);
		connect(&server, &QLocalServer::newConnection, this, [this]{
			while(auto *peer = server.nextPendingConnection())
			{
				peer->setReadBufferSize(16384);
				connect(peer, &QLocalSocket::disconnected, this, [this, peer]{
					if(owner == peer)
						releaseInput();
					peer->deleteLater();
				});
				connect(peer, &QLocalSocket::readyRead, this, [this, peer]{ receive(peer); });
				peer->write("CF1", 3);
				receive(peer);
			}
		});
		const auto user = QCryptographicHash::hash(QDir::homePath().toUtf8(), QCryptographicHash::Sha256).toHex();
		if(!server.listen(QStringLiteral("ChiakiForge.Projector.v1.") + QString::fromLatin1(user)))
			qWarning("Cannot listen for ChiakiForge projector input");
	}

	~ProjectorInput() override
	{
		for(auto *peer : server.findChildren<QLocalSocket *>())
			peer->disconnect(this);
		server.close();
		chiaki_controller_state_set_idle(&state);
	}
};
