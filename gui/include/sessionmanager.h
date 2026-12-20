#pragma once

#include "streamsession.h"
#include "obsretry.h"
#include <QTimer>
#include "discoverymanager.h"
#include <QObject>
#include <QMutex>
#include <QThread>
#include <QSet>
#include <QUrl>
#include <QFutureWatcher>
#include <QFuture>
#include <functional>
#include <QVariantList>
#include <QLoggingCategory>

class SystemdInhibit;
#ifdef Q_OS_MACOS
    class MacWakeSleep;
#elif defined(Q_OS_WINDOWS)
    class WindowsWakeSleep;
#endif

class HostRegistration : public QObject
{
    Q_OBJECT

public:
    HostRegistration(const ChiakiRegistInfo &regist_info, uint32_t log_mask, QObject *parent = nullptr);

signals:
    void log(ChiakiLogLevel level, const QString &msg);
    void failed();
    void success(const RegisteredHost& host);

private:
    static void log_cb(ChiakiLogLevel level, const char *msg, void *user);
    static void regist_cb(ChiakiRegistEvent *event, void *user);

    ChiakiLog chiaki_log;
    ChiakiRegist chiaki_regist;
};

class PsnConnectionWorker : public QObject
{
    Q_OBJECT

public:
    void ConnectPsnConnection(StreamSession *session, const QString &duid, const bool &ps5);

signals:
    void resultReady(const ChiakiErrorCode &err);
};

// Shared enum metadata keeps the public state names identical in both clients.
class SessionState : public QObject
{
    Q_OBJECT
public:
    using QObject::QObject;
    enum class PsnConnectState
    {
        NotStarted,
        WaitingForInternet,
        InitiatingConnection,
        LinkingConsole,
        RegisteringConsole,
        RegistrationFinished,
        DataConnectionStart,
        DataConnectionFinished,
        ConnectFailed,
        ConnectFailedStart,
        ConnectFailedConsoleUnreachable,
    };
    Q_ENUM(PsnConnectState);
};

// Optional synchronous video integration. All calls run on the owner's thread.
// retire() must drain pending decoder work before the session can be destroyed.
class VideoOutput
{
public:
    virtual ~VideoOutput() = default;
    virtual void configureVideo(StreamSessionConnectInfo &info) = 0;
    virtual void receiveFrames(StreamSession *stream) = 0;
    virtual void prepareVideo(const StreamSessionConnectInfo &info, bool warmup) = 0;
    virtual void retire() = 0;
};

class SessionManager final : public SessionState
{
    Q_OBJECT
public:
    enum class Mode { Interactive, Tray, Managed };
    using Progress = std::function<void(const QString &, bool, bool)>;
    SessionManager(Settings *settings, Mode mode, QObject *parent = nullptr);
    ~SessionManager() override;

    Settings *currentSettings() const { return settings; }
    const QHash<int, Controller *> &devices() const { return controllers; }
    void setVideoOutput(VideoOutput *output) { video_output = output; }
    void ensurePsnHosts() { if (psn_deferred) refreshPsnToken(); }
    void requestStandby();
    StreamSession *currentSession() const;
    void startObsConnection();
    void pauseObsDiscovery(bool paused)
    {
        obs_paused = paused;
        if (!paused && !obs_timer.isActive() && (obs_retry.phase == ObsRetry::Phase::Backoff
                || obs_retry.phase == ObsRetry::Phase::Discovering))
            obs_timer.start(0);
        if (!paused)
            tryLastPS5();
    }
    void cancelObsConnection();
    bool connectedPS5() const;

    bool discoveryEnabled() const;
    void setDiscoveryEnabled(bool enabled);
    void refreshAuth();

    PsnConnectState connectState() const;
    void setConnectState(PsnConnectState connect_state);
    QVariantList hosts() const;

    QVariantList hiddenHosts() const;

    QVariantList currentControllerMapping() const;

    QString currentControllerType() const { return controller_mapping_controller_type; }

    void controllerMappingChangeButton(QString button);

    void controllerMappingUpdate(Controller *controller);

    bool controllerMappingDefaultMapping() const { return controller_mapping_default_mapping; }
    void setControllerMappingDefaultMapping(bool is_default_mapping);

    bool controllerMappingAltered() const { return controller_mapping_altered; }
    void setControllerMappingAltered(bool altered);

    bool controllerMappingInProgress() const  {return controller_mapping_in_progress; }
    void setControllerMappingInProgress(bool is_in_progress);

    bool enableAnalogStickMapping() const { return enable_analog_stick_mapping; }
    void setEnableAnalogStickMapping(bool enabled);

    void finishAutoRegister(const ChiakiRegisteredHost &host);

    bool autoConnect() const;

    void createSession(const StreamSessionConnectInfo &connect_info);
    void psnSessionStart();
    void startSession(bool emit_session_changed = true);

    void checkPsnConnection(const ChiakiErrorCode &err);

    void checkNickname(QString nickname);

    bool closeRequested();

    void setAllowJoystickBackgroundEvents();

    void profileChanged();
    void goToSleep();
    void updateAudioVolume();
    void deleteHost(int index);
    void wakeUpHost(int index, QString nickname = QString());
    void addManualHost(int index, const QString &address);
    void hideHost(const QString &mac_string, const QString &host_nickname);
    void unhideHost(const QString &mac_string);
    bool registerHost(const QString &host, const QString &psn_id, const QString &pin, const QString &cpin, bool broadcast, int target, const Progress &callback);
    void connectToHost(int index, QString nickname = QString());
    void stopSession(bool sleep);
    void sessionGoHome();
    void enterPin(const QString &pin);
    QUrl psnLoginUrl() const;
    bool checkPsnRedirectURL(const QUrl &url) const;
    bool handlePsnLoginRedirect(const QUrl &url);
    void stopAutoConnect();
    void setConsolePin(int index, QString console_pin);
    void initPsnAuth(const QUrl &url, const Progress &callback);
    void psnCancel(bool stop_thread);
    void refreshPsnToken();
    void beginControllerMapping(bool reset_mapping);
    void creatingControllerMapping(bool creating_controller_mapping);
    void updateButton(int chiaki_button, QString physical_button, int new_index);
    void controllerMappingSelectButton();
    void controllerMappingReset();
    void controllerMappingQuit();
    void controllerMappingButtonQuit();
    void controllerMappingApply();
    void autoRegister();

signals:
    void sessionChanged(StreamSession *session);
    void sessionEnded();
    void psnConnect(StreamSession *session, const QString &duid, const bool &ps5);
    void showPsnView();
    void connectStateChanged();
    void controllersChanged();
    void currentControllerMappingChanged();
    void currentControllerTypeChanged();
    void controllerMappingInProgressChanged();
    void controllerMappingDefaultMappingChanged();
    void controllerMappingButtonSelected(QString button);
    void controllerMappingAlteredChanged();
    void controllerMappingSteamControllerSelected();
    void enableAnalogStickMappingChanged();
    void discoveryEnabledChanged();
    void hostsChanged();
    void hiddenHostsChanged();
    void psnTokenChanged();
    void psnCredsExpired();
    void autoConnectChanged();
    void wakeupStartInitiated();
    void wakeupStartFailed();
    void obsRetriesExhausted();
    void windowTypeUpdated(WindowType type);

    void error(const QString &title, const QString &text);
    void sessionError(const QString &title, const QString &text);
    void sessionPinDialogRequested();
    void sessionStopDialogRequested();
    void registDialogRequested(const QString &host, bool ps5, const QString &duid);
    void psnLoginAccountIdDone(const QString &accountId);
    void psnLoginAccountIdError(const QString &error);

    void settingsChanged(Settings *active);
    void sessionCreated(StreamSession *stream);
    void videoStartFailed();
    void videoAdjustableChanged(bool adjustable);

private:
    struct DisplayServer {
        bool valid = false;

        DiscoveryHost discovery_host;
        ManualHost manual_host;
        bool discovered;

        PsnHost psn_host;
        QString duid;
        RegisteredHost registered_host;
        bool registered;

        QString GetHostAddr() const { return discovered ? discovery_host.host_addr : manual_host.GetHost(); }
        bool IsPS5() const { return discovered ? discovery_host.ps5 :
            (registered ? chiaki_target_is_ps5(registered_host.GetTarget()) : true); }
    };

    DisplayServer displayServerAt(int index) const;
    bool sendWakeup(const DisplayServer &server);
    bool sendWakeup(const QString &host, const QByteArray &regist_key, bool ps5);
    void updateControllers();
    void updateControllerMappings();
    void updateDiscoveryHosts();
    ObsRetry obs_retry;
    QTimer obs_timer;
    bool obs_remote = false;
    bool obs_paused = false;
    unsigned connection_generation = 0;
    void tryLastPS5();
    void retryObsConnection();
    void connectToHostImpl(int index, QString nickname);
    void updatePsnHosts();
    static QList<PsnHost> updatePsnHostsThread(QString token, uint32_t log_level);
    void resumeFromSleep();
    void teardownSession();

    Settings *settings = {};
    const bool tray_mode;
    const bool obs_managed;
    bool psn_deferred = false;
    StreamSession *session = {};
    QTimer *psn_reconnect_timer = {};
    QTimer *psn_auto_connect_timer = {};
    QTimer *wakeup_start_timer = {};
    QTimer *wakeup_resend_timer = {};
    int psn_reconnect_tries = 0;
    QThread psn_connection_thread;
    PsnConnectState psn_connect_state;
    DiscoveryManager discovery_manager;
    QList<QString> waking_sleeping_nicknames;
    QHash<int, Controller*> controllers;
    DisplayServer regist_dialog_server;
    StreamSessionConnectInfo session_info = {};
    SystemdInhibit *sleep_inhibit = {};
#ifdef Q_OS_MACOS
    MacWakeSleep *mac_wake_sleep = {};
#elif defined(Q_OS_WINDOWS)
    WindowsWakeSleep *windows_wake_sleep = {};
#endif
    bool controller_mapping_default_mapping = false;
    bool controller_mapping_altered = false;
    bool updating_psn_hosts = false;
    QFutureWatcher<QList<PsnHost>> psn_hosts_watcher;
    QString listing_token;
    Controller *controller_mapping_controller = {};
    QMap<QString, QStringList> controller_guids_to_update = {};
    int controller_mapping_id = -1;
    QString controller_mapping_controller_guid = "";
    QString controller_mapping_controller_vid_pid = "";
    QString controller_mapping_controller_type = "";
    QMap<QString, QStringList> controller_mapping_controller_mappings = {};
    QMap<QString, QStringList> controller_mapping_applied_controller_mappings = {};
    QMap<QString, QString> controller_mapping_physical_button_mappings = {};
    QMap<QString, QString> controller_mapping_original_controller_mappings = {};
    bool controller_mapping_reset_requested = false;
    bool controller_mapping_in_progress = false;
    bool enable_analog_stick_mapping = false;
    bool resume_session = false;
    bool settings_allocd = false;
    HostMAC auto_connect_mac = {};
    QString auto_connect_nickname = "";
    QString wakeup_nickname = "";
    bool wakeup_start = false;
    QMap<QString, PsnHost> psn_hosts = {};
    QMap<QString, PsnHost> psn_nickname_hosts = {};
    VideoOutput *video_output = nullptr;
};
