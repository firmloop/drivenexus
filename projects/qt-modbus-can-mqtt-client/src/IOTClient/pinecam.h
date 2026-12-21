#ifndef PINECAM_H
#define PINECAM_H
#pragma execution_character_set("utf-8")

#include <QWidget>
#include <QtMqtt/QMqttClient>
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QSet>
#include <QSettings>
#include <QStringList>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QTableWidget;
class QTabWidget;
class QTimer;

class PineCAM : public QWidget
{
    Q_OBJECT

public:
    explicit PineCAM(QWidget *parent = nullptr);
    ~PineCAM();
    void initUi();

private slots:
    void mqtt_stateChanged_slot(QMqttClient::ClientState state);
    void mqtt_messageReceived_slot(const QByteArray &message, const QMqttTopicName &topic);
    void on_pushButton_connect_clicked(bool checked);
    void on_pushButton_capture_clicked();
    void on_pushButton_inspectAll_clicked();
    void on_pushButton_summary_clicked();
    void on_pushButton_ask_clicked();
    void on_pushButton_schedule_clicked();
    void on_checkBox_voice_clicked(bool checked);
    void on_pushButton_export_clicked();
    void on_pushButton_syncCfg_clicked();
    void on_pushButton_pushCfg_clicked();
    void on_pushButton_addTask_clicked();
    void on_pushButton_delTask_clicked();
    void on_pushButton_ack_clicked();
    void on_pushButton_clear_clicked();
    void on_comboBox_task_currentIndexChanged(int index);
    void on_timer_tick();

private:
    void appendLog(const QString &line);
    void updateFromPayload(const QJsonObject &obj, bool fromHistory = false);
    void applyCheckEvent(const QJsonObject &obj, bool fromHistory);
    void applySummaryEvent(const QJsonObject &obj);
    void applyPatrolEvent(const QJsonObject &obj);
    void applyQaEvent(const QJsonObject &obj, bool fromHistory);
    void applyHeartbeat(const QJsonObject &obj);
    void applyStateEvent(const QJsonObject &obj);
    void applyChecklistEvent(const QJsonObject &obj);
    void applyScheduleEvent(const QJsonObject &obj);
    void applyConfigEvent(const QJsonObject &obj);
    void applyAckEvent(const QJsonObject &obj);
    void applyHistoryEvent(const QJsonObject &obj);
    void applyGenericEvent(const QJsonObject &obj);
    void rebuildTaskList(const QJsonArray &tasks);
    void fillConfigTable();
    void updateDeviceLabel();
    void updateStatsLabel();
    void loadLocalState();
    void appendLocalLine(const QJsonObject &obj);
    void loadAckStore();
    void saveAckStore();
    void updateAckRows(const QString &key, const QString &disposition);
    void addHistoryRow(const QJsonObject &obj, const QString &timeStr, const QString &taskName,
                       const QString &level, const QString &verdict, const QString &source,
                       const QString &note, const QString &ackText, const QString &key);
    void addAlertRow(const QJsonObject &obj, const QString &timeStr, const QString &taskName,
                     const QString &level, const QString &verdict, const QString &key);
    int localPendingAck() const;
    bool sendJson(const QJsonObject &cmd, const QString &purpose);
    void resetLocalView();
    QString currentTaskId() const;
    QString taskNameForId(const QString &taskId) const;
    QString dataDir() const;
    QString historyPath() const;
    QString ackPath() const;
    static QString eventKey(const QJsonObject &obj);
    static QString keyFor(qint64 ts, const QString &taskId);
    static QString levelLabel(const QString &level);
    static QString levelColor(const QString &level);
    static QString verdictLabel(const QString &verdict);
    static QString formatFields(const QJsonObject &fields);

    QSettings set;
    QMqttClient *mqttclient = nullptr;

    QLineEdit *editServer = nullptr;
    QLineEdit *editPort = nullptr;
    QLineEdit *editUpload = nullptr;
    QLineEdit *editDownload = nullptr;
    QLineEdit *editAsk = nullptr;
    QLineEdit *editDisposition = nullptr;
    QComboBox *comboTask = nullptr;
    QPushButton *btnConnect = nullptr;
    QPushButton *btnCapture = nullptr;
    QPushButton *btnInspectAll = nullptr;
    QPushButton *btnSummary = nullptr;
    QPushButton *btnAsk = nullptr;
    QPushButton *btnSchedule = nullptr;
    QPushButton *btnExport = nullptr;
    QPushButton *btnSyncCfg = nullptr;
    QPushButton *btnPushCfg = nullptr;
    QPushButton *btnAddTask = nullptr;
    QPushButton *btnDelTask = nullptr;
    QPushButton *btnAck = nullptr;
    QPushButton *btnClear = nullptr;
    QCheckBox *chkVoice = nullptr;
    QSpinBox *spinInterval = nullptr;
    QLabel *labelState = nullptr;
    QLabel *labelDevice = nullptr;
    QLabel *labelStats = nullptr;
    QLabel *labelLevel = nullptr;
    QLabel *labelNote = nullptr;
    QLabel *labelDetail = nullptr;
    QTabWidget *resultTabs = nullptr;
    QTableWidget *historyTable = nullptr;
    QTableWidget *alertTable = nullptr;
    QTableWidget *configTable = nullptr;
    QTableWidget *qaTable = nullptr;
    QPlainTextEdit *logView = nullptr;
    QTimer *statusTimer = nullptr;

    QString deviceId;
    QString checklistName;
    QString checklistTitle;
    QString firmware;
    bool deviceOnline = false;
    bool wantConnected = false;
    bool boardScheduleEnabled = false;
    bool boardVoice = true;
    bool loadingLocal = false;
    int boardScheduleInterval = 60;
    int boardPendingAck = 0;
    qint64 lastRxMs = 0;
    qint64 lastReconnectMs = 0;
    qint64 lastResultTs = 0;
    int statTotal = 0;
    int statNormal = 0;
    int statReview = 0;
    int statAlert = 0;
    int statUnknown = 0;
    QSet<QString> seenEvents;
    QSet<QString> seenQaKeys;
    QMap<QString, QJsonObject> ackStore;
    QMap<QString, QJsonObject> taskById;
    QStringList taskIds;
};

#endif // PINECAM_H