#pragma once
#include "qmlmainwindow.h"
#include "qmlcontroller.h"
#include "qmlsettings.h"

#include <QObject>
#include <QMutex>
#include <QThread>
#include <QJSValue>
#include <QSet>
#include <QUrl>
#include <QFutureWatcher>
#include <QFuture>
#include <QAtomicInteger>
#include "sessionmanager.h"

#ifdef CHIAKI_HAVE_WEBENGINE
#include <QQuickWebEngineProfile>
#include <QWebEngineUrlRequestInterceptor>
#endif

#ifdef CHIAKI_HAVE_WEBENGINE
class SecUaRequestInterceptor : public QWebEngineUrlRequestInterceptor {
    Q_OBJECT

public:
    SecUaRequestInterceptor(QString version, QObject *p = Q_NULLPTR) : QWebEngineUrlRequestInterceptor(p) { chrome_version = version; };
    void interceptRequest(QWebEngineUrlRequestInfo &info) override {
#ifdef Q_OS_WINDOWS
        info.setHttpHeader("Sec-Ch-Ua", QString("\"Not(A:Brand\";v=\"99\", \"Microsoft Edge\";v=\"%1\", \"Chromium\";v=\"%1\"").arg(chrome_version).toUtf8());
#else
        info.setHttpHeader("Sec-Ch-Ua", QString("\"Not(A:Brand\";v=\"99\", \"Google Chrome\";v=\"%1\", \"Chromium\";v=\"%1\"").arg(chrome_version).toUtf8());
#endif
    }
private:
    QString chrome_version;
};
#endif
class QmlBackend : public SessionState, private VideoOutput
{
    Q_OBJECT
    Q_PROPERTY(QmlMainWindow* window READ qmlWindow CONSTANT)
    Q_PROPERTY(QmlSettings* settings READ qmlSettings CONSTANT)
    Q_PROPERTY(StreamSession* session READ qmlSession NOTIFY sessionChanged)
    Q_PROPERTY(QList<QmlController*> controllers READ qmlControllers NOTIFY controllersChanged)
    Q_PROPERTY(bool discoveryEnabled READ discoveryEnabled WRITE setDiscoveryEnabled NOTIFY discoveryEnabledChanged)
    Q_PROPERTY(QVariantList hosts READ hosts NOTIFY hostsChanged)
    Q_PROPERTY(QVariantList hiddenHosts READ hiddenHosts NOTIFY hiddenHostsChanged)
    Q_PROPERTY(bool autoConnect READ autoConnect NOTIFY autoConnectChanged)
    Q_PROPERTY(PsnConnectState connectState READ connectState WRITE setConnectState NOTIFY connectStateChanged)
    Q_PROPERTY(QVariantList currentControllerMapping READ currentControllerMapping NOTIFY currentControllerMappingChanged)
    Q_PROPERTY(QString currentControllerType READ currentControllerType NOTIFY currentControllerTypeChanged)
    Q_PROPERTY(bool controllerMappingDefaultMapping READ controllerMappingDefaultMapping NOTIFY controllerMappingDefaultMappingChanged)
    Q_PROPERTY(bool controllerMappingInProgress READ controllerMappingInProgress NOTIFY controllerMappingInProgressChanged)
    Q_PROPERTY(bool controllerMappingAltered READ controllerMappingAltered NOTIFY controllerMappingAlteredChanged)
    Q_PROPERTY(bool enableAnalogStickMapping READ enableAnalogStickMapping WRITE setEnableAnalogStickMapping NOTIFY enableAnalogStickMappingChanged)

public:
    QmlBackend(SessionManager &manager, QmlMainWindow *window);
    ~QmlBackend() override;
    void detachPresentation();
    QmlMainWindow *qmlWindow() const;
    QmlSettings *qmlSettings() const;
    StreamSession *qmlSession() const { return engine->currentSession(); }
    QList<QmlController*> qmlControllers() const;
    bool zeroCopy()        { return !disable_zero_copy; };
    void disableZeroCopy() { disable_zero_copy = true; };
    void enableZeroCopy()  { disable_zero_copy = false; };

    bool discoveryEnabled() const { return engine->discoveryEnabled(); }
    void setDiscoveryEnabled(bool enabled) { engine->setDiscoveryEnabled(enabled); }
    void refreshAuth() { engine->refreshAuth(); }
    PsnConnectState connectState() const { return engine->connectState(); }
    void setConnectState(PsnConnectState connect_state) { engine->setConnectState(connect_state); }
    QVariantList hosts() const { return engine->hosts(); }
    QVariantList hiddenHosts() const { return engine->hiddenHosts(); }
    QVariantList currentControllerMapping() const { return engine->currentControllerMapping(); }
    QString currentControllerType() const { return engine->currentControllerType(); }
    bool controllerMappingDefaultMapping() const { return engine->controllerMappingDefaultMapping(); }
    bool controllerMappingAltered() const { return engine->controllerMappingAltered(); }
    bool controllerMappingInProgress() const { return engine->controllerMappingInProgress(); }
    bool enableAnalogStickMapping() const { return engine->enableAnalogStickMapping(); }
    void setEnableAnalogStickMapping(bool enabled) { engine->setEnableAnalogStickMapping(enabled); }
    bool autoConnect() const { return engine->autoConnect(); }
    void createSession(const StreamSessionConnectInfo &connect_info) { engine->createSession(connect_info); }
    bool closeRequested() { return engine->closeRequested(); }
    Q_INVOKABLE void deleteHost(int index) { engine->deleteHost(index); }
    Q_INVOKABLE void wakeUpHost(int index, QString nickname = QString()) { engine->wakeUpHost(index, nickname); }
    Q_INVOKABLE void addManualHost(int index, const QString &address) { engine->addManualHost(index, address); }
    Q_INVOKABLE void hideHost(const QString &mac_string, const QString &host_nickname) { engine->hideHost(mac_string, host_nickname); }
    Q_INVOKABLE void unhideHost(const QString &mac_string) { engine->unhideHost(mac_string); }
    Q_INVOKABLE bool registerHost(const QString &host, const QString &psn_id, const QString &pin, const QString &cpin, bool broadcast, int target, const QJSValue &callback);
    Q_INVOKABLE void connectToHost(int index, QString nickname = QString()) { engine->connectToHost(index, nickname); }
    Q_INVOKABLE void stopSession(bool sleep) { engine->stopSession(sleep); }
    Q_INVOKABLE void sessionGoHome() { engine->sessionGoHome(); }
    Q_INVOKABLE void enterPin(const QString &pin) { engine->enterPin(pin); }
    Q_INVOKABLE QUrl psnLoginUrl() const { return engine->psnLoginUrl(); }
    Q_INVOKABLE bool checkPsnRedirectURL(const QUrl &url) const { return engine->checkPsnRedirectURL(url); }
    Q_INVOKABLE bool handlePsnLoginRedirect(const QUrl &url) { return engine->handlePsnLoginRedirect(url); }
    Q_INVOKABLE void stopAutoConnect() { engine->stopAutoConnect(); }
    Q_INVOKABLE void setConsolePin(int index, QString console_pin) { engine->setConsolePin(index, console_pin); }
    Q_INVOKABLE QString openPsnLink();
    Q_INVOKABLE QString openPlaceboOptionsLink();
    Q_INVOKABLE void initPsnAuth(const QUrl &url, const QJSValue &callback);
    Q_INVOKABLE void psnCancel(bool stop_thread) { engine->psnCancel(stop_thread); }
    Q_INVOKABLE void refreshPsnToken() { engine->refreshPsnToken(); }
    Q_INVOKABLE void beginControllerMapping(bool reset_mapping) { engine->beginControllerMapping(reset_mapping); }
    Q_INVOKABLE void creatingControllerMapping(bool creating_controller_mapping) { engine->creatingControllerMapping(creating_controller_mapping); }
    Q_INVOKABLE void updateButton(int chiaki_button, QString physical_button, int new_index) { engine->updateButton(chiaki_button, physical_button, new_index); }
    Q_INVOKABLE void controllerMappingSelectButton() { engine->controllerMappingSelectButton(); }
    Q_INVOKABLE void controllerMappingReset() { engine->controllerMappingReset(); }
    Q_INVOKABLE void controllerMappingQuit() { engine->controllerMappingQuit(); }
    Q_INVOKABLE void controllerMappingButtonQuit() { engine->controllerMappingButtonQuit(); }
    Q_INVOKABLE void controllerMappingApply() { engine->controllerMappingApply(); }
    Q_INVOKABLE void autoRegister() { engine->autoRegister(); }
#if CHIAKI_GUI_ENABLE_STEAM_SHORTCUT
    Q_INVOKABLE void createSteamShortcut(QString shortcutName, QString launchOptions, const QJSValue &callback, QString steamDir);
#endif
#ifdef CHIAKI_HAVE_WEBENGINE
    Q_INVOKABLE void setWebEngineHints(QQuickWebEngineProfile *profile);
    Q_INVOKABLE void clearCookies(QQuickWebEngineProfile *profile);
#endif

signals:
    void sessionChanged(StreamSession *session);
    void sessionEnded();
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
    void windowTypeUpdated(WindowType type);

    void error(const QString &title, const QString &text);
    void sessionError(const QString &title, const QString &text);
    void sessionPinDialogRequested();
    void sessionStopDialogRequested();
    void registDialogRequested(const QString &host, bool ps5, const QString &duid);
    void psnLoginAccountIdDone(const QString &accountId);
    void psnLoginAccountIdError(const QString &error);

private:
    void syncControllers();
    void setIsAppActive();
    void configureVideo(StreamSessionConnectInfo &session_info) override;
    void receiveFrames(StreamSession *session) override;
    void prepareVideo(const StreamSessionConnectInfo &session_info, bool warmup) override;
    void retire() override;
    void prepareStartupPresentation(const StreamSessionConnectInfo &session_info, bool present_warmup);
    void applyStartupWindowSizing(const StreamSessionConnectInfo &session_info);
    bool prepareFrameForPresentation(ChiakiFfmpegFrame &frame, bool use_opengl_renderer);
    uint32_t getStreamShortcut() const;
    void updateStreamShortcut();
    QString getExecutable();

    SessionManager *const engine;
    Settings *settings = {};
    QmlSettings *settings_qml = {};
    QmlMainWindow *window = {};
    QHash<int, QmlController*> controllers;
    QThread *frame_thread = {};
    QObject *frame_context = nullptr;
    bool disable_zero_copy = false;
    QMutex hw_transfer_state_mutex;
    QSet<int> logged_hw_transfer_formats;
    QSet<int> logged_hw_transfer_failures;
    QAtomicInteger<int> pending_recovered_frame = 0;
#ifdef CHIAKI_HAVE_WEBENGINE
    SecUaRequestInterceptor * request_interceptor = {};
#endif
};
