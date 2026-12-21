#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QMessageBox>
#include <QString>
#include <QTimer>
#include <QPainter>
#include <QPlainTextEdit>
#include "plot.h"


QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

#define CSV_CHANNELS      6        //遥测帧通道数（与固件 TelemetryTask 一致）
#define LINE_BUF_MAX      4096     //串口行缓冲上限，防止乱码导致内存无限增长

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void on_pushButtonOpenPort_clicked();           //打开串口
    void on_pushButtonClearRec_clicked();           //清除接收
    void on_pushButtonClearSend_clicked();          //清除发送
    void slot_timerUpdateLabel_timeout();           //统计数据更新定时器槽函数

    void on_checkBoxHexRec_stateChanged(int arg1);      //16进制接收
    void on_checkBoxHexSend_stateChanged(int arg1);     //16进制发送

    void on_pushButtonSingleSend_clicked();                 //tab1 单次发送按钮槽函数
    void on_checkBoxSingleSend_stateChanged(int arg1);      //tab1 定时发送选框槽函数(开启单发定时器)
    void slot_pushButtonMultiSend_n_clicked();              //tab2 数字标号单次发送按钮槽函数
    void on_checkBoxMultiSend_stateChanged(int arg1);       //tab2 定时发送选框槽函数(开启多发定时器)
    void slot_timerMultiSend_timeout();                     //tab2 多发定时器槽函数

    void slot_serialPort_readyRead();                       //串口接收槽函数
    void on_checkBoxFrameData_stateChanged(int arg1);       //tab3 显示Frame数据
    void on_checkBoxPlotData_stateChanged(int arg1);        //tab3 显示Plot数据
    void on_pushButtonClearFramePlotData_clicked();         //清除Frame和Plot窗口内容

    void slot_timerWaveGene_timeout();                      //tab4 仿真波形定时器
    void on_checkBoxWaveGeneStart_stateChanged(int arg1);   //tab4 仿真波形开始

    void on_actionPlotShow_triggered();     //显示Plot窗口

private:
    void changeEncodeStrAndHex(QPlainTextEdit *plainTextEdit,int arg1); //切换字符编码与16进制
    void processRecvData(const QByteArray &data);                       //按 '\n' 切行并分发
    bool handleLine(const QByteArray &line);                            //解析一行 6 列 CSV，成功返回 true

    // ---- 串口 IAP 固件升级（与 Bootloader 的文本协议）----
    enum OtaState { OTA_IDLE = 0, OTA_WAIT_BOOT, OTA_WAIT_READY, OTA_WAIT_DONE };
    void startOtaUpgrade();                          //工具栏"固件升级"：选 .bin 并发起升级
    void handleOtaLine(const QString &line);         //解析 Bootloader 文本行（BOOT_READY/OTA_OK...）
    void otaFinish(bool ok, const QString &msg);
    static quint32 otaCrc32(const QByteArray &data); //CRC32，与 Bootloader 端一致

private:
    Ui::MainWindow *ui;

    // 固件升级状态机
    OtaState m_otaState = OTA_IDLE;
    QByteArray m_otaData;
    QTimer *m_otaTimer = nullptr;

    //-----------------------
    QSerialPort *serialPort;
    //发送接收数量，速率计算
    long curSendNum=0;
    long curRecvNum=0;
    long lastSendNum=0;
    long lastRecvNum=0;
    long sendRate=0;
    long recvRate=0;
    //接收帧数量、速率、CRC错误
    long curRecvFrameNum=0;
    long lastRecvFrameNum=0;
    long recvFrameRate=0;
    long recvFrameCrcErrNum=0;
    long recvFrameMissNum=0;

    //-----------------------
    // 定时发送-定时器
    QTimer *timerSingleSend;    //定时调用on_pushButtonSingleSend_clicked()
    QTimer *timerMultiSend;     //定时轮训发送选中的数据
    // Label数据更新-定时器
    QTimer *timerUpdateLabel;
    // 仿真波形生成-定时器
    QTimer *timerWaveGene;

    //-----------------------
    QByteArray lineBuf;         //接收数据流暂存（半包/粘包在这里拼行）

    bool showFramData=false;    //是否显示帧数据
    bool showPlotData=false;    //是否显示有效数据

    //-----------------------
    // 波形绘图窗口
    Plot *plot = NULL;// 必须初始化为空，否则后面NEW判断的时候会异常结束

    //-----------------------
    //CSV file to save data
    QFile *m_csvFile = nullptr;
    QTextStream *m_csvFileTextStream = nullptr;
    void openCsvFile(void);
    void closeCsvFile(void);
    void saveCsvFile(const QByteArray &line);
};
#endif // MAINWINDOW_H
