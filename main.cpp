#include "mainwindow.h"
#include <QApplication>
#include <QDebug>

#ifdef __cplusplus
extern "C" {
#endif
#include <libavutil/avutil.h>
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libswscale/swscale.h>
#ifdef __cplusplus
}
#endif

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    a.setApplicationName("FFmpeg 播放器");
    a.setApplicationVersion("1.0");

    // 输出 FFmpeg 版本信息
    qDebug() << "FFmpeg versions:"
             << "avutil:" << avutil_version()
             << "avcodec:" << avcodec_version()
             << "avformat:" << avformat_version()
             << "swscale:" << swscale_version();

    MainWindow w;
    w.show();

    // 支持文件关联与命令行传入：ff_basic_player.exe a.mp4 b.mp4
    // 最多四个文件，依次填到四个窗格
    if (a.arguments().size() > 1) {
        w.openFiles(a.arguments().mid(1));
    }

    return a.exec();
}
