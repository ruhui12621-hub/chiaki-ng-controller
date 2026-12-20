#ifndef MAC_WAKE_SLEEP_H
#define MAC_WAKE_SLEEP_H

#include "sessionmanager.h"
#include <QObject>
#include <IOKit/pwr_mgt/IOPMLib.h>

class MacWakeSleep : public QObject
{
	Q_OBJECT

public:
    MacWakeSleep(SessionManager *backend);
    ~MacWakeSleep();
    void simulateUserActivity();
    void awake();
    SessionManager *getBackend();
    io_connect_t getRootPort();

signals:
    void wokeUp();

private:
    IONotificationPortRef  notifyPortRef = {};
    io_object_t            notifierObject = {};
    io_connect_t           root_port = {};
    SessionManager             *backend = {};
};

#endif
