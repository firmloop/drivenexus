#include "pinecam.h"

#include <QAbstractItemView>
#include <QComboBox>
#include <QDateTime>
#include <QFont>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QJsonValue>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTabWidget>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTime>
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
    root->setContentsMargins(18, 12, 18, 14);
    root->setSpacing(8);

    QLabel *title = new QLabel(tr("松果 CAM 现场巡检"), this);
    QFont titleFont;
    titleFont.setFamily("Microsoft YaHei");
    titleFont.setPointSize(16);
    titleFont.setBold(true);
    title->setFont(titleFont);
    title->setStyleSheet("color:white;");
    root->addWidget(title);

    QLabel *subtitle = new QLabel(
        tr("按巡检清单选择任务并下发拍照，板端完成识别与规则判定后回传结构化结果；可生成班次小结并查看本机巡检记录。"),
        this);
    subtitle->setWordWrap(true);
    subtitle->setStyleSheet("color:#c9d1dc;");
    root->addWidget(subtitle);

    QFormLayout *form = new QFormLayout;
    form->setHorizontalSpacing(12);
    form->setVerticalSpacing(6);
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

    QHBoxLayout *taskRow = new QHBoxLayout;
    taskRow->setSpacing(10);

    QLabel *taskLabel = new QLabel(tr("巡检任务"), this);
    taskLabel->setStyleSheet("color:white;");
    taskRow->addWidget(taskLabel);

    comboTask = new QComboBox(this);
    comboTask->setMinimumWidth(250);
    comboTask->setMinimumHeight(34);
    comboTask->setStyleSheet(
        "QComboBox{background:white;color:#111;padding:4px 8px;border-radius:4px;}"
        "QComboBox QAbstractItemView{background:white;color:#111;selection-background-color:#dfe3ff;selection-color:#111;}");
    comboTask->addItem(tr("电控面板检查 (panel)"), "panel");
    comboTask->addItem(tr("指示灯状态巡检 (lamp)"), "lamp");
    comboTask->addItem(tr("铭牌丝印核对 (label)"), "label");
    comboTask->addItem(tr("线束接头巡检 (wire)"), "wire");
    comboTask->addItem(tr("作业机构巡检 (joint)"), "joint");
    comboTask->addItem(tr("仪表读数记录 (meter)"), "meter");
    const int savedIdx = comboTask->findData(set.value("PineCAM/taskId", "panel").toString());
    if (savedIdx >= 0)
        comboTask->setCurrentIndex(savedIdx);
    taskRow->addWidget(comboTask);

    btnCapture = new QPushButton(tr("拍照巡检"), this);
    btnCapture->setMinimumHeight(34);
    btnCapture->setMinimumWidth(108);
    btnCapture->setStyleSheet(
        "QPushButton{border-radius:5px;background-color:#5354cb;color:white;padding:4px 12px;font-weight:bold;}"
        "QPushButton:pressed{background-color:#3f40a8;}");
    taskRow->addWidget(btnCapture);

    btnSummary = new QPushButton(tr("生成班次小结"), this);
    btnSummary->setMinimumHeight(34);
    btnSummary->setMinimumWidth(116);
    btnSummary->setStyleSheet(
        "QPushButton{border-radius:5px;background-color:#1f7a8c;color:white;padding:4px 12px;}"
        "QPushButton:pressed{background-color:#155e6d;}");
    taskRow->addWidget(btnSummary);

    btnClear = new QPushButton(tr("清空本机显示"), this);
    btnClear->setMinimumHeight(34);
    btnClear->setMinimumWidth(108);
    btnClear->setStyleSheet(
        "QPushButton{border-radius:5px;background-color:white;color:#111;padding:4px 12px;}");
    taskRow->addWidget(btnClear);
    taskRow->addStretch();
    root->addLayout(taskRow);

    QHBoxLayout *ctrlRow = new QHBoxLayout;
    ctrlRow->setSpacing(10);
    btnConnect = new QPushButton(tr("连接服务器"), this);
    btnConnect->setCheckable(true);
    btnConnect->setMinimumHeight(34);
    btnConnect->setMinimumWidth(120);
    btnConnect->setStyleSheet(
        "QPushButton{border-radius:5px;background-color:white;color:#111;padding:4px 12px;}"
        "QPushButton:pressed{color:white;background-color:#5354cb;}"
        "QPushButton:checked{color:white;background-color:#5354cb;}");
    ctrlRow->addWidget(btnConnect);

    labelState = new QLabel(tr("状态：未连接"), this);
    labelState->setStyleSheet("color:#c9d1dc;");
    ctrlRow->addWidget(labelState);
    ctrlRow->addStretch();
    root->addLayout(ctrlRow);

    labelStats = new QLabel(this);
    labelStats->setTextFormat(Qt::RichText);
    labelStats->setStyleSheet(
        "color:#e6edf3;background-color:rgba(255,255,255,12);border-radius:4px;padding:4px 8px;");
    root->addWidget(labelStats);
    updateStatsLabel();

    QFrame *resultCard = new QFrame(this);
    resultCard->setObjectName("resultCard");
    resultCard->setStyleSheet(
        "QFrame#resultCard{background-color:rgba(255,255,255,10);border:1px solid rgba(255,255,255,35);border-radius:6px;}"
        "QFrame#resultCard QLabel{background:transparent;border:none;}");
    QVBoxLayout *resultLay = new QVBoxLayout(resultCard);
    resultLay->setContentsMargins(10, 8, 10, 8);
    resultLay->setSpacing(4);

    labelLevel = new QLabel(tr("最新结果：暂无"), resultCard);
    labelLevel->setWordWrap(true);
    labelLevel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    labelLevel->setStyleSheet("color:white;font-weight:bold;");
    resultLay->addWidget(labelLevel);

    labelNote = new QLabel(tr("等待下发巡检任务。点击“拍照巡检”后，板端将按所选任务执行识别、规则判定并上报。"), resultCard);
    labelNote->setWordWrap(true);
    labelNote->setMaximumHeight(58);
    labelNote->setTextInteractionFlags(Qt::TextSelectableByMouse);
    labelNote->setStyleSheet("color:#e6edf3;");
    resultLay->addWidget(labelNote);

    labelDetail = new QLabel(tr("结构化详情（清单、基线、OCR、字段）将显示在这里。"), resultCard);
    labelDetail->setWordWrap(true);
    labelDetail->setMaximumHeight(70);
    labelDetail->setTextInteractionFlags(Qt::TextSelectableByMouse);
    labelDetail->setStyleSheet("color:#9fb0c7;");
    resultLay->addWidget(labelDetail);
    root->addWidget(resultCard);

    resultTabs = new QTabWidget(this);
    resultTabs->setStyleSheet(
        "QTabWidget::pane{border:1px solid rgba(255,255,255,40);border-radius:4px;}"
        "QTabBar::tab{background:rgba(255,255,255,20);color:#c9d1dc;padding:5px 14px;}"
        "QTabBar::tab:selected{background:#5354cb;color:white;}");

    historyTable = new QTableWidget(0, 6, resultTabs);
    historyTable->setHorizontalHeaderLabels(
        QStringList() << tr("时间") << tr("任务") << tr("对象") << tr("级别") << tr("判定") << tr("说明"));
    historyTable->verticalHeader()->setVisible(false);
    historyTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    historyTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    historyTable->setSelectionMode(QAbstractItemView::SingleSelection);
    historyTable->setAlternatingRowColors(true);
    historyTable->setWordWrap(false);
    historyTable->horizontalHeader()->setStretchLastSection(true);
    historyTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Fixed);
    historyTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Fixed);
    historyTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Fixed);
    historyTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Fixed);
    historyTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Fixed);
    historyTable->setColumnWidth(0, 140);
    historyTable->setColumnWidth(1, 160);
    historyTable->setColumnWidth(2, 62);
    historyTable->setColumnWidth(3, 72);
    historyTable->setColumnWidth(4, 82);
    historyTable->setStyleSheet(
        "QTableWidget{background-color:white;color:#111;gridline-color:#d7dde8;selection-background-color:#dfe3ff;selection-color:#111;}"
        "QHeaderView::section{background-color:#e8ecf5;color:#111;padding:4px;border:none;"
        "border-right:1px solid #d7dde8;border-bottom:1px solid #d7dde8;font-weight:bold;}");
    resultTabs->addTab(historyTable, tr("巡检记录"));

    logView = new QPlainTextEdit(resultTabs);
    logView->setReadOnly(true);
    logView->setMaximumBlockCount(400);
    logView->setPlaceholderText(tr("收到 PINECAM 上行消息及下行指令后，会在这里留下通信日志。"));
    logView->setStyleSheet("QPlainTextEdit{background:white;color:#111;border:none;padding:6px;}");
    resultTabs->addTab(logView, tr("通信日志"));
    resultTabs->setMinimumHeight(210);
    root->addWidget(resultTabs, 1);

    connect(btnConnect, &QPushButton::clicked, this, &PineCAM::on_pushButton_connect_clicked);
    connect(btnCapture, &QPushButton::clicked, this, &PineCAM::on_pushButton_capture_clicked);
    connect(btnSummary, &QPushButton::clicked, this, &PineCAM::on_pushButton_summary_clicked);
    connect(btnClear, &QPushButton::clicked, this, &PineCAM::on_pushButton_clear_clicked);
    connect(comboTask, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &PineCAM::on_comboBox_task_currentIndexChanged);
}

void PineCAM::appendLog(const QString &line)
{
    if (logView == nullptr)
        return;
    const QString stamped = QString("[%1] %2")
        .arg(QTime::currentTime().toString("HH:mm:ss"), line);
    logView->appendPlainText(stamped);
    qDebug().noquote() << stamped;
}

QString PineCAM::currentTaskId() const
{
    if (comboTask == nullptr)
        return QString();
    return comboTask->currentData().toString();
}

QString PineCAM::taskNameForId(const QString &taskId) const
{
    if (comboTask == nullptr)
        return taskId;
    const int idx = comboTask->findData(taskId);
    if (idx < 0)
        return QString();
    QString text = comboTask->itemText(idx);
    const int pos = text.lastIndexOf(" (");
    if (pos > 0)
        text = text.left(pos);
    return text;
}

QString PineCAM::levelLabel(const QString &level)
{
    if (level == "normal")
        return tr("正常");
    if (level == "review")
        return tr("待复核");
    if (level == "alert")
        return tr("告警");
    return level.isEmpty() ? tr("-") : level;
}

QString PineCAM::levelColor(const QString &level)
{
    if (level == "normal")
        return "#2ecc71";
    if (level == "review")
        return "#f0b429";
    if (level == "alert")
        return "#ff6b6b";
    return "#ffffff";
}

QString PineCAM::verdictLabel(const QString &verdict)
{
    if (verdict == "match")
        return tr("核对一致");
    if (verdict == "review")
        return tr("需关注");
    if (verdict == "unknown")
        return tr("不确定");
    return verdict.isEmpty() ? tr("-") : verdict;
}

QString PineCAM::formatFields(const QJsonObject &fields)
{
    if (fields.isEmpty())
        return QString();
    QString text = QString::fromUtf8(QJsonDocument(fields).toJson(QJsonDocument::Compact));
    text.replace("\",\"", "\", \"");
    if (text.size() > 360)
        text = text.left(357) + "...";
    return text;
}

void PineCAM::updateStatsLabel()
{
    if (labelStats == nullptr)
        return;
    labelStats->setText(
        tr("本机累计：巡检 %1 ｜ <span style='color:#2ecc71;'>正常 %2</span> ｜ "
           "<span style='color:#f0b429;'>待复核 %3</span> ｜ "
           "<span style='color:#ff6b6b;'>告警 %4</span> ｜ "
           "<span style='color:#94a3b8;'>不确定 %5</span>")
            .arg(statTotal)
            .arg(statNormal)
            .arg(statReview)
            .arg(statAlert)
            .arg(statUnknown));
}

void PineCAM::addHistoryRow(const QString &timeStr, const QString &taskName, const QString &objName,
                            const QString &level, const QString &verdict, const QString &note)
{
    if (historyTable == nullptr)
        return;
    historyTable->insertRow(0);
    QString shortTime = timeStr;
    if (shortTime.size() >= 19 && shortTime.at(4) == '-' && shortTime.at(10) == ' ')
        shortTime = shortTime.mid(11);
    const QStringList cols = QStringList()
        << shortTime
        << (taskName.isEmpty() ? tr("-") : taskName)
        << (objName.isEmpty() ? tr("-") : objName)
        << levelLabel(level)
        << verdictLabel(verdict)
        << (note.isEmpty() ? tr("-") : note);
    for (int c = 0; c < cols.size(); ++c) {
        QTableWidgetItem *item = new QTableWidgetItem(cols.at(c));
        item->setToolTip(c == 0 ? timeStr : cols.at(c));
        if (c == 3)
            item->setForeground(QBrush(QColor(levelColor(level))));
        historyTable->setItem(0, c, item);
    }
    historyTable->setRowHeight(0, 26);
    while (historyTable->rowCount() > 100)
        historyTable->removeRow(historyTable->rowCount() - 1);
}

void PineCAM::resetLocalView()
{
    statTotal = statNormal = statReview = statAlert = statUnknown = 0;
    seenEvents.clear();
    if (historyTable != nullptr) {
        while (historyTable->rowCount() > 0)
            historyTable->removeRow(0);
    }
    if (logView != nullptr)
        logView->clear();
    updateStatsLabel();
    labelLevel->setStyleSheet("color:white;font-weight:bold;");
    labelLevel->setText(tr("最新结果：暂无"));
    labelNote->setText(tr("等待下发巡检任务。点击“拍照巡检”后，板端将按所选任务执行识别、规则判定并上报。"));
    labelDetail->setText(tr("结构化详情（清单、基线、OCR、字段）将显示在这里。"));
}

bool PineCAM::sendJson(const QJsonObject &cmd, const QString &purpose)
{
    if (mqttclient == nullptr || mqttclient->state() != QMqttClient::Connected) {
        appendLog(tr("[下行] 尚未连接 MQTT，无法下发%1").arg(purpose));
        return false;
    }
    const QString topic = editDownload->text().trimmed();
    if (topic.isEmpty()) {
        appendLog(tr("[下行] 下行主题为空，无法下发%1").arg(purpose));
        return false;
    }
    const QByteArray payload = QJsonDocument(cmd).toJson(QJsonDocument::Compact);
    mqttclient->publish(QMqttTopicName(topic), payload, 1);
    appendLog(tr("[下行] %1 %2  （%3）").arg(topic, QString::fromUtf8(payload), purpose));
    return true;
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
        QJsonObject syncCmd;
        syncCmd.insert("setTask", currentTaskId());
        sendJson(syncCmd, tr("同步当前任务"));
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
    const QString evt = obj.value("evt").toString();
    if (evt == "check")
        applyCheckEvent(obj);
    else if (evt == "summary")
        applySummaryEvent(obj);
    else
        applyGenericEvent(obj);
}

void PineCAM::applyCheckEvent(const QJsonObject &obj)
{
    const QString level = obj.value("level").toString();
    const QString objName = obj.value("obj").toString();
    const QString verdict = obj.value("verdict").toString();
    const QString checklist = obj.value("checklist").toString();
    const QString taskId = obj.value("taskId").toString();
    const QString taskName = obj.value("taskName").toString();
    const QString source = obj.value("source").toString();
    const QString expected = obj.value("expected").toString();
    const QString ocr = obj.value("ocr").toString();
    const QJsonObject fields = obj.value("fields").toObject();

    QString note = obj.value("note").toString();
    if (note.isEmpty())
        note = obj.value("summary").toString();

    const qint64 ts = obj.value("ts").toVariant().toLongLong();
    const QString timeStr = ts > 0
        ? QDateTime::fromMSecsSinceEpoch(ts).toString("yyyy-MM-dd HH:mm:ss")
        : tr("未提供时间");

    const QString color = levelColor(level);
    labelLevel->setStyleSheet(QString("color:%1;font-weight:bold;").arg(color));
    labelLevel->setText(tr("最新结果：[%1 / %2]  %3 ｜ 对象 %4 ｜ 来源 %5 ｜ %6")
                            .arg(levelLabel(level),
                                 level.isEmpty() ? "-" : level,
                                 taskName.isEmpty() ? (taskId.isEmpty() ? tr("未命名任务") : taskId) : taskName,
                                 objName.isEmpty() ? "-" : objName,
                                 source.isEmpty() ? "-" : source,
                                 timeStr));
    labelNote->setText(tr("判定：%1（%2） ｜ %3")
                           .arg(verdictLabel(verdict),
                                verdict.isEmpty() ? "-" : verdict,
                                note.isEmpty() ? "-" : note));

    QStringList details;
    if (!checklist.isEmpty())
        details << tr("清单 %1").arg(checklist);
    if (!taskId.isEmpty())
        details << tr("任务ID %1").arg(taskId);
    if (!expected.isEmpty())
        details << tr("基线 %1").arg(expected);
    if (!ocr.isEmpty())
        details << tr("OCR %1").arg(QString(ocr).simplified());
    const QString fieldText = formatFields(fields);
    if (!fieldText.isEmpty())
        details << tr("字段 %1").arg(fieldText);
    labelDetail->setText(details.join(" ｜ "));

    const QString dedupeKey = QString("%1|%2|%3|%4|%5")
        .arg(ts).arg(taskId, level, verdict, note);
    if (!seenEvents.contains(dedupeKey)) {
        seenEvents.insert(dedupeKey);
        ++statTotal;
        if (level == "normal")
            ++statNormal;
        else if (level == "review")
            ++statReview;
        else if (level == "alert")
            ++statAlert;
        if (verdict == "unknown")
            ++statUnknown;
        updateStatsLabel();
        const QString displayTask = taskName.isEmpty() ? taskNameForId(taskId) : taskName;
        addHistoryRow(timeStr, displayTask, objName, level, verdict, note);
    }

    appendLog(tr("  [结果] 任务=%1(%2) 对象=%3 level=%4 verdict=%5 来源=%6\n  说明：%7")
                  .arg(taskName.isEmpty() ? taskNameForId(taskId) : taskName,
                       taskId.isEmpty() ? "-" : taskId,
                       objName.isEmpty() ? "-" : objName,
                       level.isEmpty() ? "-" : level,
                       verdict.isEmpty() ? "-" : verdict,
                       source.isEmpty() ? "-" : source,
                       note.isEmpty() ? "-" : note));
}

void PineCAM::applySummaryEvent(const QJsonObject &obj)
{
    const QString checklist = obj.value("checklist").toString();
    const QString source = obj.value("source").toString();
    const int total = obj.value("total").toInt();
    const int n = obj.value("normal").toInt();
    const int r = obj.value("review").toInt();
    const int a = obj.value("alert").toInt();
    const int u = obj.value("unknown").toInt();
    const qint64 ts = obj.value("ts").toVariant().toLongLong();
    const QString timeStr = ts > 0
        ? QDateTime::fromMSecsSinceEpoch(ts).toString("yyyy-MM-dd HH:mm:ss")
        : tr("未提供时间");

    QString note = obj.value("summary").toString();
    if (note.isEmpty())
        note = obj.value("note").toString();

    labelLevel->setStyleSheet("color:#7dd3fc;font-weight:bold;");
    labelLevel->setText(tr("班次巡检小结 ｜ 清单 %1 ｜ 来源 %2 ｜ %3")
                            .arg(checklist.isEmpty() ? "-" : checklist,
                                 source.isEmpty() ? "-" : source,
                                 timeStr));
    labelNote->setText(note.isEmpty() ? tr("-") : note);
    labelDetail->setText(
        tr("板端累计：巡检 %1 ｜ 正常 %2 ｜ 待复核 %3 ｜ 告警 %4 ｜ 不确定 %5")
            .arg(total).arg(n).arg(r).arg(a).arg(u));
    appendLog(tr("  [小结] 清单=%1 总计=%2 正常=%3 待复核=%4 告警=%5 不确定=%6 来源=%7")
                  .arg(checklist.isEmpty() ? "-" : checklist)
                  .arg(total).arg(n).arg(r).arg(a).arg(u)
                  .arg(source.isEmpty() ? "-" : source));
}

void PineCAM::applyGenericEvent(const QJsonObject &obj)
{
    const QString level = obj.value("level").toString();
    const QString evt = obj.value("evt").toString();
    const QString objName = obj.value("obj").toString();
    const QString verdict = obj.value("verdict").toString();
    QString note = obj.value("note").toString();
    if (note.isEmpty())
        note = obj.value("summary").toString();
    if (note.isEmpty())
        note = obj.value("qa_a").toString();

    const qint64 ts = obj.value("ts").toVariant().toLongLong();
    const QString timeStr = ts > 0
        ? QDateTime::fromMSecsSinceEpoch(ts).toString("yyyy-MM-dd HH:mm:ss")
        : tr("未提供时间");

    labelLevel->setStyleSheet(QString("color:%1;font-weight:bold;").arg(levelColor(level)));
    labelLevel->setText(tr("最新事件：%1 ｜ %2 ｜ %3 ｜ %4 ｜ %5")
                            .arg(timeStr,
                                 evt.isEmpty() ? "-" : evt,
                                 objName.isEmpty() ? "-" : objName,
                                 level.isEmpty() ? "-" : level,
                                 verdict.isEmpty() ? "-" : verdict));
    labelNote->setText(tr("描述：%1").arg(note.isEmpty() ? "-" : note));
    labelDetail->setText(tr("非巡检结果事件（evt=%1），已记录到通信日志。")
                             .arg(evt.isEmpty() ? "-" : evt));
    appendLog(tr("  [事件] evt=%1 obj=%2 level=%3 verdict=%4\n  描述：%5")
                  .arg(evt.isEmpty() ? "-" : evt,
                       objName.isEmpty() ? "-" : objName,
                       level.isEmpty() ? "-" : level,
                       verdict.isEmpty() ? "-" : verdict,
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
    const QString taskId = currentTaskId();
    QJsonObject cmd;
    cmd.insert("captureNow", true);
    if (!taskId.isEmpty())
        cmd.insert("taskId", taskId);
    const QString taskName = taskNameForId(taskId);
    sendJson(cmd, tr("拍照巡检：%1").arg(taskName.isEmpty() ? taskId : taskName));
}

void PineCAM::on_pushButton_summary_clicked()
{
    QJsonObject cmd;
    cmd.insert("summary", true);
    sendJson(cmd, tr("生成班次巡检小结"));
}

void PineCAM::on_comboBox_task_currentIndexChanged(int index)
{
    Q_UNUSED(index);
    const QString taskId = currentTaskId();
    if (taskId.isEmpty())
        return;
    set.setValue("PineCAM/taskId", taskId);
    if (mqttclient != nullptr && mqttclient->state() == QMqttClient::Connected) {
        QJsonObject cmd;
        cmd.insert("setTask", taskId);
        sendJson(cmd, tr("切换巡检任务：%1").arg(taskNameForId(taskId)));
    }
}

void PineCAM::on_pushButton_clear_clicked()
{
    resetLocalView();
    appendLog(tr("[本机] 已清空本机记录显示（不影响板端历史记录）"));
}