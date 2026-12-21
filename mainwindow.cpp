#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QDebug>
#include <QDateTime>
#include <QAction>
#include <QToolBar>
#include <QFileDialog>
#include <QFile>
#include <cmath>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    setWindowTitle("平衡车调试上位机");
    // 遥测口 USART2 默认 921600
    ui->comboBoxBaudRate->setCurrentText("921600");

    connect(ui->pushButtonMultiSend_1,SIGNAL(clicked(bool)),this,SLOT(slot_pushButtonMultiSend_n_clicked()));
    connect(ui->pushButtonMultiSend_2,SIGNAL(clicked(bool)),this,SLOT(slot_pushButtonMultiSend_n_clicked()));
    connect(ui->pushButtonMultiSend_3,SIGNAL(clicked(bool)),this,SLOT(slot_pushButtonMultiSend_n_clicked()));
    connect(ui->pushButtonMultiSend_4,SIGNAL(clicked(bool)),this,SLOT(slot_pushButtonMultiSend_n_clicked()));
    connect(ui->pushButtonMultiSend_5,SIGNAL(clicked(bool)),this,SLOT(slot_pushButtonMultiSend_n_clicked()));
    connect(ui->pushButtonMultiSend_6,SIGNAL(clicked(bool)),this,SLOT(slot_pushButtonMultiSend_n_clicked()));
    connect(ui->pushButtonMultiSend_7,SIGNAL(clicked(bool)),this,SLOT(slot_pushButtonMultiSend_n_clicked()));
    connect(ui->pushButtonMultiSend_8,SIGNAL(clicked(bool)),this,SLOT(slot_pushButtonMultiSend_n_clicked()));
    connect(ui->pushButtonMultiSend_9,SIGNAL(clicked(bool)),this,SLOT(slot_pushButtonMultiSend_n_clicked()));
    connect(ui->pushButtonMultiSend_10,SIGNAL(clicked(bool)),this,SLOT(slot_pushButtonMultiSend_n_clicked()));

    // 单次发送选项卡-定时发送-定时器
    timerSingleSend = new QTimer;
    timerSingleSend->setInterval(1000);// 设置默认定时时长1000ms
    connect(timerSingleSend, &QTimer::timeout, this, [=](){
        on_pushButtonSingleSend_clicked();
    });

    // 多次发送选项卡-定时发送-定时器
    timerMultiSend = new QTimer;
    timerMultiSend->setInterval(1000);// 设置默认定时时长1000ms
    connect(timerMultiSend, &QTimer::timeout, this, [=](){
        slot_timerMultiSend_timeout();
    });

    // Label数据更新-定时器
    timerUpdateLabel = new QTimer;
    timerUpdateLabel->start(1000);
    connect(timerUpdateLabel, &QTimer::timeout, this, [=](){
        slot_timerUpdateLabel_timeout();
    });

    // 模拟波形串口输出定时器
    timerWaveGene = new QTimer;
    timerWaveGene->setInterval(20);
    connect(timerWaveGene, &QTimer::timeout, this, [=](){
        slot_timerWaveGene_timeout();
    });

    // 新建串口对象
    serialPort = new QSerialPort(this);
    connect(serialPort, SIGNAL(readyRead()), this, SLOT(slot_serialPort_readyRead()));

    // 新建波形显示界面
    plot = new Plot;
    plot->show();

    // 工具栏加"固件升级"（串口 IAP：App 收到 ota 复位 → Bootloader 收固件 → 校验后跳回 App）
    QAction *actOta = ui->toolBar->addAction("固件升级");
    actOta->setToolTip("通过串口 IAP 升级 STM32 固件（选择 .bin 文件）");
    connect(actOta, &QAction::triggered, this, [this]() { startOtaUpgrade(); });

    qDebug()<<"start..."<<endl;
}

MainWindow::~MainWindow()
{
    closeCsvFile();
    delete plot;
    delete ui;
}

//配置、打开串口
void MainWindow::on_pushButtonOpenPort_clicked()
{
    QSerialPort::BaudRate baudRate;
    QSerialPort::DataBits dataBits;
    QSerialPort::StopBits stopBits;
    QSerialPort::Parity   checkBits;

    // 获取串口波特率
    baudRate = (QSerialPort::BaudRate)ui->comboBoxBaudRate->currentText().toUInt();
    // 获取串口数据位
    dataBits = (QSerialPort::DataBits)ui->comboBoxDataBits->currentText().toUInt();
    // 获取串口停止位
    if(ui->comboBoxStopBits->currentText() == "1"){
        stopBits = QSerialPort::OneStop;
    }else if(ui->comboBoxStopBits->currentText() == "1.5"){
        stopBits = QSerialPort::OneAndHalfStop;
    }else if(ui->comboBoxStopBits->currentText() == "2"){
        stopBits = QSerialPort::TwoStop;
    }else{
        stopBits = QSerialPort::OneStop;
    }
    // 获取串口奇偶校验位
    if(ui->comboBoxParity->currentText() == "无"){
        checkBits = QSerialPort::NoParity;
    }else if(ui->comboBoxParity->currentText() == "奇校验"){
        checkBits = QSerialPort::OddParity;
    }else if(ui->comboBoxParity->currentText() == "偶校验"){
        checkBits = QSerialPort::EvenParity;
    }else{
        checkBits = QSerialPort::NoParity;
    }
    // 初始化串口属性，设置 端口号、波特率、数据位、停止位、奇偶校验位数
    serialPort->setBaudRate(baudRate);
    serialPort->setDataBits(dataBits);
    serialPort->setStopBits(stopBits);
    serialPort->setParity(checkBits);
    // 匹配带有串口设备信息的文本
    QString serialPortName = ui->comboBoxSerialPort->currentText();
    serialPortName = serialPortName.section(':', 0, 0);//spTxt.mid(0, spTxt.indexOf(":"));
    serialPort->setPortName(serialPortName);

    // 根据初始化好的串口属性，打开串口
    // 如果打开成功，反转打开按钮显示和功能。打开失败，无变化，并且弹出错误对话框。
    if(ui->pushButtonOpenPort->text() == "打开串口"){
        if(serialPort->open(QIODevice::ReadWrite) == true){
            ui->pushButtonOpenPort->setText("关闭串口");
            // 让端口号下拉框不可选，避免误操作（选择功能不可用，控件背景为灰色）
            ui->comboBoxSerialPort->setEnabled(false);
            ui->comboBoxBaudRate->setEnabled(false);
            ui->comboBoxStopBits->setEnabled(false);
            ui->comboBoxDataBits->setEnabled(false);
            ui->comboBoxParity->setEnabled(false);

            if(ui->actionSaveCsv->isChecked()){
                //以当前日期时间戳创建CSV文件
                openCsvFile();
            }
            //串口使用过程中锁定保存按钮不可用
            ui->actionSaveCsv->setEnabled(false);
        }else{
            QMessageBox::critical(this, "错误提示", "串口打开失败！！！\r\n\r\n该串口可能被占用，请选择正确的串口\r\n或者波特率过高，超出硬件支持范围");
        }
    }else{
        serialPort->close();
        ui->pushButtonOpenPort->setText("打开串口");
        // 端口号下拉框恢复可选
        ui->comboBoxSerialPort->setEnabled(true);
        ui->comboBoxBaudRate->setEnabled(true);
        ui->comboBoxStopBits->setEnabled(true);
        ui->comboBoxDataBits->setEnabled(true);
        ui->comboBoxParity->setEnabled(true);
        //关闭文件
        closeCsvFile();
        ui->actionSaveCsv->setEnabled(true);
    }
}

//清除接收窗口
void MainWindow::on_pushButtonClearRec_clicked()
{
    //(1)清空plainTextEditRec内容
    ui->plainTextEditRec->clear();
    //(2)清空字节计数
    curSendNum = 0;
    curRecvNum = 0;
    lastSendNum = 0;
    lastRecvNum = 0;
    curRecvFrameNum = 0;
    lastRecvFrameNum = 0;
    recvFrameCrcErrNum = 0;
    recvFrameMissNum = 0;
}

//清除发送窗口
void MainWindow::on_pushButtonClearSend_clicked()
{
    //(1)清空plainTextEditSend内容
    ui->plainTextEditSend->clear();
    //(2)清空发送字节计数
    curSendNum = 0;
    lastSendNum = 0;
}

//定时器槽函数timeout，1s 数据更新
void MainWindow::slot_timerUpdateLabel_timeout(void)
{
    //当前总计数-上次总结存暂存
    sendRate = curSendNum - lastSendNum;
    recvRate = curRecvNum - lastRecvNum;
    recvFrameRate = curRecvFrameNum - lastRecvFrameNum;
    //设置label
    ui->labelSendRate->setText(tr("Byte/s: %1").arg(sendRate));
    ui->labelRecvRate->setText(tr("Byte/s: %1").arg(recvRate));
    ui->labelRecvFrameRate->setText(tr("FPS: %1").arg(recvFrameRate));
    //暂存当前总计数
    lastSendNum = curSendNum;
    lastRecvNum = curRecvNum;
    lastRecvFrameNum = curRecvFrameNum;
    //更新label
    ui->labelSendNum->setText(tr("S: %1").arg(curSendNum));
    ui->labelRecvNum->setText(tr("R: %1").arg(curRecvNum));
    ui->labelRecvFrameNum->setText(tr("FNum: %1").arg(curRecvFrameNum));

    ui->labelRecvFrameErrNum->setText(tr("FErr: %1").arg(recvFrameCrcErrNum));
    ui->labelRecvFrameMissNum->setText(tr("FMiss: %1").arg(recvFrameMissNum));
}

//16进制发送选框，切换发送框内容为编码字符或16进制字节
void MainWindow::on_checkBoxHexSend_stateChanged(int arg1)
{
    changeEncodeStrAndHex(ui->plainTextEditSend, arg1);
}

//16进制接收选框，切换接收框内容为编码字符或16进制字节
void MainWindow::on_checkBoxHexRec_stateChanged(int arg1)
{
    changeEncodeStrAndHex(ui->plainTextEditRec, arg1);
}

//切换内容为编码字符或16进制字节
void MainWindow::changeEncodeStrAndHex(QPlainTextEdit *plainTextEdit, int arg1)
{
    QString strRecvData = plainTextEdit->toPlainText();
    QByteArray ba;
    QString str;

    // 获取多选框状态，未选为0，选中为2
    if(arg1 == Qt::Unchecked){
        // 多选框未勾选，接收区先前接收的16进制数据转换为asc2字符串格式
        //ba = QByteArray::fromHex(strRecvData1.toUtf8());               //Unicode(UTF8)编码，
        //str = QString(ba);//QString::fromUtf8(ba);                     //这里bytearray转为string时也可直接赋值，或者QString构造，因为QString存储的UTF-16编码
        ba = QByteArray::fromHex(strRecvData.toLocal8Bit());             //ANSI(GB2132)编码
        str =QString::fromLocal8Bit(ba);                                 //这里bytearray转为string一定要指定编码
    }
    else{
        // 多选框勾选，接收区先前接收asc2字符串转换为16进制显示
        //QByteArray ba = strRecvData1.toUtf8().toHex(' ').toUpper();    // Unicode(UTF8)编码(中国：E4 B8 AD E5 9B BD)
        ba = strRecvData.toLocal8Bit().toHex(' ').toUpper();             // ANSI(GB2132)编码(中国:D6 D0 B9 FA)
        str = QString(ba).append(' ');                                   //这里由16进制的bytearray转为string所有编码统一，所以可以直接构造，并没有歧义
    }

    // 文本控件清屏，显示新文本
    plainTextEdit->clear();
    plainTextEdit->insertPlainText(str);
    // 移动光标到文本结尾
    plainTextEdit->moveCursor(QTextCursor::End);
}

//tab1 单次发送按钮槽函数
void MainWindow::on_pushButtonSingleSend_clicked()
{
    QString strSendData = ui->plainTextEditSend->toPlainText();
    QByteArray ba;

    if(ui->checkBoxHexSend->checkState() == Qt::Unchecked){
        // 字符串形式发送
        //ba = strSendData.toUtf8();                            // Unicode编码输出
        ba = strSendData.toLocal8Bit();                         // GB2312编码输出,用以兼容大多数单片机
    }else{
        // 16进制发送
        //ba = QByteArray::fromHex(strSendData.toUtf8());       // Unicode编码输出
        ba = QByteArray::fromHex(strSendData.toLocal8Bit());    // GB2312编码输出
    }

    // 如发送成功，会返回发送的字节长度。失败，返回-1。
    int ret = serialPort->write(ba);

    if(ret > 0)
        curSendNum += ret;
}

//tab1 定时发送选框槽函数(开启单发定时器)
void MainWindow::on_checkBoxSingleSend_stateChanged(int arg1)
{
    int TimerInterval = ui->lineEditSingleSend->text().toInt();

    if(arg1 == Qt::Unchecked){
        timerSingleSend->stop();
        ui->lineEditSingleSend->setEnabled(true);
    }else{
        // 对输入的值做限幅，小于20ms会弹出对话框提示
        if(TimerInterval >= 20){
            timerSingleSend->start(TimerInterval);    // 设置定时时长
            ui->lineEditSingleSend->setEnabled(false);
        }else{
            ui->checkBoxSingleSend->setCheckState(Qt::Unchecked);
            QMessageBox::critical(this, "错误提示", "定时发送的最小间隔为 20ms\r\n请确保输入的值 >=20");
        }
    }
}

//tab2 数字标号单次发送按钮槽函数
void MainWindow::slot_pushButtonMultiSend_n_clicked()
{
    //获取信号发送者
    QPushButton *pushButton = qobject_cast<QPushButton *>(sender());
    QString strSendData;
    QByteArray ba;

    if(pushButton == ui->pushButtonMultiSend_1)
        strSendData = ui->lineEditMultiSend_1->text();
    if(pushButton == ui->pushButtonMultiSend_2)
        strSendData = ui->lineEditMultiSend_2->text();
    if(pushButton == ui->pushButtonMultiSend_3)
        strSendData = ui->lineEditMultiSend_3->text();
    if(pushButton == ui->pushButtonMultiSend_4)
        strSendData = ui->lineEditMultiSend_4->text();
    if(pushButton == ui->pushButtonMultiSend_5)
        strSendData = ui->lineEditMultiSend_5->text();
    if(pushButton == ui->pushButtonMultiSend_6)
        strSendData = ui->lineEditMultiSend_6->text();
    if(pushButton == ui->pushButtonMultiSend_7)
        strSendData = ui->lineEditMultiSend_7->text();
    if(pushButton == ui->pushButtonMultiSend_8)
        strSendData = ui->lineEditMultiSend_8->text();
    if(pushButton == ui->pushButtonMultiSend_9)
        strSendData = ui->lineEditMultiSend_9->text();
    if(pushButton == ui->pushButtonMultiSend_10)
        strSendData = ui->lineEditMultiSend_10->text();

    // 只16进制发送
    ba = QByteArray::fromHex(strSendData.toLocal8Bit());    // GB2312编码输出

    // 如发送成功，会返回发送的字节长度。失败，返回-1。
    int ret = serialPort->write(ba);

    if(ret > 0)
        curSendNum += ret;
}

//tab2 定时发送选框槽函数(开启多发定时器)
void MainWindow::on_checkBoxMultiSend_stateChanged(int arg1)
{
    int TimerInterval = ui->lineEditMultiSend->text().toInt();

    if(arg1 == Qt::Unchecked){
        timerMultiSend->stop();
        ui->lineEditMultiSend->setEnabled(true);
    }else{
        // 对输入的值做限幅，小于20ms会弹出对话框提示
        if(TimerInterval >= 20){
            timerMultiSend->start(TimerInterval);    // 设置定时时长
            ui->lineEditMultiSend->setEnabled(false);
        }else{
            ui->checkBoxSingleSend->setCheckState(Qt::Unchecked);
            QMessageBox::critical(this, "错误提示", "定时发送的最小间隔为 20ms\r\n请确保输入的值 >=20");
        }
    }
}

//tab2 轮训多发定时器
void MainWindow::slot_timerMultiSend_timeout()
{
    QString strSendData;
    QByteArray ba;

    if(ui->checkBoxMultiSend_1->checkState()==Qt::Checked)
        strSendData += ui->lineEditMultiSend_1->text();
    if(ui->checkBoxMultiSend_2->checkState()==Qt::Checked)
        strSendData += ui->lineEditMultiSend_2->text();
    if(ui->checkBoxMultiSend_3->checkState()==Qt::Checked)
        strSendData += ui->lineEditMultiSend_3->text();
    if(ui->checkBoxMultiSend_4->checkState()==Qt::Checked)
        strSendData += ui->lineEditMultiSend_4->text();
    if(ui->checkBoxMultiSend_5->checkState()==Qt::Checked)
        strSendData += ui->lineEditMultiSend_5->text();
    if(ui->checkBoxMultiSend_6->checkState()==Qt::Checked)
        strSendData += ui->lineEditMultiSend_6->text();
    if(ui->checkBoxMultiSend_7->checkState()==Qt::Checked)
        strSendData += ui->lineEditMultiSend_7->text();
    if(ui->checkBoxMultiSend_8->checkState()==Qt::Checked)
        strSendData += ui->lineEditMultiSend_8->text();
    if(ui->checkBoxMultiSend_9->checkState()==Qt::Checked)
        strSendData += ui->lineEditMultiSend_9->text();
    if(ui->checkBoxMultiSend_10->checkState()==Qt::Checked)
        strSendData += ui->lineEditMultiSend_10->text();

    // 只16进制发送
    ba = QByteArray::fromHex(strSendData.toLocal8Bit());    // GB2312编码输出

    // 如发送成功，会返回发送的字节长度。失败，返回-1。
    int ret = serialPort->write(ba);

    if(ret > 0)
        curSendNum += ret;
}

//串口数据接收
void MainWindow::slot_serialPort_readyRead(void)
{
    QByteArray baRecvData = serialPort->readAll();
    QString str;
    QByteArray ba;

    //按 '\n' 切行解析 6 列 CSV
    processRecvData(baRecvData);

    //已接收字节统计
    int baRecvDataSize = baRecvData.size();
    curRecvNum += baRecvDataSize;

    //是否显示接收内容
    if(ui->checkBoxStopShow->checkState() == Qt::Unchecked)
    {
        //以字符或16进制显示
        if(ui->checkBoxHexRec->checkState() == Qt::Unchecked){
            // 字符编码显示
            //str = QString::fromUtf8(baRecvData);      // Unicode编码
            str = QString::fromLocal8Bit(baRecvData);   // GB2312编码输入
        }else{
            // 16进制显示，用空格分隔，转换为大写
            ba = baRecvData.toHex(' ').toUpper();
            str = QString(ba).append(' ');
        }
        // 在当前位置插入文本，不会发生换行。(如果使用appendPlainText，则会自动换行)
        ui->plainTextEditRec->insertPlainText(str);
        // 移动光标到文本结尾.使得文本超出当前界面显示范围时，滚动轴自动向下滚动，以显示最新文本
        ui->plainTextEditRec->moveCursor(QTextCursor::End);

        // 判断多长的数据没有换行符，如果超过2000，会人为向数据接收区添加换行，来保证CPU占用率不会过高，不会导致卡顿
        // 但由于是先插入换行，后插入接收到的数据，所以每一箩数据并不是2000
        static int cnt=0;
        if(baRecvData.contains('\n')){
            cnt=0;
        }
        else{
            cnt += baRecvDataSize;
            if(cnt > 2000){
                ui->plainTextEditRec->appendPlainText(""); //添加一个回车换行
                cnt=0;
            }
        }
    }
}

//对接收数据流按 '\n' 切行：一次 readyRead 可能只有半行，也可能粘着好几行
void MainWindow::processRecvData(const QByteArray &data)
{
    lineBuf.append(data);

    int pos;
    while ((pos = lineBuf.indexOf('\n')) >= 0) {
        QByteArray line = lineBuf.left(pos);
        lineBuf.remove(0, pos + 1);
        if (line.endsWith('\r'))
            line.chop(1);
        line = line.trimmed();
        if (line.isEmpty())
            continue;

        if (handleLine(line)) {
            curRecvFrameNum++;          //有效帧数量计数
        } else {
            recvFrameCrcErrNum++;       //格式不对的行（丢字节/乱码/串口噪点）
        }
    }

    // 长时间没有换行符的垃圾数据不能无限攒着
    if (lineBuf.size() > LINE_BUF_MAX)
        lineBuf.clear();
}

//解析一行 "theta,theta_ref,theta_dot,omega_l,omega_r,omega_ref"
//6 列全部能转成 double 才算有效帧：喂波形、存 CSV
bool MainWindow::handleLine(const QByteArray &line)
{
    // 升级流程中（或等 Bootloader 时）串口上来的是 Bootloader 的文本行，交给 OTA 状态机
    if (m_otaState != OTA_IDLE) {
        handleOtaLine(QString::fromLatin1(line));
        return true;
    }

    if(showFramData){
        ui->plainTextEditFrameData->appendPlainText(QString::fromLatin1(line));
    }

    QList<QByteArray> cols = line.split(',');
    if (cols.size() != CSV_CHANNELS)
        return false;

    QVector<double> values;
    values.reserve(CSV_CHANNELS);
    for (int i = 0; i < CSV_CHANNELS; i++) {
        bool ok = false;
        double v = cols[i].trimmed().toDouble(&ok);
        if (!ok || !qIsFinite(v))
            return false;
        values.append(v);
    }

    if(showPlotData){
        ui->plainTextEditPlotData->appendPlainText(QString::fromLatin1(line));
    }

    plot->onNewDataArrived(values);
    saveCsvFile(line);
    return true;
}
//-----------------------

void MainWindow::on_checkBoxFrameData_stateChanged(int arg1)
{
    Q_UNUSED(arg1);
    showFramData = ui->checkBoxFrameData->isChecked();
}

void MainWindow::on_checkBoxPlotData_stateChanged(int arg1)
{
    Q_UNUSED(arg1);
    showPlotData = ui->checkBoxPlotData->isChecked();
}

void MainWindow::on_pushButtonClearFramePlotData_clicked()
{
    curRecvFrameNum = 0;
    lastRecvFrameNum=0;
    recvFrameCrcErrNum = 0;
    recvFrameMissNum = 0;
    ui->plainTextEditFrameData->clear();
    ui->plainTextEditPlotData->clear();
}

// 显示绘图窗口
void MainWindow::on_actionPlotShow_triggered()
{
    plot->show();
}

void MainWindow::slot_timerWaveGene_timeout()
{
    // 无硬件自测：造一帧 6 列 CSV，走和串口接收完全相同的解析流水线
    // （不依赖串口和回环线；发的是假数据，用来调 UI 和验证分包逻辑）
    static double t = 0.0;
    t += 0.02;

    double theta     = 2.5 * std::sin(t * 2.0);
    double theta_ref = 2.0 * std::sin(t * 0.5);
    double theta_dot = 5.0 * std::cos(t * 2.0);
    double omega_l   = 12.0 * std::sin(t);
    double omega_r   = 12.0 * std::sin(t) + 1.0;
    double omega_ref = 12.0 * std::sin(t * 0.8);

    QByteArray ba = QString::asprintf("%.2f,%.2f,%.3f,%.3f,%.3f,%.3f\n",
                                      theta, theta_ref, theta_dot,
                                      omega_l, omega_r, omega_ref).toLatin1();
    curRecvNum += ba.size();
    processRecvData(ba);
}


void MainWindow::on_checkBoxWaveGeneStart_stateChanged(int arg1)
{
    int TimerInterval = ui->lineEditWaveGeneInterval->text().toInt();

    if(arg1 == Qt::Checked){
        ui->lineEditWaveGeneInterval->setEnabled(false);
        timerWaveGene->start(TimerInterval);
    }

    else if(arg1 == Qt::Unchecked){
        timerWaveGene->stop();
        ui->lineEditWaveGeneInterval->setEnabled(true);
    }
}

//打开文件
void MainWindow::openCsvFile(void)
{
    m_csvFile = new QFile(QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss") + "_balance_car.csv");
    if(!m_csvFile)
      return;
    if (!m_csvFile->open(QIODevice::ReadWrite | QIODevice::Text))
      return;
    m_csvFileTextStream = new QTextStream(m_csvFile);
    *m_csvFileTextStream << "t_s,theta_deg,theta_ref_deg,theta_dot_rad_s,omega_l_rad_s,omega_r_rad_s,omega_ref_rad_s\n";
}

//关闭文件
void MainWindow::closeCsvFile(void)
{
    if(!m_csvFile)
        return;

    m_csvFile->close();

    if(m_csvFile)
        delete m_csvFile;
    if(m_csvFileTextStream)
        delete m_csvFileTextStream;
    m_csvFile = nullptr;
    m_csvFileTextStream = nullptr;
}

//保存一帧有效数据至 CSV：第一列按 20ms/帧 推算时间
void MainWindow::saveCsvFile(const QByteArray &line)
{
    if(!m_csvFile)
        return;
    if(ui->actionSaveCsv->isChecked())
    {
        *m_csvFileTextStream << QString::number(curRecvFrameNum * 0.02, 'f', 3)
                             << "," << QString::fromLatin1(line) << "\n";
    }
}

//======================= 串口 IAP 固件升级 =======================
//
// 协议（与 balance_car/bootloader/bootloader_main.c 对应，USART2 921600）：
//   上位机 --"ota\n"------------------------> App：写升级标志 + NVIC_SystemReset 进 Bootloader
//   Bootloader 循环发 "BOOT_READY\n"
//   上位机 --"OTA_START <size> <crc32>\n"----> Bootloader：擦除 App 区 → 回 "OTA_READY\n"
//   上位机发送固件原始字节（.bin）
//   Bootloader 半字编程写 Flash 并算 CRC32：成功回 "OTA_OK\n" 跳 App；失败回 "OTA_ERR xxx\n"

quint32 MainWindow::otaCrc32(const QByteArray &data)
{
    quint32 crc = 0xFFFFFFFFu;
    for (int i = 0; i < data.size(); ++i) {
        crc ^= (quint8)data.at(i);
        for (int k = 0; k < 8; ++k)
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return crc ^ 0xFFFFFFFFu;
}

void MainWindow::startOtaUpgrade()
{
    if (!serialPort->isOpen()) {
        QMessageBox::warning(this, "固件升级", "请先打开串口（921600）再升级");
        return;
    }
    if (m_otaState != OTA_IDLE) {
        QMessageBox::information(this, "固件升级", "升级正在进行中");
        return;
    }
    QString path = QFileDialog::getOpenFileName(this, "选择固件 .bin", "",
                                                "固件文件 (*.bin);;所有文件 (*)");
    if (path.isEmpty()) return;

    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        QMessageBox::critical(this, "固件升级", "无法打开文件：" + path);
        return;
    }
    m_otaData = f.readAll();
    f.close();

    if (m_otaData.size() < 8 || m_otaData.size() > 0xC000) {
        QMessageBox::warning(this, "固件升级",
            QString("固件大小非法：%1 字节\nApp 分区 48KB，.bin 应为 1~49152 字节").arg(m_otaData.size()));
        m_otaData.clear();
        return;
    }

    if (!m_otaTimer) {
        m_otaTimer = new QTimer(this);
        m_otaTimer->setSingleShot(true);
        connect(m_otaTimer, &QTimer::timeout, this, [this]() {
            if (m_otaState != OTA_IDLE)
                otaFinish(false, "等待 Bootloader 响应超时");
        });
    }

    m_otaState = OTA_WAIT_BOOT;
    m_otaTimer->start(8000);
    const quint32 crc = otaCrc32(m_otaData);
    ui->plainTextEditRec->appendPlainText(
        QString("[OTA] 请求进入 Bootloader：固件 %1 字节，CRC32=%2 (0x%3)")
            .arg(m_otaData.size()).arg(crc).arg(crc, 8, 16, QChar('0')));
    serialPort->write("ota\n");   // App 的 USART2 收到后置标志并复位
}

void MainWindow::handleOtaLine(const QString &line)
{
    const QString t = line.trimmed();
    if (t.isEmpty()) return;
    ui->plainTextEditRec->appendPlainText("[OTA] " + t);

    if (t == "BOOT_READY") {
        if (m_otaState == OTA_WAIT_BOOT) {
            QByteArray cmd = QString("OTA_START %1 %2\n")
                    .arg((quint32)m_otaData.size())
                    .arg(otaCrc32(m_otaData)).toLatin1();
            serialPort->write(cmd);
            m_otaState = OTA_WAIT_READY;
            m_otaTimer->start(8000);
        }
    } else if (t == "OTA_READY") {
        if (m_otaState == OTA_WAIT_READY) {
            m_otaState = OTA_WAIT_DONE;
            m_otaTimer->start(20000);
            serialPort->write(m_otaData);   // QSerialPort 内部缓冲，一次写完
            ui->plainTextEditRec->appendPlainText(
                QString("[OTA] 正在发送固件 %1 字节...").arg(m_otaData.size()));
        }
    } else if (t == "OTA_OK") {
        if (m_otaState == OTA_WAIT_DONE)
            otaFinish(true, "升级成功：CRC32 校验通过，正在启动新固件");
    } else if (t.startsWith("OTA_ERR")) {
        if (m_otaState != OTA_IDLE)
            otaFinish(false, "升级失败：" + t);
    }
}

void MainWindow::otaFinish(bool ok, const QString &msg)
{
    if (m_otaTimer) m_otaTimer->stop();
    m_otaState = OTA_IDLE;
    m_otaData.clear();
    ui->plainTextEditRec->appendPlainText("[OTA] " + msg);
    if (ok) QMessageBox::information(this, "固件升级", msg);
    else    QMessageBox::warning(this, "固件升级", msg);
}
