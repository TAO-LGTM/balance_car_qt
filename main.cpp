#include "mainwindow.h"

#include <QApplication>
#include <QTimer>
#include <QPixmap>
#include <QDebug>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    MainWindow w;
    w.show();

    // 临时自测：BCM_SIM=1 时自动喂仿真帧，2.5 秒后给顶层窗口截图并退出
    if (qEnvironmentVariableIsSet("BCM_SIM")) {
        QTimer *feed = new QTimer(&w);
        QObject::connect(feed, &QTimer::timeout, [&w]() {
            QMetaObject::invokeMethod(&w, "slot_timerWaveGene_timeout");
        });
        feed->start(20);
        QTimer::singleShot(2500, [&a]() {
            int i = 0;
            for (QWidget *tw : QApplication::topLevelWidgets()) {
                QString name = QString("bcm_sim_%1_%2.png").arg(i++).arg(tw->windowTitle());
                name.replace(' ', '_');
                qDebug() << "grab" << name << tw->grab().save(name);
            }
            a.quit();
        });
    }

    return a.exec();
}
