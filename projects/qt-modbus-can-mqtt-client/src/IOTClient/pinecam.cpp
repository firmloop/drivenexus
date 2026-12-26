#include "pinecam.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFrame>
#include <QFileInfo>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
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
        "QWidget#PineCAM { background:#0f1723; }"
        "QLabel { color:#e6edf5; }"
        "QPushButton { background:#243247; color:#e8f0fa; border:1px solid #33465f; border-radius:6px; padding:7px 12px; }"
        "QPushButton:hover { background:#2d4059; }"
        "QPushButton:pressed { background:#1d2a3c; }"
        "QPushButton:disabled { background:#1b2534; color:#6b7c93; border-color:#243247; }"
        "QPushButton#primaryButton { background:#1f9d7a; border:none; color:#ffffff; font-weight:bold; padding:9px 18px; }"
        "QPushButton#primaryButton:hover { background:#25ad88; }"
        "QLineEdit, QComboBox, QSpinBox, QPlainTextEdit { background:#131d2b; color:#f4f9ff; border:1px solid #2a3a50; border-radius:5px; padding:4px 6px; }"
        "QTableWidget { background:#131d2b; color:#f4f9ff; gridline-color:#223247; selection-background-color:#244b75; font-size:12px; border:1px solid #223247; border-radius:4px; }"
        "QHeaderView::section { background:#1a2637; color:#aebfd4; padding:5px; border:1px solid #223247; font-size:12px; }"
        "QTabWidget::pane { border:none; top:-1px; }"
        "QTabBar { qproperty-drawBase: 0; background:transparent; }"
        "QTabBar::tab { background:transparent; color:#8fa3bd; padding:8px 14px; margin-right:4px; border-bottom:2px solid transparent; }"
        "QTabBar::tab:selected { color:#ffffff; font-weight:bold; border-bottom:2px solid #1f9d7a; }"
        "QGroupBox { border:1px solid #223247; border-radius:6px; margin-top:12px; padding:12px 10px 10px 10px; color:#dce7f5; }"
        "QGroupBox::title { subcontrol-origin: margin; left:10px; padding:0 4px; }"
        "QCheckBox { color:#e6edf5; }"
        "QScrollArea { border:none; background:transparent; }");

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(18, 14, 18, 12);
    root->setSpacing(10);

    // ---------- header ----------
    auto *head = new QHBoxLayout();
    head->setSpacing(10);
    auto *titleBox = new QVBoxLayout();
    titleBox->setSpacing(1);
    auto *titleLabel = new QLabel("PineCAM 巡检", this);
    titleLabel->setStyleSheet("font-size:21px; font-weight:700; color:#f4f9ff;");
    auto *subLabel = new QLabel("单板视觉核验 · 拍照巡检 · 异常处置", this);
    subLabel->setStyleSheet("font-size:12px; color:#7f93ad;");
    titleBox->addWidget(titleLabel);
    titleBox->addWidget(subLabel);
    head->addLayout(titleBox);
    head->addStretch(1);
    labelState = new QLabel("未连接", this);
    labelState->setStyleSheet("background:#1a2637; color:#f5b041; border:1px solid #2a3a50; border-radius:11px; padding:4px 10px; font-size:12px;");
    head->addWidget(labelState);
    btnConnect = new QPushButton("连接设备", this);
    btnConnect->setCheckable(true);
    btnConnect->setMinimumWidth(96);
    head->addWidget(btnConnect);
    root->addLayout(head);

    labelDevice = new QLabel(this);
    labelDevice->setTextFormat(Qt::RichText);
    labelDevice->setStyleSheet("color:#93a8c3; font-size:12px; padding:0 2px;");
    root->addWidget(labelDevice);

    // ---------- main tabs ----------
    resultTabs = new QTabWidget(this);
    resultTabs->setDocumentMode(true);
    resultTabs->setMinimumHeight(260);

    // ===== Tab 1: 巡检 =====
    auto *homeTab = new QWidget(resultTabs);
    auto *homeLayout = new QVBoxLayout(homeTab);
    homeLayout->setContentsMargins(0, 12, 0, 0);
    homeLayout->setSpacing(12);

    auto *actionCard = new QWidget(homeTab);
    actionCard->setObjectName("actionCard");
    actionCard->setStyleSheet("QWidget#actionCard { background:#141f2f; border:1px solid #223247; border-radius:8px; } QLabel { border:none; background:transparent; }");
    auto *actLayout = new QVBoxLayout(actionCard);
    actLayout->setContentsMargins(14, 12, 14, 12);
    actLayout->setSpacing(8);
    auto *taskRow = new QHBoxLayout();
    taskRow->setSpacing(8);
    auto *taskLbl = new QLabel("巡检任务", actionCard);
    taskLbl->setStyleSheet("color:#8fa3bd; font-size:13px;");
    comboTask = new QComboBox(actionCard);
    comboTask->setMinimumHeight(36);
    comboTask->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    taskRow->addWidget(taskLbl);
    taskRow->addWidget(comboTask, 1);
    btnCapture = new QPushButton("开始巡检", actionCard);
    btnCapture->setObjectName("primaryButton");
    btnCapture->setMinimumHeight(38);
    btnCapture->setMinimumWidth(120);
    btnInspectAll = new QPushButton("全检全部", actionCard);
    btnInspectAll->setMinimumHeight(38);
    taskRow->addWidget(btnCapture);
    taskRow->addWidget(btnInspectAll);
    actLayout->addLayout(taskRow);
    homeLayout->addWidget(actionCard);

    auto *resultCard = new QWidget(homeTab);
    resultCard->setObjectName("resultCard");
    resultCard->setStyleSheet("QWidget#resultCard { background:#141f2f; border:1px solid #223247; border-radius:8px; } QLabel { border:none; background:transparent; }");
    auto *resultLayout = new QVBoxLayout(resultCard);
    resultLayout->setContentsMargins(16, 14, 16, 14);
    resultLayout->setSpacing(6);
    auto *resultTitle = new QLabel("最新结果", resultCard);
    resultTitle->setStyleSheet("font-size:12px; color:#7f93ad;");
    resultLayout->addWidget(resultTitle);
    resultLayout->addStretch(1);
    labelLevel = new QLabel("等待巡检", resultCard);
    labelLevel->setStyleSheet("font-size:24px; font-weight:700; color:#e8f0fa;");
    labelNote = new QLabel("选择任务后点击「开始巡检」，结果会显示在这里。", resultCard);
    labelNote->setWordWrap(true);
    labelNote->setStyleSheet("font-size:14px; color:#dbe6f4;");
    labelDetail = new QLabel("", resultCard);
    labelDetail->setWordWrap(true);
    labelDetail->setStyleSheet("font-size:12px; color:#8195af;");
    labelDetail->setMaximumHeight(54);
    resultLayout->addWidget(labelLevel);
    resultLayout->addWidget(labelNote);
    resultLayout->addWidget(labelDetail);
    resultLayout->addStretch(1);
    homeLayout->addWidget(resultCard, 1);
    resultTabs->addTab(homeTab, "巡检");

    // ===== Tab 2: 待处置 =====
    auto *alertTab = new QWidget(resultTabs);
    auto *alertLayout = new QVBoxLayout(alertTab);
    alertLayout->setContentsMargins(0, 12, 0, 0);
    alertLayout->setSpacing(8);
    auto *alertHint = new QLabel("待复核或告警记录集中在这里；选择一条，填写处置说明后确认。", alertTab);
    alertHint->setStyleSheet("color:#8195af; font-size:12px;");
    alertHint->setWordWrap(true);
    alertLayout->addWidget(alertHint);
    alertTable = new QTableWidget(0, 6, alertTab);
    alertTable->setHorizontalHeaderLabels({"时间", "任务", "级别", "判定", "状态", "处置说明"});
    alertTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    alertTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    alertTable->setSelectionMode(QAbstractItemView::SingleSelection);
    alertTable->verticalHeader()->setVisible(false);
    alertTable->horizontalHeader()->setStretchLastSection(true);
    alertTable->setColumnWidth(0, 84);
    alertTable->setColumnWidth(1, 150);
    alertTable->setColumnWidth(2, 68);
    alertTable->setColumnWidth(3, 78);
    alertTable->setColumnWidth(4, 68);
    alertLayout->addWidget(alertTable, 1);
    auto *ackRow = new QHBoxLayout();
    ackRow->setSpacing(8);
    ackRow->addWidget(new QLabel("处置说明", alertTab));
    editDisposition = new QLineEdit(alertTab);
    editDisposition->setPlaceholderText("例如：已重新插紧排线并复测正常");
    ackRow->addWidget(editDisposition, 1);
    btnAck = new QPushButton("确认处置", alertTab);
    ackRow->addWidget(btnAck);
    alertLayout->addLayout(ackRow);
    resultTabs->addTab(alertTab, "待处置");

    // ===== Tab 3: 巡检记录 =====
    auto *historyTab = new QWidget(resultTabs);
    auto *histLayout = new QVBoxLayout(historyTab);
    histLayout->setContentsMargins(0, 12, 0, 0);
    histLayout->setSpacing(6);
    labelStats = new QLabel(this);
    labelStats->setTextFormat(Qt::RichText);
    labelStats->setStyleSheet("color:#93a8c3; font-size:12px; padding:0 2px;");
    histLayout->addWidget(labelStats);
    historyTable = new QTableWidget(0, 7, historyTab);
    historyTable->setHorizontalHeaderLabels({"时间", "任务", "级别", "判定", "来源", "处置", "说明"});
    historyTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    historyTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    historyTable->setSelectionMode(QAbstractItemView::SingleSelection);
    historyTable->verticalHeader()->setVisible(false);
    historyTable->horizontalHeader()->setStretchLastSection(true);
    historyTable->setColumnWidth(0, 82);
    historyTable->setColumnWidth(1, 150);
    historyTable->setColumnWidth(2, 64);
    historyTable->setColumnWidth(3, 78);
    historyTable->setColumnWidth(4, 76);
    historyTable->setColumnWidth(5, 64);
    histLayout->addWidget(historyTable, 1);
    resultTabs->addTab(historyTab, "巡检记录");

    // ===== Tab 4: 设置 =====
    auto *settingsTab = new QWidget(resultTabs);
    auto *settingsOuter = new QVBoxLayout(settingsTab);
    settingsOuter->setContentsMargins(0, 12, 0, 0);
    auto *scroll = new QScrollArea(settingsTab);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *settingsBody = new QWidget(scroll);
    settingsBody->setObjectName("settingsBody");
    settingsBody->setStyleSheet("QWidget#settingsBody { background:transparent; }");
    auto *settingsLayout = new QVBoxLayout(settingsBody);
    settingsLayout->setContentsMargins(0, 0, 8, 0);
    settingsLayout->setSpacing(10);

    auto *connGroup = new QGroupBox("连接设置", settingsBody);
    auto *connGrid = new QGridLayout(connGroup);
    connGrid->setContentsMargins(12, 16, 12, 10);
    connGrid->setHorizontalSpacing(8);
    connGrid->setVerticalSpacing(6);
    editServer = new QLineEdit(connGroup);
    editPort = new QLineEdit(connGroup);
    editUpload = new QLineEdit(connGroup);
    editDownload = new QLineEdit(connGroup);
    editServer->setText("broker.emqx.io");
    editPort->setText("1883");
    editUpload->setText("PINECAM/UPLoad/maixcam2-943c");
    editDownload->setText("PINECAM/DownLoad/maixcam2-943c");
    editPort->setMaximumWidth(90);
    connGrid->addWidget(new QLabel("MQTT 服务器", connGroup), 0, 0);
    connGrid->addWidget(editServer, 0, 1);
    connGrid->addWidget(new QLabel("端口", connGroup), 0, 2);
    connGrid->addWidget(editPort, 0, 3);
    connGrid->addWidget(new QLabel("上行主题", connGroup), 1, 0);
    connGrid->addWidget(editUpload, 1, 1);
    connGrid->addWidget(new QLabel("下行主题", connGroup), 1, 2);
    connGrid->addWidget(editDownload, 1, 3);
    connGrid->setColumnStretch(1, 1);
    connGrid->setColumnStretch(3, 1);
    settingsLayout->addWidget(connGroup);

    auto *runGroup = new QGroupBox("定时与播报", settingsBody);
    auto *runRow = new QHBoxLayout(runGroup);
    runRow->setContentsMargins(12, 16, 12, 10);
    runRow->setSpacing(8);
    spinInterval = new QSpinBox(runGroup);
    spinInterval->setRange(15, 3600);
    spinInterval->setValue(60);
    spinInterval->setSuffix(" 秒");
    spinInterval->setMinimumWidth(95);
    btnSchedule = new QPushButton("开启定时巡检", runGroup);
    chkVoice = new QCheckBox("语音播报", runGroup);
    chkVoice->setChecked(true);
    runRow->addWidget(new QLabel("全检周期", runGroup));
    runRow->addWidget(spinInterval);
    runRow->addWidget(btnSchedule);
    runRow->addSpacing(6);
    runRow->addWidget(chkVoice);
    runRow->addStretch(1);
    settingsLayout->addWidget(runGroup);

    auto *dataGroup = new QGroupBox("数据与报告", settingsBody);
    auto *dataRow = new QHBoxLayout(dataGroup);
    dataRow->setContentsMargins(12, 16, 12, 10);
    dataRow->setSpacing(8);
    btnSummary = new QPushButton("班次小结", dataGroup);
    btnExport = new QPushButton("导出报告", dataGroup);
    btnClear = new QPushButton("清空界面", dataGroup);
    dataRow->addWidget(btnSummary);
    dataRow->addWidget(btnExport);
    dataRow->addWidget(btnClear);
    auto *clearHint = new QLabel("清空只影响界面显示，不删除板端历史。", dataGroup);
    clearHint->setStyleSheet("color:#7f93ad; font-size:12px;");
    dataRow->addWidget(clearHint, 1);
    settingsLayout->addWidget(dataGroup);

    auto *qaGroup = new QGroupBox("拍照问答", settingsBody);
    auto *qaLayout = new QVBoxLayout(qaGroup);
    qaLayout->setContentsMargins(12, 16, 12, 10);
    qaLayout->setSpacing(8);
    auto *askRow = new QHBoxLayout();
    askRow->setSpacing(8);
    editAsk = new QLineEdit(qaGroup);
    editAsk->setPlaceholderText("例如：这块板卡上有哪些接口？");
    btnAsk = new QPushButton("拍照提问", qaGroup);
    askRow->addWidget(editAsk, 1);
    askRow->addWidget(btnAsk);
    qaLayout->addLayout(askRow);
    qaTable = new QTableWidget(0, 3, qaGroup);
    qaTable->setHorizontalHeaderLabels({"时间", "问题", "回答"});
    qaTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    qaTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    qaTable->verticalHeader()->setVisible(false);
    qaTable->horizontalHeader()->setStretchLastSection(true);
    qaTable->setColumnWidth(0, 70);
    qaTable->setColumnWidth(1, 220);
    qaTable->setMinimumHeight(110);
    qaTable->setMaximumHeight(150);
    qaLayout->addWidget(qaTable);
    settingsLayout->addWidget(qaGroup);

    auto *configGroup = new QGroupBox("巡检计划", settingsBody);
    auto *configLayout = new QVBoxLayout(configGroup);
    configLayout->setContentsMargins(12, 16, 12, 10);
    configLayout->setSpacing(8);
    configTable = new QTableWidget(0, 9, configGroup);
    configTable->setHorizontalHeaderLabels({"任务ID", "名称", "对象", "规则", "目标描述", "基线", "关键词(逗号分隔)", "下限", "上限"});
    configTable->verticalHeader()->setVisible(false);
    configTable->horizontalHeader()->setStretchLastSection(true);
    configTable->setColumnWidth(0, 96);
    configTable->setColumnWidth(1, 130);
    configTable->setColumnWidth(2, 62);
    configTable->setColumnWidth(3, 76);
    configTable->setColumnWidth(4, 210);
    configTable->setColumnWidth(5, 160);
    configTable->setColumnWidth(6, 170);
    configTable->setColumnWidth(7, 48);
    configTable->setColumnWidth(8, 48);
    configTable->setMinimumHeight(150);
    configLayout->addWidget(configTable);
    auto *configHint = new QLabel("规则：visual 外观 / label OCR / lamp 灯态 / meter 读数。修改后点「下发清单到 CAM」生效。", configGroup);
    configHint->setWordWrap(true);
    configHint->setStyleSheet("color:#7f93ad; font-size:12px;");
    configLayout->addWidget(configHint);
    auto *cfgRow = new QHBoxLayout();
    cfgRow->setSpacing(8);
    btnSyncCfg = new QPushButton("从 CAM 同步", configGroup);
    btnPushCfg = new QPushButton("下发清单到 CAM", configGroup);
    btnAddTask = new QPushButton("添加任务", configGroup);
    btnDelTask = new QPushButton("删除选中", configGroup);
    cfgRow->addWidget(btnSyncCfg);
    cfgRow->addWidget(btnPushCfg);
    cfgRow->addWidget(btnAddTask);
    cfgRow->addWidget(btnDelTask);
    cfgRow->addStretch(1);
    configLayout->addLayout(cfgRow);
    settingsLayout->addWidget(configGroup);

    auto *logGroup = new QGroupBox("运行日志", settingsBody);
    auto *logLayout = new QVBoxLayout(logGroup);
    logLayout->setContentsMargins(12, 16, 12, 10);
    logView = new QPlainTextEdit(logGroup);
    logView->setReadOnly(true);
    logView->setMaximumBlockCount(500);
    logView->setMinimumHeight(90);
    logView->setMaximumHeight(130);
    logLayout->addWidget(logView);
    settingsLayout->addWidget(logGroup);
    settingsLayout->addStretch(1);

    scroll->setWidget(settingsBody);
    settingsOuter->addWidget(scroll);
    resultTabs->addTab(settingsTab, "设置");

    root->addWidget(resultTabs, 1);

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
    appendLog("PineCAM 工作台已就绪。");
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
    labelLevel->setText("等待巡检");
    labelLevel->setStyleSheet("font-size:24px; font-weight:700; color:#e8f0fa;");
    labelNote->setText("界面已清空；本地缓存和板端历史不会被删除，重启后会重新加载。");
    labelDetail->clear();
    updateStatsLabel();
    appendLog("已清空当前界面显示；未删除本地 JSONL / 处置缓存与板端历史。");
}

void PineCAM::updateStatsLabel()
{
    const int pending = localPendingAck();
    if (labelStats) {
        labelStats->setText(
            QString("累计巡检 %1 ｜ 正常 %2 ｜ 待复核 %3 ｜ 告警 %4")
                .arg(statTotal)
                .arg(statNormal)
                .arg(statReview)
                .arg(statAlert));
    }
    if (resultTabs && resultTabs->count() > 1) {
        resultTabs->setTabText(1, pending > 0 ? QString("待处置 (%1)").arg(pending) : QString("待处置"));
    }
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
    const QString state = deviceOnline
        ? "<span style='color:#2ecc71;'>● 在线</span>"
        : "<span style='color:#f5b041;'>● 离线</span>";
    const int pending = localPendingAck();
    QString text = QString("设备 %1 · 固件 %2 · %3")
                       .arg(deviceId.toHtmlEscaped(), firmware.toHtmlEscaped(), state);
    if (pending > 0) {
        text += QString(" · <span style='color:#f5b041;'>待处置 %1</span>").arg(pending);
    }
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

    const QString timeStr = ts > 0
        ? QDateTime::fromMSecsSinceEpoch(ts).toString("HH:mm:ss")
        : QString("-");

    if (!seenEvents.contains(key)) {
        seenEvents.insert(key);
        appendLocalLine(obj);
        ++statTotal;
        if (level == "normal") ++statNormal;
        else if (level == "alert") ++statAlert;
        else ++statReview;
        if (verdict == "unknown") ++statUnknown;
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
        labelLevel->setText(levelLabel(level));
        labelLevel->setStyleSheet(QString("font-size:24px; font-weight:700; color:%1;").arg(levelColor(level)));
        QString shortNote = note;
        if (shortNote.contains("模型未返回合法结构化结果")) {
            shortNote = "识别结果格式异常，已转入人工复核";
        } else if (shortNote.size() > 90) {
            shortNote = shortNote.left(90) + "…";
        }
        labelNote->setText(shortNote.isEmpty() ? QString("巡检完成") : shortNote);
        QString meta = QString("%1 · %2").arg(taskName, timeStr);
        if (!source.isEmpty()) meta += " · " + source;
        if (acked && level != "normal") meta += " · 已处置";
        labelDetail->setText(meta);
    }
}

void PineCAM::applySummaryEvent(const QJsonObject &obj)
{
    const qint64 ts = obj.value("ts").toVariant().toLongLong();
    lastResultTs = qMax(lastResultTs, ts);
    labelLevel->setText("班次巡检小结");
    labelLevel->setStyleSheet("font-size:24px; font-weight:700; color:#58a6ff;");
    labelNote->setText(obj.value("note").toString(obj.value("summary").toString()));
    labelDetail->setText(QString("共 %1 项 · 正常 %2 · 待复核 %3 · 告警 %4")
                             .arg(obj.value("total").toInt())
                             .arg(obj.value("normal").toInt())
                             .arg(obj.value("review").toInt())
                             .arg(obj.value("alert").toInt()));
}

void PineCAM::applyPatrolEvent(const QJsonObject &obj)
{
    const qint64 ts = obj.value("ts").toVariant().toLongLong();
    lastResultTs = qMax(lastResultTs, ts);
    const int alert = obj.value("alert").toInt();
    const int review = obj.value("review").toInt();
    const QString color = alert > 0 ? "#e1555f" : (review > 0 ? "#f5b041" : "#2ecc71");
    labelLevel->setText("全检完成");
    labelLevel->setStyleSheet(QString("font-size:24px; font-weight:700; color:%1;").arg(color));
    labelNote->setText(obj.value("note").toString());
    const double sec = obj.value("duration_ms").toDouble() / 1000.0;
    labelDetail->setText(QString("共 %1 项 · 正常 %2 · 待复核 %3 · 告警 %4 · 用时 %5 秒")
                             .arg(obj.value("total").toInt())
                             .arg(obj.value("normal").toInt())
                             .arg(obj.value("review").toInt())
                             .arg(obj.value("alert").toInt())
                             .arg(sec, 0, 'f', 1));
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
        labelLevel->setStyleSheet("font-size:24px; font-weight:700; color:#58a6ff;");
        labelNote->setText("问：" + question + "\n答：" + answer);
        const double sec = obj.value("duration_ms").toDouble() / 1000.0;
        labelDetail->setText(QString("%1 · 用时 %2 秒")
                                 .arg(obj.value("source").toString())
                                 .arg(sec, 0, 'f', 1));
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
    updateStatsLabel();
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
        labelState->setText("已连接");
        labelState->setStyleSheet("background:#123227; color:#2ecc71; border:1px solid #1d4d39; border-radius:11px; padding:4px 10px; font-size:12px;");
        {
            QSignalBlocker block(btnConnect);
            btnConnect->setChecked(true);
            btnConnect->setText("断开");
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
            labelState->setText("重连中…");
            labelState->setStyleSheet("background:#332818; color:#f5b041; border:1px solid #4a3a20; border-radius:11px; padding:4px 10px; font-size:12px;");
            {
                QSignalBlocker block(btnConnect);
                btnConnect->setChecked(true);
                btnConnect->setText("断开");
            }
        } else {
            labelState->setText("未连接");
            labelState->setStyleSheet("background:#332818; color:#f5b041; border:1px solid #4a3a20; border-radius:11px; padding:4px 10px; font-size:12px;");
            {
                QSignalBlocker block(btnConnect);
                btnConnect->setChecked(false);
                btnConnect->setText("连接设备");
            }
        }
        updateDeviceLabel();
    } else {
        labelState->setText("连接中…");
        labelState->setStyleSheet("background:#1a2637; color:#8fa3bd; border:1px solid #2a3a50; border-radius:11px; padding:4px 10px; font-size:12px;");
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
    labelLevel->setText("正在巡检");
    labelLevel->setStyleSheet("font-size:24px; font-weight:700; color:#58a6ff;");
    labelNote->setText("已下发：" + comboTask->currentText());
    labelDetail->setText("等待板端拍照识别…");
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
    labelLevel->setText("正在全检");
    labelLevel->setStyleSheet("font-size:24px; font-weight:700; color:#58a6ff;");
    labelNote->setText(QString("共 %1 项任务，完成后显示汇总").arg(comboTask->count()));
    labelDetail->clear();
}

void PineCAM::on_pushButton_summary_clicked()
{
    QJsonObject cmd;
    cmd["summary"] = true;
    if (!sendJson(cmd, "班次巡检小结")) return;
    labelLevel->setText("正在生成小结");
    labelLevel->setStyleSheet("font-size:24px; font-weight:700; color:#58a6ff;");
    labelDetail->clear();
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
    labelLevel->setText("正在拍照问答");
    labelLevel->setStyleSheet("font-size:24px; font-weight:700; color:#58a6ff;");
    labelNote->setText("问：" + q);
    labelDetail->setText("等待回答…");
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
        labelLevel->setStyleSheet("font-size:24px; font-weight:700; color:#58a6ff;");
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
        appendLog("请先在「待处置」列表选中一条记录");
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