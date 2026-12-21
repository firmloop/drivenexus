#include "pinecam.h"

#include <QDateTime>
#include <QFont>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QJsonValue>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QDebug>

PineCAM::PineCAM(QWidget *parent)
    : QWidget(parent)
    , set("config.ini", QSettings::IniFormat)
{
    initUi();
}

PineCAM::~PineCAM()
{
}

void PineCAM::initUi()
{
    QVBoxLayout *root = new QVBoxLayout(this);
    root->setContentsMargins(20, 16, 20, 18);
    root->setSpacing(10);

    QLabel *title = new QLabel(tr("松果 CAM 现场巡检"), this);
    QFont titleFont;
    titleFont.setFamily("Microsoft YaHei");
    titleFont.setPointSize(16);
    titleFont.setBold(true);
    title->setFont(titleFont);
    title->setStyleSheet("color:white;");
    root->addWidget(title);

    QLabel *subtitle = new QLabel(
        tr("订阅 PINECAM/UPLoad/<deviceId> 接收看图结果；点击“拍照巡检”向 PINECAM/DownLoad/<deviceId> 下发 captureNow。"),
        this);
    subtitle->setWordWrap(true);
    subtitle->setStyleSheet("color:#c9d1dc;");
    root->addWidget(subtitle);

    QFormLayout *form = new QFormLayout;
    form->setHorizontalSpacing(12);
    form->setVerticalSpacing(8);
    form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);

    auto makeLabel = [this](const QString &text) {
        QLabel *label = new QLabel(text, this);
        label->setStyleSheet("color:white;");
        return label;
    };
    auto makeEdit = [this](const QString &text) {
        QLineEdit *edit = new QLineEdit(text, this);
        edit->setMinimumWidth(360);
        edit->setStyleSheet("QLineEdit{background:white;color:#111;padding:4px;border-radius:4px;}");
        return edit;
    };

    editServer = makeEdit(set.value("PineCAM/server", "broker.emqx.io").toString());
    editPort = makeEdit(set.value("PineCAM/port", "1883").toString());
    editPort->setMaximumWidth(100);
    editUpload = makeEdit(set.value("PineCAM/upload", "PINECAM/UPLoad/maixcam2-943c").toString());
    editDownload = makeEdit(set.value("PineCAM/download", "PINECAM/DownLoad/maixcam2-943c").toString());

    form->addRow(makeLabel(tr("MQTT 服务器")), editServer);
    form->addRow(makeLabel(tr("端口")), editPort);
    form->addRow(makeLabel(tr("上行主题（订阅）")), editUpload);
    form->addRow(makeLabel(tr("下行主题（发布）")), editDownload);
    root->addLayout(form);

    QHBoxLayout *buttonRow = new QHBoxLayout;
    buttonRow->setSpacing(10);

    btnConnect = new QPushButton(tr("连接服务器"), this);
    btnConnect->setCheckable(true);
    btnConnect->setMinimumHeight(36);
    btnConnect->setMinimumWidth(120);
    btnConnect->setStyleSheet(
        "QPushButton{border-radius:5px;background-color:white;color:#111;padding:4px 12px;}"
        "QPushButton:pressed{color:white;background-color:#5354cb;}"
        "QPushButton:checked{color:white;background-color:#5354cb;}");
    buttonRow->addWidget(btnConnect);

    btnCapture = new QPushButton(tr("拍照巡检"), this);
    btnCapture->setMinimumHeight(36);
    btnCapture->setMinimumWidth(120);
    btnCapture->setStyleSheet(
        "QPushButton{border-radius:5px;background-color:#5354cb;color:white;padding:4px 12px;}"
        "QPushButton:pressed{background-color:#3f40a8;}");
    buttonRow->addWidget(btnCapture);

    btnClear = new QPushButton(tr("清空日志"), this);
    btnClear->setMinimumHeight(36);
    btnClear->setMinimumWidth(100);
    btnClear->setStyleSheet(
        "QPushButton{border-radius:5px;background-color:white;color:#111;padding:4px 12px;}");
    buttonRow->addWidget(btnClear);
    buttonRow->addStretch();
    root->addLayout(buttonRow);

    labelState = new QLabel(tr("状态：未连接"), this);
    labelState->setStyleSheet("color:#c9d1dc;");
    root->addWidget(labelState);

    labelLevel = new QLabel(tr("最新事件：—"), this);
    labelLevel->setWordWrap(true);
    labelLevel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    labelLevel->setStyleSheet("color:white;font-weight:bold;");
    root->addWidget(labelLevel);

    labelNote = new QLabel(tr("最新描述：—"), this);
    labelNote->setWordWrap(true);
    labelNote->setTextInteractionFlags(Qt::TextSelectableByMouse);
    labelNote->setStyleSheet("color:#e6edf3;");
    root->addWidget(labelNote);

    logView = new QPlainTextEdit(this);
    logView->setReadOnly(true);
    logView->setMaximumBlockCount(300);
    logView->setPlaceholderText(tr("收到 PINECAM 上行消息后，会在这里留下记录。"));
    logView->setStyleSheet("QPlainTextEdit{background:white;color:#111;border-radius:5px;padding:6px;}");
    root->addWidget(logView, 1);

    connect(btnConnect, &QPushButton::clicked, this, &PineCAM::on_pushButton_connect_clicked);
    connect(btnCapture, &QPushButton::clicked, this, &PineCAM::on_pushButton_capture_clicked);
    connect(btnClear, &QPushButton::clicked, this, &PineCAM::on_pushButton_clear_clicked);
}

void PineCAM::appendLog(const QString &line)
{
    if (logView == nullptr)
        return;
    logView->appendPlainText(line);
    qDebug().noquote() << line;
}

void PineCAM::mqtt_stateChanged_slot(QMqttClient::ClientState state)
{
    if (state == QMqttClient::Connecting) {
        labelState->setText(tr("状态：正在连接 %1:%2 ...")
                                .arg(editServer->text().trimmed(), editPort->text().trimmed()));
    } else if (state == QMqttClient::Connected) {
        btnConnect->setText(tr("断开连接"));
        labelState->setText(tr("状态：已连接 %1:%2")
                                .arg(editServer->text().trimmed(), editPort->text().trimmed()));

        set.setValue("PineCAM/server", editServer->text().trimmed());
        set.setValue("PineCAM/port", editPort->text().trimmed());
        set.setValue("PineCAM/upload", editUpload->text().trimmed());
        set.setValue("PineCAM/download", editDownload->text().trimmed());

        const QString upload = editUpload->text().trimmed();
        if (mqttclient != nullptr && !upload.isEmpty()) {
            QMqttSubscription *sub = mqttclient->subscribe(upload);
            if (sub == nullptr)
                appendLog(tr("[订阅] 失败：%1").arg(upload));
            else
                appendLog(tr("[订阅] %1").arg(upload));
        }
    } else if (state == QMqttClient::Disconnected) {
        btnConnect->setText(tr("连接服务器"));
        {
            QSignalBlocker blocker(btnConnect);
            btnConnect->setChecked(false);
        }
        labelState->setText(tr("状态：未连接"));
        editServer->setEnabled(true);
        editPort->setEnabled(true);
        editUpload->setEnabled(true);
        editDownload->setEnabled(true);
        appendLog(tr("[连接] 已断开"));

        if (mqttclient != nullptr) {
            mqttclient->deleteLater();
            mqttclient = nullptr;
        }
    }
}

void PineCAM::mqtt_messageReceived_slot(const QByteArray &message, const QMqttTopicName &topic)
{
    if (topic.name() != editUpload->text().trimmed())
        return;

    appendLog(QString("\n[上行] %1\n%2")
                  .arg(topic.name(), QString::fromUtf8(message)));

    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(message, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        appendLog(tr("[解析] 不是有效的 JSON 对象：%1").arg(err.errorString()));
        return;
    }

    updateFromPayload(doc.object());
}

void PineCAM::updateFromPayload(const QJsonObject &obj)
{
    QString level = obj.value("level").toString();
    QString evt = obj.value("evt").toString();
    QString objName = obj.value("obj").toString();
    QString verdict = obj.value("verdict").toString();
    QString note = obj.value("note").toString();
    if (note.isEmpty())
        note = obj.value("summary").toString();
    if (note.isEmpty())
        note = obj.value("qa_a").toString();

    qint64 ts = obj.value("ts").toVariant().toLongLong();
    QString timeStr = ts > 0
        ? QDateTime::fromMSecsSinceEpoch(ts).toString("yyyy-MM-dd HH:mm:ss")
        : tr("未提供时间");

    QString color = "#ffffff";
    if (level == "alert")
        color = "#ff6b6b";
    else if (level == "review")
        color = "#f0b429";
    else if (level == "normal")
        color = "#2ecc71";

    labelLevel->setStyleSheet(QString("color:%1;font-weight:bold;").arg(color));
    labelLevel->setText(tr("最新事件：%1 ｜ %2 ｜ %3 ｜ %4 ｜ %5")
                            .arg(timeStr,
                                 evt.isEmpty() ? "-" : evt,
                                 objName.isEmpty() ? "-" : objName,
                                 level.isEmpty() ? "-" : level,
                                 verdict.isEmpty() ? "-" : verdict));
    labelNote->setText(tr("最新描述：%1").arg(note.isEmpty() ? "-" : note));

    appendLog(tr("  [摘要] evt=%1 obj=%2 level=%3 verdict=%4 ts=%5\n  描述：%6")
                  .arg(evt.isEmpty() ? "-" : evt,
                       objName.isEmpty() ? "-" : objName,
                       level.isEmpty() ? "-" : level,
                       verdict.isEmpty() ? "-" : verdict,
                       ts > 0 ? QString::number(ts) : "-",
                       note.isEmpty() ? "-" : note));
}

void PineCAM::on_pushButton_connect_clicked(bool checked)
{
    if (checked) {
        const QString host = editServer->text().trimmed();
        bool portOk = false;
        const int portInt = editPort->text().trimmed().toInt(&portOk);
        if (host.isEmpty() || !portOk || portInt <= 0 || portInt > 65535) {
            appendLog(tr("[配置] 服务器地址或端口无效"));
            QSignalBlocker blocker(btnConnect);
            btnConnect->setChecked(false);
            return;
        }

        editServer->setEnabled(false);
        editPort->setEnabled(false);
        editUpload->setEnabled(false);
        editDownload->setEnabled(false);

        mqttclient = new QMqttClient(this);
        mqttclient->setHostname(host);
        mqttclient->setPort(static_cast<quint16>(portInt));
        mqttclient->setKeepAlive(60);
        mqttclient->setClientId(QString("DriveNexus-PineCAM-%1")
                                    .arg(QDateTime::currentMSecsSinceEpoch()));

        connect(mqttclient, &QMqttClient::stateChanged,
                this, &PineCAM::mqtt_stateChanged_slot);
        connect(mqttclient, &QMqttClient::messageReceived,
                this, &PineCAM::mqtt_messageReceived_slot);

        labelState->setText(tr("状态：正在连接 %1:%2 ...").arg(host).arg(portInt));
        appendLog(tr("[连接] 正在连接 %1:%2").arg(host).arg(portInt));
        mqttclient->connectToHost();
    } else {
        if (mqttclient != nullptr && mqttclient->state() != QMqttClient::Disconnected) {
            appendLog(tr("[连接] 正在断开..."));
            mqttclient->disconnectFromHost();
        } else {
            btnConnect->setText(tr("连接服务器"));
        }
    }
}

void PineCAM::on_pushButton_capture_clicked()
{
    if (mqttclient == nullptr || mqttclient->state() != QMqttClient::Connected) {
        appendLog(tr("[下行] 尚未连接 MQTT，无法下发 captureNow"));
        return;
    }

    const QString topic = editDownload->text().trimmed();
    if (topic.isEmpty()) {
        appendLog(tr("[下行] 下行主题为空"));
        return;
    }

    QJsonObject cmd;
    cmd.insert("captureNow", true);
    const QByteArray payload = QJsonDocument(cmd).toJson(QJsonDocument::Compact);

    mqttclient->publish(topic, payload);
    appendLog(tr("[下行] %1 %2").arg(topic, QString::fromUtf8(payload)));
}

void PineCAM::on_pushButton_clear_clicked()
{
    if (logView != nullptr)
        logView->clear();
    labelLevel->setStyleSheet("color:white;font-weight:bold;");
    labelLevel->setText(tr("最新事件：—"));
    labelNote->setText(tr("最新描述：—"));
}