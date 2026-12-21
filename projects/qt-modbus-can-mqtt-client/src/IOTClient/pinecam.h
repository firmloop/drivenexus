#ifndef PINECAM_H
#define PINECAM_H
#pragma execution_character_set("utf-8")

#include <QWidget>
#include <QtMqtt/QMqttClient>
#include <QJsonObject>
#include <QSettings>

class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;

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
    void on_pushButton_clear_clicked();

private:
    void appendLog(const QString &line);
    void updateFromPayload(const QJsonObject &obj);

    QSettings set;
    QMqttClient *mqttclient = nullptr;

    QLineEdit *editServer = nullptr;
    QLineEdit *editPort = nullptr;
    QLineEdit *editUpload = nullptr;
    QLineEdit *editDownload = nullptr;
    QPushButton *btnConnect = nullptr;
    QPushButton *btnCapture = nullptr;
    QPushButton *btnClear = nullptr;
    QLabel *labelState = nullptr;
    QLabel *labelLevel = nullptr;
    QLabel *labelNote = nullptr;
    QPlainTextEdit *logView = nullptr;
};

#endif // PINECAM_H