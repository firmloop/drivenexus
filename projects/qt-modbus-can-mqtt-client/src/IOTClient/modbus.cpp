#include "modbus.h"
#include "ui_modbus.h"

#include "canopen.h"
#include "mqtt.h"
#include "pinecam.h"

Widget::Widget(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::Widget)
{
    ui->setupUi(this);
    this->initUi();// 初始化窗体

    QList<QSerialPortInfo> serialPorts =  QSerialPortInfo::availablePorts() ;
    foreach (QSerialPortInfo port, serialPorts) {
        qDebug() <<"串口名  ：" << port.portName() ;
        qDebug() <<"串口描述：" << port.description() ;
        ui->comboBox->addItem(port.portName() + " #" + port.description(),QVariant(port.portName()));
    }

    // 定义1个定时器， 每隔2秒刷新一次
    timer =  new QTimer(this) ;
    // 设置信号处理函数
    connect(timer,&QTimer::timeout,this,&Widget::timer_timeout_slot);



}

Widget::~Widget()
{
    delete ui;
}








void Widget::on_pushButton_open_clicked(bool checked)
{
    if(checked) // 为真
    {
        qDebug() << "portName=" << ui->comboBox->currentData().toString() ;
        serial =  new QSerialPort(this);
        serial->setPortName(ui->comboBox->currentData().toString());
        // 打开串口
        if(serial->open(QIODevice::ReadWrite) ) // 可读可写的方式打开串口
        {
            ui->pushButton_open->setText(tr("关闭串口"));
            ui->comboBox->setEnabled(false); // 下拉列表不可操作
            serial->setBaudRate(QSerialPort::Baud115200) ; // 设置波特率
            serial->setParity(QSerialPort::NoParity) ; // 无校验
            serial->setDataBits(QSerialPort::Data8) ; //  8个数据位
            serial->setStopBits(QSerialPort::OneStop) ; // 1个停止位
            serial->setFlowControl(QSerialPort::NoFlowControl); // 无硬件流控
            serial->setReadBufferSize(1); // 重点 重点 重点 , 接收缓存区1个字节， 收到1个字节就发送信号，readReady信号

            // 启动定时器
            if(timer != nullptr)
            {
                timer->start(2000) ; // 2秒触发一次
            }
        }
        else
        {
            if(serial != nullptr)
            {
                serial->close() ;
                serial->deleteLater();
                serial = nullptr ;
            }
            ui->pushButton_open->setText(tr("打开串口"));
            ui->comboBox->setEnabled(true); // 下拉列表可操作
            ui->pushButton_open->setChecked(false); // 抬起按钮
            QMessageBox::warning(this,tr("打开串口失败"),tr("串口被别的进程占用，关闭别的进程后再打开    "));
            return;

        }

    }
    else
    {
        if(serial != nullptr)
        {
            serial->close() ;
            serial->deleteLater();
            serial = nullptr ;
        }
        ui->pushButton_open->setText(tr("打开串口"));
        ui->comboBox->setEnabled(true); // 下拉列表可操作
        // 启动定时器
        if(timer != nullptr)
        {
            timer->stop() ; // 关闭定时器
        }
    }
}

void Widget::on_pushButton_reflush_clicked()
{
    ui->comboBox->clear();
    QList<QSerialPortInfo> serialPorts =  QSerialPortInfo::availablePorts() ;
    foreach (QSerialPortInfo port, serialPorts) {
        qDebug() <<"串口名  ：" << port.portName() ;
        qDebug() <<"串口描述：" << port.description() ;
        ui->comboBox->addItem(port.portName() + " #" + port.description(),QVariant(port.portName()));
    }

}


//数组首地址、数组长度-2（不包含校验玛）
unsigned int make_crc(unsigned char *puchMsg,unsigned int usDataLen)
{
    unsigned char i;
    unsigned int  crc=0XFFFF;
    while(usDataLen--!=0)
    {
        crc=crc^(*puchMsg);
        for(i=0;i<8;i++){if((crc&0x0001)==1){crc=crc>>1;crc^=0XA001;}else{crc=crc>>1;}}
        puchMsg++;
    }
    return(crc);
}

// 返回真 ： 表示命令发送成功
// 返回假 ： 表示命令发送失败
bool Widget::cmdStatus(quint8 src_cmd[],quint8 n)
{
    quint8 dst_cmd[128];

    // 在 115200 的波特率下发送 100 字节需要约 6.944 毫秒。
    if (!serial->waitForReadyRead(1000))  return false;
    QByteArray data = serial->readAll();
    while (serial->waitForReadyRead(10))
        data += serial->readAll();

    for(qint32 i=0;i<data.size();i++)
    {
        dst_cmd[i] =  quint8(data.at(i)) ;// 数据入队
        qDebug("->:0x%02x",quint8(data.at(i)) );
    }
    if( memcmp(src_cmd,dst_cmd,n) == 0 )
    {
        return true;
    }
    else
    {
        qDebug() << "cmdStatus memcpy failed";
        return false;
    }
}

// 成功读取返回 ： true
// 失败读取返回 ： false
bool Widget::cmdReadBytes(quint8 readData[],quint8 n)
{
    // 在 115200 的波特率下发送 100 字节需要约 6.944 毫秒。
    if (!serial->waitForReadyRead(1000))  return false;
    QByteArray data = serial->readAll();
    while (serial->waitForReadyRead(10))
        data += serial->readAll();

    for(qint32 i=0;i<data.size();i++)
    {
        readData[i] =  quint8(data.at(i)) ;// 数据入队
        qDebug("->:0x%02x",quint8(data.at(i)) );
    }
    quint16 recv_crc = (readData[n-1] << 8) | readData[n-2] ;
    quint16 calc_crc = make_crc(readData,n-2);// 计算出的crc
    qDebug("recv_crc = %#x",recv_crc)  ;
    qDebug("calc_crc = %#x",calc_crc)  ;
    if( recv_crc == calc_crc  )
    {
        return true;
    }
    else
    {
        static qint32 count  =0 ;
        qDebug("crc校验失败次数:%d",++count)  ;
        return false;
    }

}



void Widget::on_pushButton_led1_clicked(bool checked)
{
    QMutexLocker locker(&mutex) ; // 上锁 函数返回后，自动释放锁

    if(checked) // led1 on
    {
        quint8 cmd[] = {0x01,0x06,0x00,0x00,0x00,0x00,0x00,0x00};
        cmdConBit = cmdConBit | (1<<0); // led1 on
        cmd[5] = cmdConBit ;
        quint16 crc16 = make_crc(cmd,6);
        cmd[6] = crc16&0xff ; // 得到低8位
        cmd[7] = crc16>>8 ;   // 得到高8位
        if(serial != nullptr)
        {
            serial->write((char *)cmd,8) ;
            if(cmdStatus(cmd,8)) // 为真  , 命令发送成功
            {
                qDebug() << "led1 on" ;
                ui->pushButton_led1->setStyleSheet("QPushButton{background-image: url(:/images/led1on.png);"
                                                   "border: none; }");

            }
            else
            {
                ui->pushButton_led1->setChecked(false); // 按钮抬起
                qDebug() << "led1 cmd failed" ;
                return ;
            }

        }


    }
    else // led1 off
    {
        quint8 cmd[] = {0x01,0x06,0x00,0x00,0x00,0x00,0x00,0x00};
        cmdConBit = cmdConBit & (~(1<<0)) ; // led1 off
        cmd[5] = cmdConBit ;
        quint16 crc16 = make_crc(cmd,6);
        cmd[6] = crc16&0xff ; // 得到低8位
        cmd[7] = crc16>>8 ;   // 得到高8位
        if(serial != nullptr)
        {
            serial->write((char *)cmd,8) ;
            if(cmdStatus(cmd,8)) // 为真  , 命令发送成功
            {
                qDebug() << "led1 off" ;
                ui->pushButton_led1->setStyleSheet("QPushButton{background-image: url(:/images/led1off.png);"
                                                   "border: none; }");

            }
            else
            {
                ui->pushButton_led1->setChecked(false); // 按钮抬起
                qDebug() << "led1 cmd failed" ;
                return ;
            }

        }

    }
}


void Widget::on_pushButton_led2_clicked(bool checked)
{
    QMutexLocker locker(&mutex) ; // 上锁 函数返回后，自动释放锁
    if(checked) // led2 on
    {
        quint8 cmd[] = {0x01,0x06,0x00,0x00,0x00,0x00,0x00,0x00};
        cmdConBit = cmdConBit | (1<<1); // led2 on
        cmd[5] = cmdConBit ;
        quint16 crc16 = make_crc(cmd,6);
        cmd[6] = crc16&0xff ; // 得到低8位
        cmd[7] = crc16>>8 ;   // 得到高8位
        if(serial != nullptr)
        {
            serial->write((char *)cmd,8) ;
            if(cmdStatus(cmd,8)) // 为真  , 命令发送成功
            {
                qDebug() << "led2 on" ;
                ui->pushButton_led2->setStyleSheet("QPushButton{background-image: url(:/images/led2on.png);"
                                                   "border: none; }");

            }
            else
            {
                ui->pushButton_led2->setChecked(false); // 按钮抬起
                qDebug() << "led2 cmd failed" ;
                return ;
            }

        }


    }
    else // led2 off
    {
        quint8 cmd[] = {0x01,0x06,0x00,0x00,0x00,0x00,0x00,0x00};
        cmdConBit = cmdConBit & (~(1<<1)) ; // led2 off
        cmd[5] = cmdConBit ;
        quint16 crc16 = make_crc(cmd,6);
        cmd[6] = crc16&0xff ; // 得到低8位
        cmd[7] = crc16>>8 ;   // 得到高8位
        if(serial != nullptr)
        {
            serial->write((char *)cmd,8) ;
            if(cmdStatus(cmd,8)) // 为真  , 命令发送成功
            {
                qDebug() << "led2 off" ;
                ui->pushButton_led2->setStyleSheet("QPushButton{background-image: url(:/images/led2off.png);"
                                                   "border: none; }");

            }
            else
            {
                ui->pushButton_led2->setChecked(false); // 按钮抬起
                qDebug() << "led2 cmd failed" ;
                return ;
            }

        }

    }

}


void Widget::on_pushButton_beep_clicked(bool checked)
{
    QMutexLocker locker(&mutex) ; // 上锁 函数返回后，自动释放锁
    if(checked) // beep on
    {
        quint8 cmd[] = {0x01,0x06,0x00,0x00,0x00,0x00,0x00,0x00};
        cmdConBit = cmdConBit | (1<<2); // beep on
        cmd[5] = cmdConBit ;
        quint16 crc16 = make_crc(cmd,6);
        cmd[6] = crc16&0xff ; // 得到低8位
        cmd[7] = crc16>>8 ;   // 得到高8位
        if(serial != nullptr)
        {
            serial->write((char *)cmd,8) ;
            if(cmdStatus(cmd,8)) // 为真  , 命令发送成功
            {
                qDebug() << "beep on" ;
                ui->pushButton_beep->setStyleSheet("QPushButton{background-image: url(:/images/beepon.png);"
                                                   "border: none; }");

            }
            else
            {
                ui->pushButton_beep->setChecked(false); // 按钮抬起
                qDebug() << "beep cmd failed" ;
                return ;
            }

        }


    }
    else // beep off
    {
        quint8 cmd[] = {0x01,0x06,0x00,0x00,0x00,0x00,0x00,0x00};
        cmdConBit = cmdConBit & (~(1<<2)) ; // beep off
        cmd[5] = cmdConBit ;
        quint16 crc16 = make_crc(cmd,6);
        cmd[6] = crc16&0xff ; // 得到低8位
        cmd[7] = crc16>>8 ;   // 得到高8位
        if(serial != nullptr)
        {
            serial->write((char *)cmd,8) ;
            if(cmdStatus(cmd,8)) // 为真  , 命令发送成功
            {
                qDebug() << "beep off" ;
                ui->pushButton_beep->setStyleSheet("QPushButton{background-image: url(:/images/beepoff.png);"
                                                   "border: none; }");

            }
            else
            {
                ui->pushButton_beep->setChecked(false); // 按钮抬起
                qDebug() << "beep cmd failed" ;
                return ;
            }

        }

    }

}


void Widget::on_pushButton_relay_clicked(bool checked)
{
    QMutexLocker locker(&mutex) ; // 上锁 函数返回后，自动释放锁
    if(checked) // relay on
    {
        quint8 cmd[] = {0x01,0x06,0x00,0x00,0x00,0x00,0x00,0x00};
        cmdConBit = cmdConBit | (1<<3); // relay on
        cmd[5] = cmdConBit ;
        quint16 crc16 = make_crc(cmd,6);
        cmd[6] = crc16&0xff ; // 得到低8位
        cmd[7] = crc16>>8 ;   // 得到高8位
        if(serial != nullptr)
        {
            serial->write((char *)cmd,8) ;
            if(cmdStatus(cmd,8)) // 为真  , 命令发送成功
            {
                qDebug() << "relay on" ;
                ui->pushButton_relay->setStyleSheet("QPushButton{background-image: url(:/images/relayon.png);"
                                                   "border: none; }");

            }
            else
            {
                ui->pushButton_relay->setChecked(false); // 按钮抬起
                qDebug() << "relay cmd failed" ;
                return ;
            }

        }


    }
    else // relay off
    {
        quint8 cmd[] = {0x01,0x06,0x00,0x00,0x00,0x00,0x00,0x00};
        cmdConBit = cmdConBit & (~(1<<3)) ; // relay off
        cmd[5] = cmdConBit ;
        quint16 crc16 = make_crc(cmd,6);
        cmd[6] = crc16&0xff ; // 得到低8位
        cmd[7] = crc16>>8 ;   // 得到高8位
        if(serial != nullptr)
        {
            serial->write((char *)cmd,8) ;
            if(cmdStatus(cmd,8)) // 为真  , 命令发送成功
            {
                qDebug() << "relay off" ;
                ui->pushButton_relay->setStyleSheet("QPushButton{background-image: url(:/images/relayoff.png);"
                                                   "border: none; }");

            }
            else
            {
                ui->pushButton_relay->setChecked(false); // 按钮抬起
                qDebug() << "relay cmd failed" ;
                return ;
            }

        }

    }

}

void Widget::timer_timeout_slot()
{
    QMutexLocker locker(&mutex) ; // 上锁 函数返回后，自动释放锁
    //qDebug() << "timer_timeout_slot" ;

    quint8 cmd[] = { 0x01,0x03,0x00,0x01,0x00,0x07,0x00,0x00};
    quint16 crc16 = make_crc(cmd,6);
    cmd[6] = crc16&0xff ; // 得到低8位
    cmd[7] = crc16>>8 ;   // 得到高8位
    quint8 readData[128]={0};
    if(serial != nullptr)
    {
        serial->write((char *)cmd,8) ;
        if(cmdReadBytes(readData,19)) // 如果返回为真， 收到了数据并且校验成功
        {
            qDebug()<< "data recv ok";
            quint16 temp = (readData[3] << 8) | readData[4] ;  // 温度
            quint16 hum  = (readData[5] << 8) | readData[6] ;  // 湿度
            quint16 vol  = (readData[7] << 8) | readData[8] ;// 系统电压
            quint16 cur  = (readData[9] << 8) | readData[10] ;// 系统电流
            quint16 pw   = (readData[11] << 8) | readData[12] ;// 系统功率
            quint16 vr   = (readData[13] << 8) | readData[14] ; // 电位器
            quint16 cpu  = (readData[15] << 8) | readData[16] ;  // cpu

            ui->pushButton_temp->setText(QString::asprintf("%.1f",temp/100.0) + "℃" );
            ui->pushButton_hum->setText(QString::asprintf("%.1f",hum/100.0) + "%" );
            ui->pushButton_cpu->setText(QString::asprintf("%.1f",cpu/100.0) + "℃" );
            ui->pushButton_vr->setText(QString::asprintf("%.2f",vr/100.0) + "V" );
            ui->pushButton_vol->setText(QString::asprintf("%.2f",vol/100.0) + "V" );
            ui->pushButton_cur->setText(QString::asprintf("%.0f",cur/1.0) + "mA" );
            ui->pushButton_pw->setText(QString::asprintf("%.2f",pw/1000.0) + "W" );
        }
        else
        {
            qDebug()<< "serial timeout";
        }

    }


}



void Widget::initUi()
{
    // 绘制背景图片
    QPalette PAllbackground = this->palette();
    QImage ImgAllbackground(QString::fromUtf8(":/images/back.png"));
    QImage pix = ImgAllbackground.scaled(this->size(),Qt::IgnoreAspectRatio);
    PAllbackground.setBrush(QPalette::Window, QBrush(pix));
    this->setPalette(PAllbackground);

    // 设置 tabwidget 透明
    ui->tabWidget->setStyleSheet("QTabWidget::pane { background: transparent;border: none; }");
    ui->tabWidget->tabBar()->hide() ; // 隐藏标签项
    ui->tabWidget->setCurrentIndex(0); // 默认选择第1页

    // 设置 串口号显示 白色
    ui->label->setStyleSheet( "color:white;") ;

    ui->pushButton_led1->setStyleSheet("QPushButton{background-image: url(:/images/led1off.png);"
                                       "border: none; }");

    ui->pushButton_led2->setStyleSheet("QPushButton{background-image: url(:/images/led2off.png);"
                                       "border: none; }");

    ui->pushButton_beep->setStyleSheet("QPushButton{background-image: url(:/images/beepoff.png);"
                                       "border: none; }");

    ui->pushButton_relay->setStyleSheet("QPushButton{background-image: url(:/images/relayoff.png);"
                                        "border: none; }");

    ui->pushButton_temp->setStyleSheet("QPushButton{background-image: url(:/images/temp.png);"
                                       "color:white;"
                                       "text-align: right; padding-right: 15px;padding-top: 30px;"
                                       "border: none; }");

    QFont font;
    font.setFamily(QString::fromUtf8("Microsoft YaHei"));
    font.setPointSize(16);
    font.setBold(true);
    ui->pushButton_temp->setFont(font);

    ui->pushButton_hum->setStyleSheet("QPushButton{background-image: url(:/images/hum.png);"
                                      "color:white;"
                                      "text-align: right; padding-right: 12px;padding-top: 30px;"
                                      "border: none; }");
    ui->pushButton_hum->setFont(font);

    ui->pushButton_cpu->setStyleSheet("QPushButton{background-image: url(:/images/cpu.png);"
                                      "color:white;"
                                      "text-align: right; padding-right: 12px;padding-top: 30px;"
                                      "border: none; }");
    ui->pushButton_cpu->setFont(font);

    ui->pushButton_vr->setStyleSheet("QPushButton{background-image: url(:/images/vr.png);"
                                     "color:white;"
                                     "text-align: right; padding-right: 15px;padding-top: 30px;"
                                     "border: none; }");
    ui->pushButton_vr->setFont(font);

    ui->pushButton_vol->setStyleSheet("QPushButton{background-image: url(:/images/vol.png);"
                                      "color:white;"
                                      "text-align: right; padding-right: 15px;padding-top: 30px;"
                                      "border: none; }");
    ui->pushButton_vol->setFont(font);

    ui->pushButton_cur->setStyleSheet("QPushButton{background-image: url(:/images/cur.png);"
                                      "color:white;"
                                      "text-align: right; padding-right: 12px;padding-top: 30px;"
                                      "border: none; }");
    ui->pushButton_cur->setFont(font);

    ui->pushButton_pw->setStyleSheet("QPushButton{background-image: url(:/images/pw.png);"
                                     "color:white;"
                                     "text-align: right; padding-right: 12px;padding-top: 30px;"
                                     "border: none; }");
    ui->pushButton_pw->setFont(font);

    // 设置 listwidget 的样式表
    ui->listWidget->setStyleSheet("QListWidget { background: transparent;"
                                  "border: none; "
                                  "outline: none;"
                                  "font-size: 22px; "
                                  "color: white; "
                                  "font-weight: bold;"
                                  "padding-left: 5px;"
                                  "padding-right: 5px;"
                                  "padding-top: 30px;}"

                                  "QListWidget::item { min-height: 80px;"
                                  "color:white;"
                                  "border: none; }"

                                  "QListWidget::item:selected {min-height: 80px;"
                                  "color:white;"
                                  "background: #5354cb;"
                                  "border: none; "
                                  "border-radius: 5px; }"
                                  );

    // 往下拉列表中添加元素 QListWidgetItem
    QListWidgetItem * modbus =  new QListWidgetItem(QIcon(":/images/modbus.png"),"STM32V9 | Modbus",ui->listWidget);
    ui->listWidget->addItem(modbus);
    QListWidgetItem * mqtt =  new QListWidgetItem(QIcon(":/images/mqtt.png"),"STM32V9 | MQTT",ui->listWidget);
    ui->listWidget->addItem(mqtt);
    QListWidgetItem * canopen =  new QListWidgetItem(QIcon(":/images/canopen.png"),"STM32V9 | CANOpen",ui->listWidget);
    ui->listWidget->addItem(canopen);
    QListWidgetItem * pinecam =  new QListWidgetItem(QIcon(":/images/mqtt.png"),"PineCAM | 巡检",ui->listWidget);
    ui->listWidget->addItem(pinecam);
    ui->listWidget->setCurrentItem(modbus);// 默认选择 modbus

    // 向 tabwidget 内添加界面
    MQTT * v9mqtt =  new MQTT(this);
    ui->tabWidget->addTab(v9mqtt,"V9MQTT");
    CANOpen * v9canopen =  new CANOpen(this);
    ui->tabWidget->addTab(v9canopen,"V9CANOpen");
    PineCAM * pinecampage =  new PineCAM(this);
    ui->tabWidget->addTab(pinecampage,"PineCAM");

    // 设置 tabwidget 透明
    ui->tabWidget->setStyleSheet("QTabWidget::pane { background: transparent;border: none; }");
    ui->tabWidget->tabBar()->hide() ; // 隐藏标签项
    ui->tabWidget->setCurrentIndex(0);

}


void Widget::on_listWidget_clicked(const QModelIndex &index)
{
    qDebug() << "on_listWidget_itemClicked" ;
    ui->tabWidget->setCurrentIndex(index.row()); // 选择子窗体
}

