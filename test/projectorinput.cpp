// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QThread>
#include <projectorinput.h>

template<class F> void expect(F ok, int line)
{
	QElapsedTimer timer;
	timer.start();
	while(!ok())
	{
		if(timer.elapsed() > 4000)
			qFatal("Projector integration check failed at line %d", line);
		QCoreApplication::processEvents();
		QThread::msleep(2);
	}
}
#define CHECK(expr) expect([&]{return (expr);}, __LINE__)

int main(int argc, char **argv)
{
	QCoreApplication app(argc, argv);
	ChiakiControllerState state, gamepad, merged;
	chiaki_controller_state_set_idle(&state);
	chiaki_controller_state_set_idle(&gamepad);
	gamepad.buttons = CHIAKI_CONTROLLER_BUTTON_L1;
	ProjectorInput input(nullptr, state, 1919, 1079, [&]{
		chiaki_controller_state_or(&merged, &gamepad, &state);
	});
	QLocalSocket client;
	const auto user = QCryptographicHash::hash(QDir::homePath().toUtf8(), QCryptographicHash::Sha256).toHex();
	client.connectToServer(QStringLiteral("ChiakiForge.Projector.v1.") + QString::fromLatin1(user));
	CHECK(client.bytesAvailable() == 3);
	if(client.readAll() != "CF1")
		return 1;
	for(auto key : {'P','S','C','O'})
	{
		const auto mask = key == 'P' ? CHIAKI_CONTROLLER_BUTTON_PS : key == 'S' ? CHIAKI_CONTROLLER_BUTTON_SHARE :
			key == 'C' ? CHIAKI_CONTROLLER_BUTTON_TOUCHPAD : CHIAKI_CONTROLLER_BUTTON_OPTIONS;
		char frame[5] = {key};
		client.write(frame, 5);
		CHECK(state.buttons == uint32_t(mask));
		CHECK(merged.buttons == uint32_t(mask | CHIAKI_CONTROLLER_BUTTON_L1));
		client.write(QByteArray(5, 0));
		CHECK(state.buttons == 0);
		CHECK(merged.buttons == CHIAKI_CONTROLLER_BUTTON_L1);
	}
	client.write("T", 1);
	client.write(QByteArray(4, 0));
	CHECK(state.touches[0].id >= 0 && state.touches[0].x == 0);
	auto id = state.touches[0].id;
	client.write(QByteArray::fromHex("54ffffffff"));
	CHECK(state.touches[0].id == id && state.touches[0].x == 1919 && state.touches[0].y == 1079);
	client.write(QByteArray(5, 0));
	CHECK(state.touches[0].id < 0);
	client.write(QByteArray::fromHex("5000000000"));
	CHECK(state.buttons == CHIAKI_CONTROLLER_BUTTON_PS);
	CHECK(state.buttons == 0);
	client.write(QByteArray::fromHex("5400800080"));
	CHECK(state.touches[0].id >= 0);
	client.abort();
	CHECK(state.touches[0].id < 0);
	return 0;
}
