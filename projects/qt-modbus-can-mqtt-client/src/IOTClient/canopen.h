#ifndef CANOPEN_H
#define CANOPEN_H
#pragma execution_character_set("utf-8")
#include <QWidget>
#include <QtMqtt/QMqttClient>
#include "api/candle.h"
#include <QtConcurrent>
#include <QTimer>

namespace Ui {
class CANOpen;
}

struct CanDevice
{
    candle_handle handle;
    uint32_t id;
    QString name;
    QString desc; // 驱动描述
};

class CANOpen : public QWidget
{
    Q_OBJECT

public:
    explicit CANOpen(QWidget *parent = nullptr);
    ~CANOpen();
    void initUi(); // 初始化窗口的函数
    void readMessage();

signals:
    void receivedCanData(quint32 id,quint8 dlc,QByteArray data);
private slots:
    void receivedCanData_slot(quint32 id,quint8 dlc,QByteArray data);

    void timer_timeout_slot();

    void on_pushButton_reflush_clicked();

    void on_pushButton_open_clicked(bool checked);

    void on_pushButton_led1_clicked(bool checked);

    void on_pushButton_led2_clicked(bool checked);

    void on_pushButton_beep_clicked(bool checked);

    void on_pushButton_relay_clicked(bool checked);

private:
    Ui::CANOpen *ui;
    QList<CanDevice> candevices ; // 定义1个 CanDevice 链表
    QFuture<void> future ; // 定义1个函数 模版类
    quint8 cmdConBit = 0 ; // 硬件控制的位
    QTimer *timer;  // 定义1个定时器

};

#endif // CANOPEN_H
