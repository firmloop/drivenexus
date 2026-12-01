#include "mqtt.h"
#include "ui_mqtt.h"

MQTT::MQTT(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::MQTT),set("config.ini",QSettings::IniFormat)
{
    ui->setupUi(this);
    initUi(); // 初始化窗口的函数




}

MQTT::~MQTT()
{
    delete ui;
}

void MQTT::initUi()
{
    // 设置 服务器 白色
    ui->label_server->setStyleSheet( "color:white;") ;
    ui->label_upload->setStyleSheet( "color:white;") ;
    ui->label_download->setStyleSheet( "color:white;") ;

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


    // 如果MQTT 中有server 这个key ， 就说明 我们配置文件里面有server，已经保存了信息， 我们只需要加载即可
    if(set.contains("MQTT/server")) // 在 config.ini 进行搜索，找到和没有找到两种
    {
        QString mqttserver = set.value("MQTT/server").toString();
        QString upload     = set.value("MQTT/upload").toString();
        QString download   = set.value("MQTT/download").toString();

        ui->comboBox_server->addItem(mqttserver);
        ui->comboBox_upload->addItem(upload);
        ui->comboBox_download->addItem(download);
    }
    else
    {
        QString mqttserver = "broker.emqx.io";
        QString upload     = "STM32V9/UPLoad/6703401957694950066AFF51";
        QString download   = "STM32V9/DownLoad/6703401957694950066AFF51";

        ui->comboBox_server->addItem(mqttserver);
        ui->comboBox_upload->addItem(upload);
        ui->comboBox_download->addItem(download);
        set.setValue("MQTT/server",mqttserver);
        set.setValue("MQTT/upload",upload);
        set.setValue("MQTT/download",download);
    }




    ui->pushButton_open->setStyleSheet(
        "QPushButton{border-radius:5px;background-color: white;} " // 正常状态
        "QPushButton:pressed{color:white;background-color: #5354cb;} "          // 按压状态
        "QPushButton:checked{color:white;background-color: #5354cb;} "          // 选中状态
        );

}

void MQTT::mqtt_stateChanged_slot(QMqttClient::ClientState state)
{
    //qDebug() << "ClientState:" << state ;
    if(state == QMqttClient::Connecting)
    {
        qDebug() << "mqttclient connectting mqttserver..." ;
        ui->comboBox_server->setEnabled(false); // 不可操作
        ui->comboBox_upload->setEnabled(false); // 不可操作
        ui->comboBox_download->setEnabled(false); // 不可操作
    }
    else if(state == QMqttClient::Connected)
    {
        qDebug() << "mqttclient connected mqttserver" ;
        ui->pushButton_open->setText(tr("断开连接"));

        // 订阅主题
        QMqttSubscription *sub =  mqttclient->subscribe(ui->comboBox_upload->currentText());
        if(sub == nullptr)  // 订阅失败
        {
            qDebug() << "mqttclient subscribe failed";
        }
        else
        {
            qDebug() << "mqttclient subscribe ok";
        }
    }
    else if(state == QMqttClient::Disconnected)
    {
        qDebug() << "mqttclient disconnected mqttserver" ;
        ui->pushButton_open->setText(tr("连接服务器"));
        ui->comboBox_server->setEnabled(true); // 可操作
        ui->comboBox_upload->setEnabled(true); // 可操作
        ui->comboBox_download->setEnabled(true); // 可操作

        // 取消订阅
        mqttclient->unsubscribe(ui->comboBox_upload->currentText());

        if(mqttclient != nullptr)
        {
            mqttclient->cleanSession();
            mqttclient->deleteLater();
            mqttclient=nullptr;
        }

    }

}

void MQTT::mqtt_messageReceived_slot(const QByteArray &message, const QMqttTopicName &topic)
{

    // 判断主题
    if(topic.name() == ui->comboBox_upload->currentText()) // 主题匹配
    {
        qDebug() << "topic.name:" << topic.name();
        qDebug() << "   message:" << message;
        QJsonDocument jsonstr =  QJsonDocument::fromJson(message) ; // 把message 转换成 json字符串
        if(!jsonstr.isNull()) // 判断不为空
        {
            // 收到了正确的数据
            QJsonObject jsonObject =  jsonstr.object() ; // 解析一个json对象， 就是解析json字符串
            QJsonValue jsonTP =  jsonObject.value("TP"); // 获取温度的值
            QJsonValue jsonRH =  jsonObject.value("RH"); // 获取湿度的值
            QJsonValue jsonVO =  jsonObject.value("VO"); // 获取系统电压的值
            QJsonValue jsonCU =  jsonObject.value("CU"); // 获取系统电流的值
            QJsonValue jsonPW =  jsonObject.value("PW"); // 获取系统功率的值
            QJsonValue jsonVR =  jsonObject.value("VR"); // 获取电位器的值
            QJsonValue jsonCPU =  jsonObject.value("CPU"); // 获取CPU温度的值
            if(!jsonTP.isNull()) // 有温度的值
            {
                ui->pushButton_temp->setText(QString::asprintf("%.1f",jsonTP.toInt()/100.0) + "℃" );
            }
            if(!jsonRH.isNull()) // 有湿度的值
            {
                ui->pushButton_hum->setText(QString::asprintf("%.1f",jsonRH.toInt()/100.0) + "%" );
            }
            if(!jsonVO.isNull()) // 有系统电压的值
            {
                ui->pushButton_vol->setText(QString::asprintf("%.2f",jsonVO.toInt()/100.0) + "V" );
            }
            if(!jsonCU.isNull()) // 有系统电流的值
            {
                ui->pushButton_cur->setText(QString::asprintf("%.0f",jsonCU.toInt()/1.0) + "mA" );
            }
            if(!jsonPW.isNull()) // 有系统功率的值
            {
                ui->pushButton_pw->setText(QString::asprintf("%.2f",jsonPW.toInt()/1000.0) + "W" );
            }
            if(!jsonVR.isNull()) // 有电位器的值
            {
                ui->pushButton_vr->setText(QString::asprintf("%.2f",jsonVR.toInt()/100.0) + "V" );
            }
            if(!jsonCPU.isNull()) // 有CPU温度的值
            {
                ui->pushButton_cpu->setText(QString::asprintf("%.1f",jsonCPU.toInt()/100.0) + "℃" );
            }
        }

    }

}

void MQTT::on_pushButton_open_clicked(bool checked)
{
    if(checked) // 为真， 链接服务器
    {
        mqttclient = new QMqttClient(this); // 创建1个mqtt对象
        mqttclient->setHostname(ui->comboBox_server->currentText()); // 设置服务器信息 broker.emqx.io
        mqttclient->setPort(1883); // 设置服务器的端口号

        // 设置心跳包
        mqttclient->setKeepAlive(60) ; // 启动保持链接

        // 设置信号处理函数
        connect(mqttclient,&QMqttClient::stateChanged,this,&MQTT::mqtt_stateChanged_slot);
        connect(mqttclient,&QMqttClient::messageReceived,this,&MQTT::mqtt_messageReceived_slot);

        qDebug() << "自动生成的客户端ID:" << mqttclient->clientId();
        // 链接服务器
        mqttclient->connectToHost();




    }
    else // 断开服务器的链接
    {
        if(mqttclient != nullptr)
        {
            mqttclient->disconnectFromHost() ; // 断开链接
        }

    }


}


void MQTT::on_pushButton_led1_clicked(bool checked)
{
    QJsonObject cmd_json;
    // {LED1:true}  led1 on
    // {LED1:false}  led1 off
    if(checked) // 为真， led1 on
    {
        cmd_json.insert("LED1",true);
        ui->pushButton_led1->setStyleSheet("QPushButton{background-image: url(:/images/led1on.png);"
                                           "border: none; }");
    }
    else // led1 off
    {
        cmd_json.insert("LED1",false);
        ui->pushButton_led1->setStyleSheet("QPushButton{background-image: url(:/images/led1off.png);"
                                           "border: none; }");
    }
    QJsonDocument doc; // 定义1个json字符串
    doc.setObject(cmd_json) ; // 初始化1个json字符串
    QByteArray cmdArray =  doc.toJson(QJsonDocument::Compact) ; // 把json字符串 转换成 bytearray
    if(mqttclient != nullptr)
    {
        mqttclient->publish(ui->comboBox_download->currentText(),cmdArray); // 发送数据
    }
}


void MQTT::on_pushButton_led2_clicked(bool checked)
{
    QJsonObject cmd_json;
    // {LED2:true}  led2 on
    // {LED2:false}  led2 off
    if(checked) // 为真， led2 on
    {
        cmd_json.insert("LED2",true);
        ui->pushButton_led2->setStyleSheet("QPushButton{background-image: url(:/images/led2on.png);"
                                           "border: none; }");
    }
    else // led2 off
    {
        cmd_json.insert("LED2",false);
        ui->pushButton_led2->setStyleSheet("QPushButton{background-image: url(:/images/led2off.png);"
                                           "border: none; }");
    }
    QJsonDocument doc; // 定义1个json字符串
    doc.setObject(cmd_json) ; // 初始化1个json字符串
    QByteArray cmdArray =  doc.toJson(QJsonDocument::Compact) ; // 把json字符串 转换成 bytearray
    if(mqttclient != nullptr)
    {
        mqttclient->publish(ui->comboBox_download->currentText(),cmdArray); // 发送数据
    }

}


void MQTT::on_pushButton_beep_clicked(bool checked)
{
    QJsonObject cmd_json;
    // {BEEP:true}   beep on
    // {BEEP:false}  beep off
    if(checked) // 为真， beep on
    {
        cmd_json.insert("BEEP",true);
        ui->pushButton_beep->setStyleSheet("QPushButton{background-image: url(:/images/beepon.png);"
                                           "border: none; }");
    }
    else // beep off
    {
        cmd_json.insert("BEEP",false);
        ui->pushButton_beep->setStyleSheet("QPushButton{background-image: url(:/images/beepoff.png);"
                                           "border: none; }");
    }
    QJsonDocument doc; // 定义1个json字符串
    doc.setObject(cmd_json) ; // 初始化1个json字符串
    QByteArray cmdArray =  doc.toJson(QJsonDocument::Compact) ; // 把json字符串 转换成 bytearray
    if(mqttclient != nullptr)
    {
        mqttclient->publish(ui->comboBox_download->currentText(),cmdArray); // 发送数据
    }

}


void MQTT::on_pushButton_relay_clicked(bool checked)
{
    QJsonObject cmd_json;
    // {RELAY:true}   relay on
    // {RELAY:false}  relay off
    if(checked) // 为真， relay on
    {
        cmd_json.insert("RELAY",true);
        ui->pushButton_relay->setStyleSheet("QPushButton{background-image: url(:/images/relayon.png);"
                                           "border: none; }");
    }
    else // relay off
    {
        cmd_json.insert("RELAY",false);
        ui->pushButton_relay->setStyleSheet("QPushButton{background-image: url(:/images/relayoff.png);"
                                           "border: none; }");
    }
    QJsonDocument doc; // 定义1个json字符串
    doc.setObject(cmd_json) ; // 初始化1个json字符串
    QByteArray cmdArray =  doc.toJson(QJsonDocument::Compact) ; // 把json字符串 转换成 bytearray
    if(mqttclient != nullptr)
    {
        mqttclient->publish(ui->comboBox_download->currentText(),cmdArray); // 发送数据
    }

}


void MQTT::on_comboBox_upload_currentTextChanged(const QString &arg1)
{
    set.setValue("MQTT/upload",ui->comboBox_upload->currentText());
}


void MQTT::on_comboBox_server_currentTextChanged(const QString &arg1)
{
    set.setValue("MQTT/server",ui->comboBox_server->currentText());
}


void MQTT::on_comboBox_download_currentTextChanged(const QString &arg1)
{
    set.setValue("MQTT/download",ui->comboBox_download->currentText());
}

