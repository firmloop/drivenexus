#ifndef PINECAM_H
#define PINECAM_H
#pragma execution_character_set("utf-8")

#include <QWidget>
#include <QtMqtt/QMqttClient>
#include <QJsonObject>
#include <QSet>
#include <QSettings>

class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QTableWidget;
class QTabWidget;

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
    void on_pushButton_summary_clicked();
    void on_pushButton_clear_clicked();
    void on_comboBox_task_currentIndexChanged(int index);

private:
    void appendLog(const QString &line);
    void updateFromPayload(const QJsonObject &obj);
    void applyCheckEvent(const QJsonObject &obj);
    void applySummaryEvent(const QJsonObject &obj);
    void applyGenericEvent(const QJsonObject &obj);
    bool sendJson(const QJsonObject &cmd, const QString &purpose);
    void resetLocalView();
    void updateStatsLabel();
    void addHistoryRow(const QString &timeStr, const QString &taskName, const QString &objName,
                       const QString &level, const QString &verdict, const QString &note);
    QString currentTaskId() const;
    QString taskNameForId(const QString &taskId) const;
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
    QComboBox *comboTask = nullptr;
    QPushButton *btnConnect = nullptr;
    QPushButton *btnCapture = nullptr;
    QPushButton *btnSummary = nullptr;
    QPushButton *btnClear = nullptr;
    QLabel *labelState = nullptr;
    QLabel *labelStats = nullptr;
    QLabel *labelLevel = nullptr;
    QLabel *labelNote = nullptr;
    QLabel *labelDetail = nullptr;
    QTabWidget *resultTabs = nullptr;
    QTableWidget *historyTable = nullptr;
    QPlainTextEdit *logView = nullptr;

    int statTotal = 0;
    int statNormal = 0;
    int statReview = 0;
    int statAlert = 0;
    int statUnknown = 0;
    QSet<QString> seenEvents;
};

#endif // PINECAM_H