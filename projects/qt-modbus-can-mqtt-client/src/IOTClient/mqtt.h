#ifndef MQTT_H
#define MQTT_H
#pragma execution_character_set("utf-8")
#include <QWidget>
#include <QtMqtt/QMqttClient>
#include <QDebug>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>

namespace Ui {
class MQTT;
}

class MQTT : public QWidget
{
    Q_OBJECT

public:
    explicit MQTT(QWidget *parent = nullptr);
    ~MQTT();
    void initUi(); // 初始化窗口的函数

private slots:
    void mqtt_stateChanged_slot(QMqttClient::ClientState state);

    void mqtt_messageReceived_slot(const QByteArray &message, const QMqttTopicName &topic);

    void on_pushButton_open_clicked(bool checked);

    void on_pushButton_led1_clicked(bool checked);

    void on_pushButton_led2_clicked(bool checked);

    void on_pushButton_beep_clicked(bool checked);

    void on_pushButton_relay_clicked(bool checked);

    void on_comboBox_upload_currentTextChanged(const QString &arg1);

    void on_comboBox_server_currentTextChanged(const QString &arg1);

    void on_comboBox_download_currentTextChanged(const QString &arg1);

private:
    Ui::MQTT *ui;
    QMqttClient *mqttclient = nullptr ; // 定义1个 mqtt客户端
    QSettings set;
};

#endif // MQTT_H
