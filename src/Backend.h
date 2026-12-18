// Llama Slate: everything the window shows, read once a second, plus the control actions.
#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include "GpuMonitor.h"
#include "ProcMonitor.h"

class Backend : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool         routerUp   READ routerUp   NOTIFY changed)
    Q_PROPERTY(bool         embedUp    READ embedUp    NOTIFY changed)
    Q_PROPERTY(QVariantMap  model      READ model      NOTIFY changed)    // the loaded model, empty if none
    Q_PROPERTY(QVariantList models     READ models     NOTIFY changed)    // every preset the router knows
    Q_PROPERTY(QVariantList slotList   READ slotList   NOTIFY changed)
    Q_PROPERTY(QVariantMap  embed      READ embed      NOTIFY changed)
    Q_PROPERTY(QVariantMap  gpu        READ gpu        NOTIFY changed)
    Q_PROPERTY(QVariantMap  procs      READ procs      NOTIFY changed)
    Q_PROPERTY(QVariantMap  history    READ history    NOTIFY changed)
    Q_PROPERTY(QString      uptime     READ uptime     NOTIFY changed)
    Q_PROPERTY(bool         working    READ working    NOTIFY actionChanged) // an action is running
    Q_PROPERTY(QString      actionText READ actionText NOTIFY actionChanged)
    Q_PROPERTY(QString      actionKind READ actionKind NOTIFY actionChanged) // "", "ok", "warn", "bad"
    Q_PROPERTY(int          samples    READ samples    NOTIFY changed)       // polls done (self-test)

public:
    explicit Backend(QObject* parent = nullptr);

    bool         routerUp() const   { return m_routerUp; }
    bool         embedUp() const    { return m_embedUp; }
    QVariantMap  model() const      { return m_model; }
    QVariantList models() const     { return m_models; }
    QVariantList slotList() const   { return m_slots; }
    QVariantMap  embed() const      { return m_embed; }
    QVariantMap  gpu() const        { return m_gpu; }
    QVariantMap  procs() const      { return m_procs; }
    QVariantMap  history() const;
    QString      uptime() const     { return m_uptime; }
    bool         working() const    { return m_working; }
    QString      actionText() const { return m_actionText; }
    QString      actionKind() const { return m_actionKind; }
    int          samples() const    { return m_samples; }

    // App settings (theme, look, window, paths). Paths have working defaults.
    Q_INVOKABLE QVariant setting(const QString& key, const QVariant& fallback = {}) const;
    Q_INVOKABLE void     setSetting(const QString& key, const QVariant& value);
    QString              path(const QString& key) const;   // a setting with %VARS% expanded

    // Settings screen (read-only views)
    Q_INVOKABLE QVariantList presets();
    Q_INVOKABLE QVariantList crossCheck();
    Q_INVOKABLE QVariantMap  files();                      // where everything is read from
    Q_INVOKABLE QStringList  loadedArgs() const { return m_loadedArgs; }

    // Controls
    Q_INVOKABLE QString busyWarning() const;               // "" when nothing is in use
    Q_INVOKABLE void unloadModel();
    Q_INVOKABLE void loadModel(const QString& id);
    Q_INVOKABLE void stopServers(const QString& which);    // "all", "router", "embed"
    Q_INVOKABLE void startServers();
    Q_INVOKABLE void restartServers(const QString& which);
    Q_INVOKABLE void openWebPage();
    Q_INVOKABLE void openLogFolder();

    void pollNow() { Poll(); }
    void setOverrides(const QJsonObject& o);               // self-test: fake servers and paths

signals:
    void changed();
    void actionChanged();
    void showRequested();

private:
    void Poll();
    void PollRouter();
    void PollEmbed();
    void ReadLog(bool initial);
    void Sample();
    void Post(const QString& path, const QJsonObject& body, const QString& done);
    void SetAction(const QString& text, const QString& kind, bool working);
    void SwLog(const QString& line);
    void LoadSettings();
    void SaveSettings();
    void WaitForStart(int tries);

    QNetworkAccessManager net;
    QTimer                timer;
    GpuMonitor            gpuMon;
    ProcMonitor           procMon;
    QJsonObject           m_settings;
    QJsonObject           m_overrides;
    QString               m_settingsFile;

    bool         m_routerUp = false, m_embedUp = false;
    bool         m_routerPending = false, m_embedPending = false;
    QVariantMap  m_model, m_embed, m_gpu, m_procs;
    QVariantList m_models, m_slots;
    QStringList  m_loadedArgs;
    QString      m_propsFor;
    QVariantMap  m_props;
    QString      m_uptime;
    int          m_samples = 0;

    bool    m_working = false;
    QString m_actionText, m_actionKind;

    // Per-slot tracking for live rates and "possibly stuck"
    struct SlotTrack
    {
        qint64 task = -1;
        qint64 decoded = 0, prompt = 0;
        qint64 atMs = 0, changedMs = 0;
        double rate = 0, promptRate = 0;
        double logTps = 0; qint64 logAtMs = 0;              // live "tg_3s" from the log
        double lastPromptTps = 0, lastGenTps = 0;
        qint64 lastPromptTokens = 0, lastGenTokens = 0, lastAtMs = 0;
    };
    QHash<int, SlotTrack> track;
    QElapsedTimer         clock;
    qint64                logOffset = -1;
    QString               logPath;

    QList<double> h_tps0, h_tps1, h_gpuLoad, h_vram, h_cpu;
};
