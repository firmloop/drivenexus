#include "pinecam.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTabWidget>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTextStream>
#include <QTimer>
#include <QVBoxLayout>
#include <QtMqtt/QMqttTopicFilter>

PineCAM::PineCAM(QWidget *parent)
    : QWidget(parent)
    , set(QCoreApplication::applicationDirPath() + "/config.ini", QSettings::IniFormat)
{
    deviceId = "maixcam2-943c";
    checklistName = "-";
    checklistTitle.clear();
    firmware = "-";
    initUi();
}

PineCAM::~PineCAM()
{
    if (mqttclient && mqttclient->state() != QMqttClient::Disconnected) {
        mqttclient->disconnectFromHost();
    }
}

void PineCAM::initUi()
{
    setObjectName("PineCAM");
    setStyleSheet(
        "QPushButton { background:#2b5c94; color:#ffffff; border:none; border-radius:4px; padding:5px 10px; }"
        "QPushButton:hover { background:#3a73b5; }"
        "QPushButton:disabled { background:#3b4654; color:#9aa6b5; }"
        "QLineEdit, QComboBox, QSpinBox, QPlainTextEdit { background:#18212f; color:#f4f9ff; border:1px solid #2d3c50; border-radius:3px; padding:3px 5px; }"
        "QTableWidget { background:#18212f; color:#f4f9ff; gridline-color:#2d3c50; selection-background-color:#2b5c94; font-size:12px; }"
        "QHeaderView::section { background:#243044; color:#d7e0ec; padding:4px; border:1px solid #2d3c50; font-size:12px; }"
        "QTabWidget::pane { border:1px solid #2d3c50; }"
        "QTabBar::tab { background:#1d2838; color:#b9c6d8; padding:5px 10px; }"
        "QTabBar::tab:selected { background:#2b5c94; color:#ffffff; }"
        "QLabel { color:#e6edf5; }"
        "QCheckBox { color:#e6edf5; }");

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(16, 10, 16, 10);
    mainLayout->setSpacing(6);

    auto *titleLabel = new QLabel("PineCAM 松果 CAM 多模态巡检与运维终端", this);
    titleLabel->setStyleSheet("font-size:19px; font-weight:bold; color:#e8f0fa;");
    mainLayout->addWidget(titleLabel);

    auto *subLabel = new QLabel(
        "板端计划巡检 + Qt 运维工作台：单项巡检 / 全检 / 拍照问答 / 定时巡检 / 语音播报 / 异常处置 / 清单下发 / 汇报导出。"
        "默认聚焦可直接演示的设备丝印、板卡、指示灯、端口与屏幕画面；后续可一键下发台架清单。", this);
    subLabel->setWordWrap(true);
    subLabel->setStyleSheet("color:#9fb0c5;");
    mainLayout->addWidget(subLabel);

    auto *connGrid = new QGridLayout();
    connGrid->setHorizontalSpacing(8);
    connGrid->setVerticalSpacing(4);
    editServer = new QLineEdit(this);
    editPort = new QLineEdit(this);
    editUpload = new QLineEdit(this);
    editDownload = new QLineEdit(this);
    editServer->setText("broker.emqx.io");
    editPort->setText("1883");
    editUpload->setText("PINECAM/UPLoad/maixcam2-943c");
    editDownload->setText("PINECAM/DownLoad/maixcam2-943c");
    editPort->setMaximumWidth(90);
    connGrid->addWidget(new QLabel("MQTT 服务器", this), 0, 0);
    connGrid->addWidget(editServer, 0, 1);
    connGrid->addWidget(new QLabel("端口", this), 0, 2);
    connGrid->addWidget(editPort, 0, 3);
    connGrid->addWidget(new QLabel("上行主题", this), 1, 0);
    connGrid->addWidget(editUpload, 1, 1);
    connGrid->addWidget(new QLabel("下行主题", this), 1, 2);
    connGrid->addWidget(editDownload, 1, 3);
    editUpload->setToolTip("板端→Qt 上行主题（Qt 订阅）");
    editDownload->setToolTip("Qt→板端 下行主题（Qt 发布）");
    editServer->setToolTip("MQTT Broker 地址");
    editPort->setToolTip("MQTT Broker 端口");
    connGrid->setColumnStretch(1, 1);
    connGrid->setColumnStretch(3, 1);
    mainLayout->addLayout(connGrid);

    // actions row 1: task selection + inspection
    auto *row1 = new QHBoxLayout();
    row1->setSpacing(6);
    row1->addWidget(new QLabel("巡检任务", this));
    comboTask = new QComboBox(this);
    comboTask->setMinimumWidth(210);
    comboTask->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    row1->addWidget(comboTask, 2);
    btnCapture = new QPushButton("单项巡检", this);
    btnInspectAll = new QPushButton("全检全部", this);
    btnSummary = new QPushButton("班次小结", this);
    btnClear = new QPushButton("清空界面", this);
    row1->addWidget(btnCapture);
    row1->addWidget(btnInspectAll);
    row1->addWidget(btnSummary);
    row1->addWidget(btnClear);
    row1->addStretch(1);
    mainLayout->addLayout(row1);

    // actions row 2: ask + schedule + voice + export
    auto *row2 = new QHBoxLayout();
    row2->setSpacing(6);
    row2->addWidget(new QLabel("拍照问答", this));
    editAsk = new QLineEdit(this);
    editAsk->setPlaceholderText("例如：画面里这块板卡有哪些接口？丝印写了什么？");
    row2->addWidget(editAsk, 3);
    btnAsk = new QPushButton("拍照提问", this);
    row2->addWidget(btnAsk);
    row2->addSpacing(10);
    spinInterval = new QSpinBox(this);
    spinInterval->setRange(15, 3600);
    spinInterval->setValue(60);
    spinInterval->setSuffix(" 秒");
    spinInterval->setMinimumWidth(95);
    row2->addWidget(new QLabel("定时周期", this));
    row2->addWidget(spinInterval);
    btnSchedule = new QPushButton("开启定时巡检", this);
    row2->addWidget(btnSchedule);
    chkVoice = new QCheckBox("语音播报", this);
    chkVoice->setChecked(true);
    row2->addWidget(chkVoice);
    btnExport = new QPushButton("导出报告", this);
    row2->addWidget(btnExport);
    mainLayout->addLayout(row2);

    // connection + status
    auto *row3 = new QHBoxLayout();
    row3->setSpacing(8);
    btnConnect = new QPushButton("连接 MQTT", this);
    btnConnect->setCheckable(true);
    row3->addWidget(btnConnect);
    labelState = new QLabel("MQTT 未连接", this);
    labelState->setStyleSheet("color:#f5b041;");
    row3->addWidget(labelState);
    row3->addStretch(1);
    mainLayout->addLayout(row3);

    labelDevice = new QLabel(this);
    labelDevice->setWordWrap(true);
    labelDevice->setStyleSheet("background:#18212f; border:1px solid #2d3c50; border-radius:4px; padding:5px 8px; color:#d7e0ec;");
    mainLayout->addWidget(labelDevice);

    labelStats = new QLabel(this);
    labelStats->setTextFormat(Qt::RichText);
    labelStats->setStyleSheet("color:#d7e0ec; padding:2px 0;");
    mainLayout->addWidget(labelStats);

    // result card
    auto *resultCard = new QWidget(this);
    resultCard->setStyleSheet("QWidget { background:#18212f; border:1px solid #2d3c50; border-radius:5px; } QLabel { border:none; background:transparent; }");
    auto *resultLayout = new QVBoxLayout(resultCard);
    resultLayout->setContentsMargins(12, 8, 12, 8);
    resultLayout->setSpacing(4);
    labelLevel = new QLabel("等待巡检结果", resultCard);
    labelLevel->setStyleSheet("font-size:19px; font-weight:bold; color:#e8f0fa;");
    labelNote = new QLabel("连接 MQTT 后即可下发单项巡检、全检或拍照问答。", resultCard);
    labelNote->setWordWrap(true);
    labelNote->setStyleSheet("font-size:14px; color:#f4f9ff;");
    labelDetail = new QLabel("", resultCard);
    labelDetail->setWordWrap(true);
    labelDetail->setStyleSheet("color:#9fb0c5;");
    labelDetail->setMaximumHeight(58);
    resultLayout->addWidget(labelLevel);
    resultLayout->addWidget(labelNote);
    resultLayout->addWidget(labelDetail);
    mainLayout->addWidget(resultCard);

    // result tabs
    resultTabs = new QTabWidget(this);
    resultTabs->setMinimumHeight(205);

    historyTable = new QTableWidget(0, 7, resultTabs);
    historyTable->setHorizontalHeaderLabels({"时间", "任务", "级别", "判定", "来源", "处置", "说明"});
    historyTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    historyTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    historyTable->setSelectionMode(QAbstractItemView::SingleSelection);
    historyTable->verticalHeader()->setVisible(false);
    historyTable->horizontalHeader()->setStretchLastSection(true);
    historyTable->setColumnWidth(0, 82);
    historyTable->setColumnWidth(1, 140);
    historyTable->setColumnWidth(2, 56);
    historyTable->setColumnWidth(3, 70);
    historyTable->setColumnWidth(4, 66);
    historyTable->setColumnWidth(5, 56);
    resultTabs->addTab(historyTable, "巡检记录");

    auto *alertTab = new QWidget(resultTabs);
    auto *alertLayout = new QVBoxLayout(alertTab);
    alertLayout->setContentsMargins(0, 0, 0, 0);
    alertLayout->setSpacing(4);
    alertTable = new QTableWidget(0, 6, alertTab);
    alertTable->setHorizontalHeaderLabels({"时间", "任务", "级别", "判定", "状态", "处置说明"});
    alertTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    alertTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    alertTable->setSelectionMode(QAbstractItemView::SingleSelection);
    alertTable->verticalHeader()->setVisible(false);
    alertTable->horizontalHeader()->setStretchLastSection(true);
    alertTable->setColumnWidth(0, 84);
    alertTable->setColumnWidth(1, 140);
    alertTable->setColumnWidth(2, 58);
    alertTable->setColumnWidth(3, 68);
    alertTable->setColumnWidth(4, 60);
    alertLayout->addWidget(alertTable, 1);
    auto *ackRow = new QHBoxLayout();
    ackRow->addWidget(new QLabel("处置说明", alertTab));
    editDisposition = new QLineEdit(alertTab);
    editDisposition->setPlaceholderText("填写复核 / 处置结论，例如：已重新紧固端子并复测");
    ackRow->addWidget(editDisposition, 1);
    btnAck = new QPushButton("确认处置并同步 CAM", alertTab);
    ackRow->addWidget(btnAck);
    alertLayout->addLayout(ackRow);
    resultTabs->addTab(alertTab, "异常处置");

    auto *configTab = new QWidget(resultTabs);
    auto *configLayout = new QVBoxLayout(configTab);
    configLayout->setContentsMargins(0, 0, 0, 0);
    configLayout->setSpacing(4);
    configTable = new QTableWidget(0, 9, configTab);
    configTable->setHorizontalHeaderLabels({"任务ID", "名称", "对象", "规则", "目标描述", "基线", "关键词(逗号分隔)", "下限", "上限"});
    configTable->verticalHeader()->setVisible(false);
    configTable->horizontalHeader()->setStretchLastSection(true);
    configTable->setColumnWidth(0, 66);
    configTable->setColumnWidth(1, 130);
    configTable->setColumnWidth(2, 62);
    configTable->setColumnWidth(3, 62);
    configTable->setColumnWidth(4, 210);
    configTable->setColumnWidth(5, 160);
    configTable->setColumnWidth(6, 170);
    configTable->setColumnWidth(7, 48);
    configTable->setColumnWidth(8, 48);
    configLayout->addWidget(configTable, 1);
    auto *configHint = new QLabel(
        "规则支持 visual（外观）/ label（OCR）/ lamp（灯态）/ meter（读数阈值）。关键词只用于 label 规则；上下限只用于 meter 规则。"
        "可删改/添加任务，点击“下发清单到 CAM”后板端与 Qt 同步生效。", configTab);
    configHint->setWordWrap(true);
    configHint->setStyleSheet("color:#9fb0c5;");
    configLayout->addWidget(configHint);
    auto *cfgRow = new QHBoxLayout();
    btnSyncCfg = new QPushButton("从 CAM 同步状态", configTab);
    btnPushCfg = new QPushButton("下发清单到 CAM", configTab);
    btnAddTask = new QPushButton("添加任务", configTab);
    btnDelTask = new QPushButton("删除选中", configTab);
    cfgRow->addWidget(btnSyncCfg);
    cfgRow->addWidget(btnPushCfg);
    cfgRow->addWidget(btnAddTask);
    cfgRow->addWidget(btnDelTask);
    cfgRow->addStretch(1);
    configLayout->addLayout(cfgRow);
    resultTabs->addTab(configTab, "计划配置");

    qaTable = new QTableWidget(0, 3, resultTabs);
    qaTable->setHorizontalHeaderLabels({"时间", "问题", "回答"});
    qaTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    qaTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    qaTable->verticalHeader()->setVisible(false);
    qaTable->horizontalHeader()->setStretchLastSection(true);
    qaTable->setColumnWidth(0, 70);
    qaTable->setColumnWidth(1, 260);
    resultTabs->addTab(qaTable, "问答记录");

    logView = new QPlainTextEdit(resultTabs);
    logView->setReadOnly(true);
    logView->setMaximumBlockCount(500);
    resultTabs->addTab(logView, "通信与系统日志");

    mainLayout->addWidget(resultTabs, 1);

    mqttclient = new QMqttClient(this);

    set.beginGroup("PineCAM");
    editServer->setText(set.value("server", "broker.emqx.io").toString());
    editPort->setText(set.value("port", "1883").toString());
    editUpload->setText(set.value("upload", "PINECAM/UPLoad/maixcam2-943c").toString());
    editDownload->setText(set.value("download", "PINECAM/DownLoad/maixcam2-943c").toString());
    QString savedTask = set.value("taskId", "board").toString();
    set.endGroup();
    mqttclient->setHostname(editServer->text().trimmed());
    mqttclient->setPort(quint16(editPort->text().toUShort()));
    mqttclient->setKeepAlive(30);

    connect(mqttclient, &QMqttClient::stateChanged, this, &PineCAM::mqtt_stateChanged_slot);
    connect(mqttclient, &QMqttClient::messageReceived, this, &PineCAM::mqtt_messageReceived_slot);
    connect(btnConnect, &QPushButton::clicked, this, &PineCAM::on_pushButton_connect_clicked);
    connect(btnCapture, &QPushButton::clicked, this, &PineCAM::on_pushButton_capture_clicked);
    connect(btnInspectAll, &QPushButton::clicked, this, &PineCAM::on_pushButton_inspectAll_clicked);
    connect(btnSummary, &QPushButton::clicked, this, &PineCAM::on_pushButton_summary_clicked);
    connect(btnAsk, &QPushButton::clicked, this, &PineCAM::on_pushButton_ask_clicked);
    connect(btnSchedule, &QPushButton::clicked, this, &PineCAM::on_pushButton_schedule_clicked);
    connect(chkVoice, &QCheckBox::clicked, this, &PineCAM::on_checkBox_voice_clicked);
    connect(btnExport, &QPushButton::clicked, this, &PineCAM::on_pushButton_export_clicked);
    connect(btnSyncCfg, &QPushButton::clicked, this, &PineCAM::on_pushButton_syncCfg_clicked);
    connect(btnPushCfg, &QPushButton::clicked, this, &PineCAM::on_pushButton_pushCfg_clicked);
    connect(btnAddTask, &QPushButton::clicked, this, &PineCAM::on_pushButton_addTask_clicked);
    connect(btnDelTask, &QPushButton::clicked, this, &PineCAM::on_pushButton_delTask_clicked);
    connect(btnAck, &QPushButton::clicked, this, &PineCAM::on_pushButton_ack_clicked);
    connect(btnClear, &QPushButton::clicked, this, &PineCAM::on_pushButton_clear_clicked);
    connect(comboTask, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &PineCAM::on_comboBox_task_currentIndexChanged);

    statusTimer = new QTimer(this);
    connect(statusTimer, &QTimer::timeout, this, &PineCAM::on_timer_tick);
    statusTimer->start(2000);

    loadLocalState();
    if (comboTask->count() == 0) {
        QJsonObject fallback;
        fallback["id"] = "board";
        fallback["name"] = "开发板/设备外观巡检";
        fallback["obj"] = "device";
        QJsonArray arr;
        arr.append(fallback);
        rebuildTaskList(arr);
    }
    int savedIdx = comboTask->findData(savedTask);
    if (savedIdx >= 0) {
        QSignalBlocker block(comboTask);
        comboTask->setCurrentIndex(savedIdx);
    }
    updateStatsLabel();
    updateDeviceLabel();
    appendLog("PineCAM 工作台已就绪。板端固件 v2 支持：状态/心跳、动态清单、全检、定时、拍照问答、语音播报、异常处置、历史同步。");
}

QString PineCAM::dataDir() const
{
    return QCoreApplication::applicationDirPath();
}

QString PineCAM::historyPath() const
{
    return dataDir() + "/pinecam_local_history.jsonl";
}

QString PineCAM::ackPath() const
{
    return dataDir() + "/pinecam_acks.json";
}

QString PineCAM::eventKey(const QJsonObject &obj)
{
    qint64 ts = obj.value("ts").toVariant().toLongLong();
    return keyFor(ts, obj.value("taskId").toString());
}

QString PineCAM::keyFor(qint64 ts, const QString &taskId)
{
    return QString("%1|%2").arg(ts).arg(taskId);
}

QString PineCAM::levelLabel(const QString &level)
{
    if (level == "normal") return "正常";
    if (level == "alert") return "告警";
    if (level == "review") return "待复核";
    return level;
}

QString PineCAM::levelColor(const QString &level)
{
    if (level == "normal") return "#2ecc71";
    if (level == "alert") return "#e1555f";
    if (level == "review") return "#f5b041";
    return "#9aa6b5";
}

QString PineCAM::verdictLabel(const QString &verdict)
{
    if (verdict == "match") return "核对一致";
    if (verdict == "review") return "需关注";
    if (verdict == "unknown") return "不确定";
    return verdict;
}

QString PineCAM::formatFields(const QJsonObject &fields)
{
    QStringList parts;
    for (auto it = fields.begin(); it != fields.end(); ++it) {
        QString v;
        if (it.value().isObject() || it.value().isArray()) {
            QJsonDocument d(it.value().isArray() ? QJsonDocument(it.value().toArray())
                                                 : QJsonDocument(it.value().toObject()));
            v = QString::fromUtf8(d.toJson(QJsonDocument::Compact));
        } else if (it.value().isBool()) {
            v = it.value().toBool() ? "true" : "false";
        } else if (it.value().isDouble()) {
            v = QString::number(it.value().toDouble());
        } else {
            v = it.value().toString();
        }
        if (v.size() > 240) v = v.left(240) + "...";
        parts << QString("%1=%2").arg(it.key(), v);
    }
    return parts.join("；");
}

void PineCAM::appendLog(const QString &line)
{
    if (!logView) return;
    logView->appendPlainText(QString("[%1] %2")
                                 .arg(QDateTime::currentDateTime().toString("HH:mm:ss"), line));
}

bool PineCAM::sendJson(const QJsonObject &cmd, const QString &purpose)
{
    if (!mqttclient || mqttclient->state() != QMqttClient::Connected) {
        appendLog("发送失败（MQTT 未连接）: " + purpose);
        return false;
    }
    const QString topic = editDownload->text().trimmed();
    if (topic.isEmpty()) {
        appendLog("发送失败（下行主题为空）: " + purpose);
        return false;
    }
    const QByteArray payload = QJsonDocument(cmd).toJson(QJsonDocument::Compact);
    mqttclient->publish(QMqttTopicName(topic), payload, 1);
    appendLog(QString("[下行] %1 : %2").arg(purpose, QString::fromUtf8(payload)));
    return true;
}

QString PineCAM::currentTaskId() const
{
    if (!comboTask) return QString();
    return comboTask->currentData().toString();
}

QString PineCAM::taskNameForId(const QString &taskId) const
{
    if (taskById.contains(taskId)) {
        QString name = taskById.value(taskId).value("name").toString();
        if (!name.isEmpty()) return name;
    }
    return taskId;
}

void PineCAM::loadAckStore()
{
    ackStore.clear();
    QFile f(ackPath());
    if (!f.open(QIODevice::ReadOnly)) return;
    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) return;
    QJsonObject root = doc.object();
    for (auto it = root.begin(); it != root.end(); ++it) {
        if (it.value().isObject()) ackStore.insert(it.key(), it.value().toObject());
    }
}

void PineCAM::saveAckStore()
{
    QJsonObject root;
    for (auto it = ackStore.begin(); it != ackStore.end(); ++it) root.insert(it.key(), it.value());
    QFile f(ackPath());
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        appendLog("保存本地处置记录失败: " + f.errorString());
        return;
    }
    f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
}

void PineCAM::appendLocalLine(const QJsonObject &obj)
{
    if (loadingLocal) return;
    QFile f(historyPath());
    if (!f.open(QIODevice::Append)) return;
    f.write(QJsonDocument(obj).toJson(QJsonDocument::Compact));
    f.write("\n");
}

void PineCAM::loadLocalState()
{
    loadingLocal = true;
    seenEvents.clear();
    seenQaKeys.clear();
    statTotal = statNormal = statReview = statAlert = statUnknown = 0;
    loadAckStore();
    QFile f(historyPath());
    if (f.open(QIODevice::ReadOnly)) {
        while (!f.atEnd()) {
            QByteArray line = f.readLine().trimmed();
            if (line.isEmpty()) continue;
            QJsonParseError err;
            QJsonDocument doc = QJsonDocument::fromJson(line, &err);
            if (err.error != QJsonParseError::NoError || !doc.isObject()) continue;
            QJsonObject obj = doc.object();
            const QString evt = obj.value("evt").toString();
            if (evt == "check") applyCheckEvent(obj, true);
            else if (evt == "qa") applyQaEvent(obj, true);
        }
    }
    loadingLocal = false;
}

void PineCAM::resetLocalView()
{
    if (historyTable) historyTable->setRowCount(0);
    if (alertTable) alertTable->setRowCount(0);
    if (qaTable) qaTable->setRowCount(0);
    seenEvents.clear();
    seenQaKeys.clear();
    statTotal = statNormal = statReview = statAlert = statUnknown = 0;
    lastResultTs = 0;
    labelLevel->setText("等待巡检结果");
    labelLevel->setStyleSheet("font-size:19px; font-weight:bold; color:#e8f0fa;");
    labelNote->setText("界面已清空（板端历史与本地缓存文件未删除，重启或同步后会重新加载）。");
    labelDetail->clear();
    updateStatsLabel();
    appendLog("已清空当前界面显示；未删除本地 JSONL / 处置缓存与板端历史。");
}

void PineCAM::updateStatsLabel()
{
    labelStats->setText(
        QString("<span style='color:#58a6ff;'>累计巡检 %1</span> ｜ "
                "<span style='color:#2ecc71;'>正常 %2</span> ｜ "
                "<span style='color:#f5b041;'>待复核 %3</span> ｜ "
                "<span style='color:#e1555f;'>告警 %4</span> ｜ "
                "<span style='color:#9aa6b5;'>不确定 %5</span> ｜ "
                "<span style='color:#f5b041;'>本地待处置 %6</span>")
            .arg(statTotal)
            .arg(statNormal)
            .arg(statReview)
            .arg(statAlert)
            .arg(statUnknown)
            .arg(localPendingAck()));
}

int PineCAM::localPendingAck() const
{
    if (!alertTable) return 0;
    int n = 0;
    for (int r = 0; r < alertTable->rowCount(); ++r) {
        QTableWidgetItem *it = alertTable->item(r, 4);
        if (it && it->text() == "待处置") ++n;
    }
    return n;
}

void PineCAM::updateDeviceLabel()
{
    if (!labelDevice) return;
    QString state = deviceOnline
        ? "<span style='color:#2ecc71;'>在线</span>"
        : "<span style='color:#f5b041;'>离线 / 等待心跳</span>";
    const QString hb = lastRxMs > 0
        ? QDateTime::fromMSecsSinceEpoch(lastRxMs).toString("HH:mm:ss")
        : "-";
    const QString sched = boardScheduleEnabled
        ? QString("定时 %1 秒").arg(boardScheduleInterval)
        : QString("手动");
    QString text = QString("设备 %1 ｜ 固件 %2 ｜ 计划 %3 %4 ｜ 语音 %5 ｜ 心跳 %6 ｜ 板端待处置 %7 ｜ 本地待处置 %8")
                       .arg(deviceId.toHtmlEscaped(),
                            firmware.toHtmlEscaped(),
                            checklistName.toHtmlEscaped(),
                            checklistTitle.toHtmlEscaped(),
                            boardVoice ? "开" : "关",
                            hb,
                            QString::number(boardPendingAck),
                            QString::number(localPendingAck()));
    text += QString(" ｜ %1 ｜ ").arg(sched) + state;
    labelDevice->setText(text);
}

void PineCAM::rebuildTaskList(const QJsonArray &tasks)
{
    const QString keep = currentTaskId();
    QSignalBlocker block(comboTask);
    comboTask->clear();
    taskById.clear();
    taskIds.clear();
    for (const QJsonValue &v : tasks) {
        if (!v.isObject()) continue;
        QJsonObject obj = v.toObject();
        const QString id = obj.value("id").toString().trimmed();
        if (id.isEmpty()) continue;
        QString name = obj.value("name").toString().trimmed();
        if (name.isEmpty()) name = id;
        taskById.insert(id, obj);
        taskIds << id;
        comboTask->addItem(name, id);
    }
    int idx = comboTask->findData(keep);
    if (idx < 0 && comboTask->count() > 0) idx = 0;
    if (idx >= 0) comboTask->setCurrentIndex(idx);
    fillConfigTable();
}

void PineCAM::fillConfigTable()
{
    if (!configTable) return;
    configTable->setRowCount(0);
    for (const QString &id : taskIds) {
        const QJsonObject t = taskById.value(id);
        const int row = configTable->rowCount();
        configTable->insertRow(row);
        auto setItem = [&](int col, const QString &text) {
            configTable->setItem(row, col, new QTableWidgetItem(text));
        };
        setItem(0, id);
        setItem(1, t.value("name").toString(id));
        setItem(2, t.value("obj").toString());
        setItem(3, t.value("rule").toString("visual"));
        setItem(4, t.value("goal").toString());
        setItem(5, t.value("expected").toString());
        QStringList kws;
        for (const QJsonValue &v : t.value("expected_keywords").toArray()) {
            kws << v.toString();
        }
        setItem(6, kws.join(", "));
        setItem(7, t.contains("min") ? QString::number(t.value("min").toDouble()) : QString());
        setItem(8, t.contains("max") ? QString::number(t.value("max").toDouble()) : QString());
    }
}

void PineCAM::addHistoryRow(const QJsonObject &, const QString &timeStr, const QString &taskName,
                            const QString &level, const QString &verdict, const QString &source,
                            const QString &note, const QString &ackText, const QString &key)
{
    historyTable->insertRow(0);
    auto *timeItem = new QTableWidgetItem(timeStr);
    timeItem->setData(Qt::UserRole, key);
    historyTable->setItem(0, 0, timeItem);
    historyTable->setItem(0, 1, new QTableWidgetItem(taskName));
    historyTable->setItem(0, 2, new QTableWidgetItem(level));
    historyTable->setItem(0, 3, new QTableWidgetItem(verdict));
    historyTable->setItem(0, 4, new QTableWidgetItem(source));
    historyTable->setItem(0, 5, new QTableWidgetItem(ackText));
    historyTable->setItem(0, 6, new QTableWidgetItem(note));
    while (historyTable->rowCount() > 500) historyTable->removeRow(historyTable->rowCount() - 1);
}

void PineCAM::addAlertRow(const QJsonObject &, const QString &timeStr, const QString &taskName,
                          const QString &level, const QString &verdict, const QString &key)
{
    for (int r = 0; r < alertTable->rowCount(); ++r) {
        QTableWidgetItem *it = alertTable->item(r, 0);
        if (it && it->data(Qt::UserRole).toString() == key) return;
    }
    alertTable->insertRow(0);
    auto *timeItem = new QTableWidgetItem(timeStr);
    timeItem->setData(Qt::UserRole, key);
    alertTable->setItem(0, 0, timeItem);
    alertTable->setItem(0, 1, new QTableWidgetItem(taskName));
    alertTable->setItem(0, 2, new QTableWidgetItem(level));
    alertTable->setItem(0, 3, new QTableWidgetItem(verdict));
    alertTable->setItem(0, 4, new QTableWidgetItem("待处置"));
    alertTable->setItem(0, 5, new QTableWidgetItem(""));
    while (alertTable->rowCount() > 500) alertTable->removeRow(alertTable->rowCount() - 1);
}

void PineCAM::updateAckRows(const QString &key, const QString &disposition)
{
    const QString disp = disposition.trimmed().isEmpty() ? QString("已确认处置") : disposition.trimmed();
    for (int r = 0; r < historyTable->rowCount(); ++r) {
        QTableWidgetItem *it = historyTable->item(r, 0);
        if (it && it->data(Qt::UserRole).toString() == key) {
            if (historyTable->item(r, 5)) {
                historyTable->item(r, 5)->setText("已处置");
                historyTable->item(r, 5)->setToolTip(disp);
            }
            break;
        }
    }
    for (int r = 0; r < alertTable->rowCount(); ++r) {
        QTableWidgetItem *it = alertTable->item(r, 0);
        if (it && it->data(Qt::UserRole).toString() == key) {
            if (alertTable->item(r, 4)) alertTable->item(r, 4)->setText("已处置");
            if (alertTable->item(r, 5)) alertTable->item(r, 5)->setText(disp);
            break;
        }
    }
    updateDeviceLabel();
}

void PineCAM::updateFromPayload(const QJsonObject &obj, bool fromHistory)
{
    const QString evt = obj.value("evt").toString();
    if (evt == "check") applyCheckEvent(obj, fromHistory);
    else if (evt == "summary") applySummaryEvent(obj);
    else if (evt == "patrol") applyPatrolEvent(obj);
    else if (evt == "qa") applyQaEvent(obj, fromHistory);
    else if (evt == "heartbeat") applyHeartbeat(obj);
    else if (evt == "state") applyStateEvent(obj);
    else if (evt == "checklist") applyChecklistEvent(obj);
    else if (evt == "schedule") applyScheduleEvent(obj);
    else if (evt == "config") applyConfigEvent(obj);
    else if (evt == "ack") applyAckEvent(obj);
    else if (evt == "history") applyHistoryEvent(obj);
    else applyGenericEvent(obj);
}

void PineCAM::applyCheckEvent(const QJsonObject &obj, bool fromHistory)
{
    Q_UNUSED(fromHistory)
    const QString key = eventKey(obj);
    const qint64 ts = obj.value("ts").toVariant().toLongLong();
    const QString taskId = obj.value("taskId").toString();
    const QString taskName = obj.value("taskName").toString(taskNameForId(taskId));
    const QString level = obj.value("level").toString("review");
    const QString verdict = obj.value("verdict").toString("review");
    const QString note = obj.value("note").toString();
    const QString source = obj.value("source").toString();

    bool acked = ackStore.contains(key) || obj.value("acked").toBool();
    QString disp = ackStore.contains(key)
        ? ackStore.value(key).value("disposition").toString()
        : obj.value("disposition").toString();
    if (obj.value("acked").toBool() && !ackStore.contains(key)) {
        QJsonObject a;
        a["disposition"] = disp;
        a["ackTs"] = obj.value("ackTs").toVariant().toLongLong();
        ackStore.insert(key, a);
        if (!loadingLocal) saveAckStore();
    }

    if (!seenEvents.contains(key)) {
        seenEvents.insert(key);
        appendLocalLine(obj);
        ++statTotal;
        if (level == "normal") ++statNormal;
        else if (level == "alert") ++statAlert;
        else ++statReview;
        if (verdict == "unknown") ++statUnknown;
        const QString timeStr = ts > 0
            ? QDateTime::fromMSecsSinceEpoch(ts).toString("HH:mm:ss")
            : QString("-");
        const QString ackText = (level == "normal") ? QString("-") : (acked ? QString("已处置") : QString("待处置"));
        addHistoryRow(obj, timeStr, taskName, levelLabel(level), verdictLabel(verdict),
                      source, note, ackText, key);
        if (level != "normal") {
            addAlertRow(obj, timeStr, taskName, levelLabel(level), verdictLabel(verdict), key);
            if (acked) updateAckRows(key, disp);
        }
        updateStatsLabel();
    } else if (acked) {
        updateAckRows(key, disp);
    }

    if (ts >= lastResultTs) {
        lastResultTs = ts;
        labelLevel->setText(QString("巡检结果：%1 / %2（%3）")
                                .arg(levelLabel(level), verdictLabel(verdict), taskName));
        labelLevel->setStyleSheet(QString("font-size:19px; font-weight:bold; color:%1;").arg(levelColor(level)));
        QString noteText = note;
        if (acked && level != "normal") noteText += QString(" ｜ 已处置：%1").arg(disp.isEmpty() ? "已确认处置" : disp);
        labelNote->setText(noteText);
        QString detail;
        const QString ocr = obj.value("ocr").toString();
        if (!ocr.isEmpty()) detail += "OCR: " + ocr + "\n";
        QString fieldsText = formatFields(obj.value("fields").toObject());
        if (!fieldsText.isEmpty()) detail += "字段: " + fieldsText + "\n";
        const QString expected = obj.value("expected").toString();
        if (!expected.isEmpty()) detail += "基线: " + expected;
        labelDetail->setText(detail.trimmed());
    }
}

void PineCAM::applySummaryEvent(const QJsonObject &obj)
{
    const qint64 ts = obj.value("ts").toVariant().toLongLong();
    lastResultTs = qMax(lastResultTs, ts);
    labelLevel->setText("班次巡检小结");
    labelLevel->setStyleSheet("font-size:19px; font-weight:bold; color:#58a6ff;");
    labelNote->setText(obj.value("note").toString(obj.value("summary").toString()));
    labelDetail->setText(QString("巡检总数 %1 ｜ 正常 %2 ｜ 待复核 %3 ｜ 告警 %4 ｜ 不确定 %5 ｜ 待处置 %6")
                             .arg(obj.value("total").toInt())
                             .arg(obj.value("normal").toInt())
                             .arg(obj.value("review").toInt())
                             .arg(obj.value("alert").toInt())
                             .arg(obj.value("unknown").toInt())
                             .arg(obj.value("pendingAck").toInt()));
}

void PineCAM::applyPatrolEvent(const QJsonObject &obj)
{
    const qint64 ts = obj.value("ts").toVariant().toLongLong();
    lastResultTs = qMax(lastResultTs, ts);
    const int alert = obj.value("alert").toInt();
    const int review = obj.value("review").toInt();
    const QString color = alert > 0 ? "#e1555f" : (review > 0 ? "#f5b041" : "#2ecc71");
    labelLevel->setText("全检完成");
    labelLevel->setStyleSheet(QString("font-size:19px; font-weight:bold; color:%1;").arg(color));
    labelNote->setText(obj.value("note").toString());
    labelDetail->setText(QString("总数 %1 ｜ 正常 %2 ｜ 待复核 %3 ｜ 告警 %4 ｜ 不确定 %5 ｜ 耗时 %6 ms ｜ 来源 %7")
                             .arg(obj.value("total").toInt())
                             .arg(obj.value("normal").toInt())
                             .arg(obj.value("review").toInt())
                             .arg(obj.value("alert").toInt())
                             .arg(obj.value("unknown").toInt())
                             .arg(obj.value("duration_ms").toInt())
                             .arg(obj.value("source").toString()));
}

void PineCAM::applyQaEvent(const QJsonObject &obj, bool fromHistory)
{
    Q_UNUSED(fromHistory)
    const qint64 ts = obj.value("ts").toVariant().toLongLong();
    const QString question = obj.value("question").toString();
    const QString answer = obj.value("answer").toString();
    const QString key = QString("%1|%2").arg(ts).arg(question.left(60));
    if (!seenQaKeys.contains(key)) {
        seenQaKeys.insert(key);
        appendLocalLine(obj);
        qaTable->insertRow(0);
        qaTable->setItem(0, 0, new QTableWidgetItem(ts > 0
            ? QDateTime::fromMSecsSinceEpoch(ts).toString("HH:mm:ss") : QString("-")));
        qaTable->setItem(0, 1, new QTableWidgetItem(question));
        qaTable->setItem(0, 2, new QTableWidgetItem(answer));
        while (qaTable->rowCount() > 100) qaTable->removeRow(qaTable->rowCount() - 1);
    }
    if (ts >= lastResultTs) {
        lastResultTs = ts;
        labelLevel->setText("拍照问答");
        labelLevel->setStyleSheet("font-size:19px; font-weight:bold; color:#58a6ff;");
        labelNote->setText("问：" + question + "\n答：" + answer);
        labelDetail->setText(QString("来源 %1 ｜ 耗时 %2 ms ｜ 模型基于当前镜头画面回答")
                                 .arg(obj.value("source").toString())
                                 .arg(obj.value("duration_ms").toInt()));
    }
}

void PineCAM::applyHeartbeat(const QJsonObject &obj)
{
    deviceOnline = true;
    lastRxMs = QDateTime::currentMSecsSinceEpoch();
    if (obj.contains("deviceId")) deviceId = obj.value("deviceId").toString(deviceId);
    if (obj.contains("firmware")) firmware = obj.value("firmware").toString(firmware);
    if (obj.contains("checklist")) {
        const QString c = obj.value("checklist").toString();
        if (!c.isEmpty()) checklistName = c;
    }
    if (obj.value("schedule").isObject()) {
        QJsonObject s = obj.value("schedule").toObject();
        boardScheduleEnabled = s.value("enabled").toBool(boardScheduleEnabled);
        boardScheduleInterval = s.value("intervalSec").toInt(boardScheduleInterval);
        if (spinInterval) spinInterval->setValue(qBound(15, boardScheduleInterval, 3600));
        if (btnSchedule) btnSchedule->setText(boardScheduleEnabled ? "停止定时巡检" : "开启定时巡检");
    }
    if (obj.contains("voiceEnabled")) {
        boardVoice = obj.value("voiceEnabled").toBool(boardVoice);
        if (chkVoice) {
            QSignalBlocker block(chkVoice);
            chkVoice->setChecked(boardVoice);
        }
    }
    if (obj.contains("pendingAck")) boardPendingAck = obj.value("pendingAck").toInt();
    updateDeviceLabel();
}

void PineCAM::applyStateEvent(const QJsonObject &obj)
{
    if (obj.contains("deviceId")) deviceId = obj.value("deviceId").toString(deviceId);
    if (obj.contains("firmware")) firmware = obj.value("firmware").toString(firmware);
    if (obj.contains("checklist")) checklistName = obj.value("checklist").toString(checklistName);
    if (obj.contains("name")) checklistTitle = obj.value("name").toString(checklistTitle);
    if (obj.value("tasks").isArray()) rebuildTaskList(obj.value("tasks").toArray());
    if (obj.value("schedule").isObject()) {
        QJsonObject s = obj.value("schedule").toObject();
        boardScheduleEnabled = s.value("enabled").toBool(boardScheduleEnabled);
        boardScheduleInterval = s.value("intervalSec").toInt(boardScheduleInterval);
        if (spinInterval) spinInterval->setValue(qBound(15, boardScheduleInterval, 3600));
        if (btnSchedule) btnSchedule->setText(boardScheduleEnabled ? "停止定时巡检" : "开启定时巡检");
    }
    if (obj.contains("voiceEnabled")) {
        boardVoice = obj.value("voiceEnabled").toBool(boardVoice);
        if (chkVoice) {
            QSignalBlocker block(chkVoice);
            chkVoice->setChecked(boardVoice);
        }
    }
    if (obj.contains("pendingAck")) boardPendingAck = obj.value("pendingAck").toInt();
    updateDeviceLabel();
    appendLog(QString("收到板端状态：%1 / %2，任务 %3 项")
                  .arg(deviceId, checklistName).arg(comboTask->count()));
}

void PineCAM::applyChecklistEvent(const QJsonObject &obj)
{
    if (obj.contains("checklist")) checklistName = obj.value("checklist").toString(checklistName);
    if (obj.contains("name")) checklistTitle = obj.value("name").toString(checklistTitle);
    if (obj.value("tasks").isArray()) rebuildTaskList(obj.value("tasks").toArray());
    updateDeviceLabel();
    appendLog(QString("已同步板端巡检清单：%1 %2，共 %3 项")
                  .arg(checklistName, checklistTitle).arg(comboTask->count()));
}

void PineCAM::applyScheduleEvent(const QJsonObject &obj)
{
    boardScheduleEnabled = obj.value("enabled").toBool(false);
    boardScheduleInterval = obj.value("intervalSec").toInt(boardScheduleInterval);
    if (spinInterval) spinInterval->setValue(qBound(15, boardScheduleInterval, 3600));
    if (btnSchedule) btnSchedule->setText(boardScheduleEnabled ? "停止定时巡检" : "开启定时巡检");
    updateDeviceLabel();
    appendLog(boardScheduleEnabled
                  ? QString("板端定时巡检已开启：每 %1 秒自动全检").arg(boardScheduleInterval)
                  : QString("板端定时巡检已关闭"));
}

void PineCAM::applyConfigEvent(const QJsonObject &obj)
{
    boardVoice = obj.value("voiceEnabled").toBool(boardVoice);
    if (chkVoice) {
        QSignalBlocker block(chkVoice);
        chkVoice->setChecked(boardVoice);
    }
    updateDeviceLabel();
    appendLog(QString("板端语音播报：%1").arg(boardVoice ? "开启" : "关闭"));
}

void PineCAM::applyAckEvent(const QJsonObject &obj)
{
    const qint64 eventTs = obj.value("eventTs").toVariant().toLongLong();
    const QString taskId = obj.value("taskId").toString();
    const QString disposition = obj.value("disposition").toString("已确认处置");
    if (eventTs <= 0 || taskId.isEmpty()) return;
    const QString key = keyFor(eventTs, taskId);
    QJsonObject a = ackStore.value(key);
    a["disposition"] = disposition;
    a["ackTs"] = obj.value("ts").toVariant().toLongLong();
    ackStore.insert(key, a);
    saveAckStore();
    if (obj.contains("pendingAck")) boardPendingAck = obj.value("pendingAck").toInt();
    updateAckRows(key, disposition);
    appendLog(QString("处置已同步：%1（%2）").arg(disposition, taskId));
}

void PineCAM::applyHistoryEvent(const QJsonObject &obj)
{
    const QJsonArray events = obj.value("events").toArray();
    for (const QJsonValue &v : events) {
        if (v.isObject()) updateFromPayload(v.toObject(), true);
    }
    appendLog(QString("已同步板端历史记录 %1 条").arg(events.size()));
}

void PineCAM::applyGenericEvent(const QJsonObject &obj)
{
    const QString evt = obj.value("evt").toString();
    if (evt.isEmpty()) return;
    appendLog(QString("收到事件 %1：%2")
                  .arg(evt, QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact)).left(500)));
}

void PineCAM::mqtt_stateChanged_slot(QMqttClient::ClientState state)
{
    if (state == QMqttClient::Connected) {
        labelState->setText("MQTT 已连接");
        labelState->setStyleSheet("color:#2ecc71;");
        {
            QSignalBlocker block(btnConnect);
            btnConnect->setChecked(true);
            btnConnect->setText("断开 MQTT");
        }
        appendLog("MQTT 已连接，订阅上行主题...");
        set.beginGroup("PineCAM");
        set.setValue("server", editServer->text().trimmed());
        set.setValue("port", editPort->text().trimmed());
        set.setValue("upload", editUpload->text().trimmed());
        set.setValue("download", editDownload->text().trimmed());
        set.setValue("taskId", currentTaskId());
        set.endGroup();
        mqttclient->subscribe(QMqttTopicFilter(editUpload->text().trimmed()), 1);
        lastRxMs = QDateTime::currentMSecsSinceEpoch();
        deviceOnline = true;
        updateDeviceLabel();
        QJsonObject getState;
        getState["getState"] = true;
        sendJson(getState, "获取设备状态");
        QJsonObject sync;
        sync["syncHistory"] = true;
        sync["limit"] = 80;
        sendJson(sync, "同步板端历史");
        const QString tid = currentTaskId();
        if (!tid.isEmpty()) {
            QJsonObject st;
            st["setTask"] = tid;
            sendJson(st, "同步当前任务");
        }
    } else if (state == QMqttClient::Disconnected) {
        deviceOnline = false;
        if (wantConnected) {
            labelState->setText("MQTT 已断开，自动重连中...");
            labelState->setStyleSheet("color:#f5b041;");
            {
                QSignalBlocker block(btnConnect);
                btnConnect->setChecked(true);
                btnConnect->setText("断开 MQTT");
            }
        } else {
            labelState->setText("MQTT 未连接");
            labelState->setStyleSheet("color:#f5b041;");
            {
                QSignalBlocker block(btnConnect);
                btnConnect->setChecked(false);
                btnConnect->setText("连接 MQTT");
            }
        }
        updateDeviceLabel();
    } else {
        labelState->setText("MQTT 连接中...");
        labelState->setStyleSheet("color:#f5b041;");
    }
}

void PineCAM::mqtt_messageReceived_slot(const QByteArray &message, const QMqttTopicName &topic)
{
    Q_UNUSED(topic)
    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(message, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        appendLog("收到无法解析的 MQTT 消息: " + QString::fromUtf8(message).left(300));
        return;
    }
    const QJsonObject obj = doc.object();
    lastRxMs = QDateTime::currentMSecsSinceEpoch();
    deviceOnline = true;
    const QString evt = obj.value("evt").toString();
    if (evt != "heartbeat") {
        QString raw = QString::fromUtf8(message);
        if (raw.size() > 1400) raw = raw.left(1400) + "...";
        appendLog("[上行] " + raw);
    }
    updateFromPayload(obj, false);
    updateDeviceLabel();
}

void PineCAM::on_pushButton_connect_clicked(bool checked)
{
    wantConnected = checked;
    if (checked) {
        lastReconnectMs = 0;
        const QString host = editServer->text().trimmed();
        bool ok = false;
        const int port = editPort->text().trimmed().toInt(&ok);
        if (host.isEmpty() || !ok || port <= 0 || port > 65535) {
            wantConnected = false;
            appendLog("连接失败：服务器或端口无效");
            QSignalBlocker block(btnConnect);
            btnConnect->setChecked(false);
            return;
        }
        mqttclient->setHostname(host);
        mqttclient->setPort(quint16(port));
        mqttclient->connectToHost();
        appendLog(QString("正在连接 %1:%2 ...").arg(host).arg(port));
    } else {
        mqttclient->disconnectFromHost();
        appendLog("主动断开 MQTT");
    }
}

void PineCAM::on_pushButton_capture_clicked()
{
    const QString tid = currentTaskId();
    if (tid.isEmpty()) {
        appendLog("没有可用巡检任务，请先同步状态或下发清单");
        return;
    }
    QJsonObject cmd;
    cmd["captureNow"] = true;
    cmd["taskId"] = tid;
    if (!sendJson(cmd, "单项巡检 " + comboTask->currentText())) return;
    labelLevel->setText("巡检中...");
    labelLevel->setStyleSheet("font-size:19px; font-weight:bold; color:#58a6ff;");
    labelNote->setText(QString("已下发单项巡检：%1，等待板端拍照识别并上报。").arg(comboTask->currentText()));
    labelDetail->clear();
}

void PineCAM::on_pushButton_inspectAll_clicked()
{
    if (comboTask->count() == 0) {
        appendLog("没有可用巡检任务，无法全检");
        return;
    }
    QJsonObject cmd;
    cmd["inspectAll"] = true;
    if (!sendJson(cmd, "全检全部任务")) return;
    labelLevel->setText("全检执行中...");
    labelLevel->setStyleSheet("font-size:19px; font-weight:bold; color:#58a6ff;");
    labelNote->setText(QString("已下发全检：板端将依次执行 %1 项任务，并在结束后返回全检汇总。").arg(comboTask->count()));
    labelDetail->clear();
}

void PineCAM::on_pushButton_summary_clicked()
{
    QJsonObject cmd;
    cmd["summary"] = true;
    if (!sendJson(cmd, "班次巡检小结")) return;
    labelLevel->setText("正在生成班次小结...");
    labelLevel->setStyleSheet("font-size:19px; font-weight:bold; color:#58a6ff;");
}

void PineCAM::on_pushButton_ask_clicked()
{
    const QString q = editAsk->text().trimmed();
    if (q.isEmpty()) {
        appendLog("请先输入拍照问答问题");
        return;
    }
    QJsonObject cmd;
    cmd["ask"] = q;
    if (!sendJson(cmd, "拍照问答： " + q)) return;
    labelLevel->setText("拍照问答中...");
    labelLevel->setStyleSheet("font-size:19px; font-weight:bold; color:#58a6ff;");
    labelNote->setText("问：" + q);
    labelDetail->setText("等待板端拍照并调用多模态模型回答...");
}

void PineCAM::on_pushButton_schedule_clicked()
{
    if (!mqttclient || mqttclient->state() != QMqttClient::Connected) {
        appendLog("请先连接 MQTT 再设置定时巡检");
        return;
    }
    QJsonObject payload;
    if (boardScheduleEnabled) {
        payload["enabled"] = false;
        payload["intervalSec"] = boardScheduleInterval;
    } else {
        payload["enabled"] = true;
        payload["intervalSec"] = spinInterval->value();
    }
    QJsonObject cmd;
    cmd["setSchedule"] = payload;
    sendJson(cmd, boardScheduleEnabled ? "关闭定时巡检" : "开启定时巡检");
}

void PineCAM::on_checkBox_voice_clicked(bool checked)
{
    if (!mqttclient || mqttclient->state() != QMqttClient::Connected) {
        appendLog("请先连接 MQTT 再设置语音播报");
        QSignalBlocker block(chkVoice);
        chkVoice->setChecked(boardVoice);
        return;
    }
    QJsonObject payload;
    payload["enabled"] = checked;
    QJsonObject cmd;
    cmd["setVoice"] = payload;
    sendJson(cmd, QString("语音播报%1").arg(checked ? "开启" : "关闭"));
}

void PineCAM::on_pushButton_syncCfg_clicked()
{
    QJsonObject cmd;
    cmd["getState"] = true;
    sendJson(cmd, "从 CAM 同步状态");
}

void PineCAM::on_pushButton_pushCfg_clicked()
{
    QJsonArray tasks;
    for (int r = 0; r < configTable->rowCount(); ++r) {
        auto cell = [&](int c) -> QString {
            QTableWidgetItem *it = configTable->item(r, c);
            return it ? it->text().trimmed() : QString();
        };
        const QString id = cell(0);
        if (id.isEmpty()) continue;
        QString name = cell(1);
        if (name.isEmpty()) name = id;
        QString rule = cell(3).toLower();
        if (rule == "ocr" || rule == "hmi") rule = "label";
        if (rule != "visual" && rule != "label" && rule != "lamp" && rule != "meter") rule = "visual";
        QJsonObject t;
        t["id"] = id;
        t["name"] = name;
        t["obj"] = cell(2).isEmpty() ? QString("target") : cell(2);
        t["rule"] = rule;
        t["goal"] = cell(4);
        t["expected"] = cell(5);
        if (rule == "label") {
            t["use_ocr"] = true;
            const QString kwText = cell(6);
            QJsonArray kws;
            QString normalized = kwText;
            normalized.replace("，", ",").replace("；", ",").replace(";", ",").replace("\n", ",");
            for (const QString &part : normalized.split(',', Qt::SkipEmptyParts)) {
                const QString k = part.trimmed();
                if (!k.isEmpty()) kws.append(k);
            }
            if (!kws.isEmpty()) t["expected_keywords"] = kws;
        }
        if (rule == "meter") {
            bool ok = false;
            if (!cell(7).isEmpty()) {
                double lo = cell(7).toDouble(&ok);
                if (ok) t["min"] = lo;
            }
            if (!cell(8).isEmpty()) {
                double hi = cell(8).toDouble(&ok);
                if (ok) t["max"] = hi;
            }
        }
        tasks.append(t);
    }
    if (tasks.isEmpty()) {
        appendLog("清单为空：至少保留一项任务再下发");
        return;
    }
    QJsonObject plan;
    plan["checklist"] = checklistName.startsWith("custom") ? checklistName : QString("custom-v1");
    plan["name"] = "上位机自定义巡检计划";
    plan["tasks"] = tasks;
    QJsonObject cmd;
    cmd["setChecklist"] = plan;
    if (sendJson(cmd, QString("下发巡检清单（%1 项）").arg(tasks.size()))) {
        labelLevel->setText("清单下发中...");
        labelLevel->setStyleSheet("font-size:19px; font-weight:bold; color:#58a6ff;");
        labelNote->setText("已向下位机下发自定义巡检清单，等待板端保存并回传确认。");
    }
}

void PineCAM::on_pushButton_addTask_clicked()
{
    const int row = configTable->rowCount();
    configTable->insertRow(row);
    QString id = QString("task%1").arg(row + 1);
    configTable->setItem(row, 0, new QTableWidgetItem(id));
    configTable->setItem(row, 1, new QTableWidgetItem("新巡检项"));
    configTable->setItem(row, 2, new QTableWidgetItem("device"));
    configTable->setItem(row, 3, new QTableWidgetItem("visual"));
    configTable->setItem(row, 4, new QTableWidgetItem("检查画面中的目标设备外观、接口与连接状态。"));
    configTable->setItem(row, 5, new QTableWidgetItem("未见明显异常"));
    configTable->setItem(row, 6, new QTableWidgetItem(""));
    configTable->setItem(row, 7, new QTableWidgetItem(""));
    configTable->setItem(row, 8, new QTableWidgetItem(""));
    appendLog(QString("已添加空白任务行 %1，可编辑后下发清单").arg(id));
}

void PineCAM::on_pushButton_delTask_clicked()
{
    int row = configTable->currentRow();
    if (row < 0) row = configTable->rowCount() - 1;
    if (row < 0) return;
    configTable->removeRow(row);
    appendLog(QString("已删除配置行 %1").arg(row + 1));
}

void PineCAM::on_pushButton_ack_clicked()
{
    const int row = alertTable->currentRow();
    if (row < 0) {
        appendLog("请先在“异常处置”列表选中一条待处置记录");
        return;
    }
    QTableWidgetItem *keyItem = alertTable->item(row, 0);
    if (!keyItem) return;
    const QString key = keyItem->data(Qt::UserRole).toString();
    if (key.isEmpty()) return;
    if (ackStore.contains(key)) {
        appendLog("该异常已经处置确认，无需重复操作");
        return;
    }
    const QStringList parts = key.split('|');
    if (parts.size() < 2) return;
    const qint64 eventTs = parts.at(0).toLongLong();
    const QString taskId = key.section('|', 1);
    QString disp = editDisposition->text().trimmed();
    if (disp.isEmpty()) disp = "已确认处置";

    QJsonObject a;
    a["disposition"] = disp;
    a["ackTs"] = QDateTime::currentMSecsSinceEpoch();
    ackStore.insert(key, a);
    saveAckStore();
    updateAckRows(key, disp);
    updateStatsLabel();

    QJsonObject cmd;
    cmd["ack"] = true;
    cmd["taskId"] = taskId;
    cmd["eventTs"] = static_cast<double>(eventTs);
    cmd["disposition"] = disp;
    cmd["operator"] = "Qt 上位机";
    editDisposition->clear();
    appendLog(QString("本地已登记处置：%1（%2），同步板端...").arg(disp, taskId));
    sendJson(cmd, "确认异常处置 " + taskId);
}

void PineCAM::on_pushButton_clear_clicked()
{
    resetLocalView();
}

void PineCAM::on_comboBox_task_currentIndexChanged(int index)
{
    Q_UNUSED(index)
    const QString tid = currentTaskId();
    if (tid.isEmpty()) return;
    set.beginGroup("PineCAM");
    set.setValue("taskId", tid);
    set.endGroup();
    appendLog(QString("选中巡检任务：%1 [%2]").arg(comboTask->currentText(), tid));
    if (mqttclient && mqttclient->state() == QMqttClient::Connected) {
        QJsonObject cmd;
        cmd["setTask"] = tid;
        sendJson(cmd, "切换板端任务 " + tid);
    }
}

void PineCAM::on_pushButton_export_clicked()
{
    const QString reportDir = dataDir() + "/pinecam_reports";
    if (!QDir().mkpath(reportDir)) {
        appendLog("创建报告目录失败: " + reportDir);
        return;
    }
    auto tableHtml = [&](QTableWidget *tbl) -> QString {
        QString h = "<table><thead><tr>";
        for (int c = 0; c < tbl->columnCount(); ++c) {
            QTableWidgetItem *it = tbl->horizontalHeaderItem(c);
            h += "<th>" + (it ? it->text().toHtmlEscaped() : QString()) + "</th>";
        }
        h += "</tr></thead><tbody>";
        for (int r = 0; r < tbl->rowCount(); ++r) {
            h += "<tr>";
            for (int c = 0; c < tbl->columnCount(); ++c) {
                QTableWidgetItem *it = tbl->item(r, c);
                h += "<td>" + (it ? it->text().toHtmlEscaped() : QString()) + "</td>";
            }
            h += "</tr>";
        }
        return h + "</tbody></table>";
    };
    const QString generated = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
    QString html;
    QTextStream ts(&html);
    ts << QStringLiteral("<!DOCTYPE html><html lang=\"zh-CN\"><head><meta charset=\"utf-8\"><title>PineCAM 巡检报告</title>")
       << QStringLiteral("<style>body{font-family:'Microsoft YaHei',sans-serif;margin:24px;color:#1f2937;}")
       << QStringLiteral("h1{font-size:22px;}h2{font-size:16px;margin-top:22px;border-left:4px solid #2b5c94;padding-left:8px;}")
       << QStringLiteral("table{border-collapse:collapse;width:100%;font-size:12px;margin-top:8px;}")
       << QStringLiteral("th,td{border:1px solid #cbd5e1;padding:5px 6px;text-align:left;vertical-align:top;}")
       << QStringLiteral("th{background:#e8eef6;} .meta{font-size:13px;line-height:1.8;}</style></head><body>");
    ts << QStringLiteral("<h1>PineCAM 多模态巡检报告</h1>");
    ts << QStringLiteral("<p class=\"meta\">生成时间：") << generated.toHtmlEscaped()
       << QStringLiteral("<br>设备：") << deviceId.toHtmlEscaped()
       << QStringLiteral(" ｜ 固件：") << firmware.toHtmlEscaped()
       << QStringLiteral(" ｜ 巡检计划：") << checklistName.toHtmlEscaped() << " " << checklistTitle.toHtmlEscaped()
       << QStringLiteral("<br>累计巡检 ") << statTotal << QStringLiteral(" 项 ｜ 正常 ") << statNormal
       << QStringLiteral(" ｜ 待复核 ") << statReview << QStringLiteral(" ｜ 告警 ") << statAlert
       << QStringLiteral(" ｜ 不确定 ") << statUnknown << QStringLiteral(" ｜ 本地待处置 ") << localPendingAck() << "</p>";
    ts << QStringLiteral("<h2>异常处置</h2>") << tableHtml(alertTable);
    ts << QStringLiteral("<h2>巡检记录</h2>") << tableHtml(historyTable);
    ts << QStringLiteral("<h2>拍照问答记录</h2>") << tableHtml(qaTable);
    ts << QStringLiteral("</body></html>");
    const QString path = reportDir + "/pinecam_report_"
        + QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss") + ".html";
    QFile out(path);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        appendLog("导出报告失败: " + out.errorString());
        return;
    }
    out.write(html.toUtf8());
    out.close();
    labelDetail->setText("巡检报告已导出：" + path);
    appendLog("巡检报告已导出： " + path);
}

void PineCAM::on_timer_tick()
{
    if (!mqttclient || mqttclient->state() != QMqttClient::Connected) {
        deviceOnline = false;
        updateDeviceLabel();
        if (wantConnected && mqttclient && mqttclient->state() == QMqttClient::Disconnected) {
            const qint64 now = QDateTime::currentMSecsSinceEpoch();
            if (now - lastReconnectMs >= 5000) {
                lastReconnectMs = now;
                appendLog("自动重连 MQTT ...");
                mqttclient->connectToHost();
            }
        }
        return;
    }
    if (lastRxMs > 0 && QDateTime::currentMSecsSinceEpoch() - lastRxMs > 30000) {
        if (deviceOnline) {
            deviceOnline = false;
            appendLog("超过 30 秒未收到板端心跳，设备标记为离线");
        }
        updateDeviceLabel();
    }
}