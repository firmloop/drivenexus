#ifndef MODBUS_H
#define MODBUS_H
#pragma execution_character_set("utf-8")
#include <QWidget>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QDebug>
#include <QMessageBox>
#include <QTimer>
#include <QMutex>
#include <QMutexLocker>


QT_BEGIN_NAMESPACE
namespace Ui {
class Widget;
}
QT_END_NAMESPACE

class Widget : public QWidget
{
    Q_OBJECT

public:
    Widget(QWidget *parent = nullptr);
    ~Widget();
    void initUi(); // 初始化窗口的函数
    bool cmdStatus(quint8 src_cmd[],quint8 n);
    bool cmdReadBytes(quint8 readData[],quint8 n);

private slots:

    void timer_timeout_slot();

    void on_pushButton_reflush_clicked();

    void on_pushButton_open_clicked(bool checked);

    void on_pushButton_led1_clicked(bool checked);

    void on_pushButton_led2_clicked(bool checked);

    void on_pushButton_beep_clicked(bool checked);

    void on_pushButton_relay_clicked(bool checked);

    void on_listWidget_clicked(const QModelIndex &index);

private:
    Ui::Widget *ui;
    QSerialPort *serial = nullptr ; // 定义1个串口指针
    quint8 cmdConBit = 0 ; // 硬件控制的位
    QTimer  * timer = nullptr ; // 定义1个定时器， 计时2秒
    QMutex mutex; // 创建1把互斥锁



};
#endif // MODBUS_H
