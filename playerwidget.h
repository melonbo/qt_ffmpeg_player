#ifndef PLAYERWIDGET_H
#define PLAYERWIDGET_H

#include <QWidget>
#include <QTimer>
#include <QImage>
#include <QPixmap>
#include <QLabel>
#include <QSlider>
#include <QPushButton>
#include <QElapsedTimer>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMouseEvent>
#include <QAudio>
#include <QAudioOutput>
#include <QAudioFormat>
#include <QAudioDeviceInfo>
#include <QIODevice>
#include <QByteArray>
#include <QList>
#include <QStringList>
#include <vector>
#include "decoderthread.h"

#ifdef __cplusplus
extern "C" {
#endif
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libswscale/swscale.h>
#include <libswresample/swresample.h>
#include <libavutil/imgutils.h>
#ifdef __cplusplus
}
#endif

class PlayerWidget : public QWidget
{
    Q_OBJECT

public:
    explicit PlayerWidget(QWidget *parent = nullptr);
    ~PlayerWidget();

    void setPlayerId(int id);
    int getPlayerId() const;

    void setActive(bool active);
    bool isActive() const;

    void openFile(const QString &filename);
    void stopPlayback();
    void togglePause();
    // 回到 0 点并播放：空闲/已停止态重新打开文件，播放/暂停态 seek 到 0 并恢复
    void restartFromBeginning();
    void setPaused(bool paused);
    bool isPaused() const;
    bool isPlaying() const;

    void seekToPosition(int position);
    void seekForward(int seconds = 10);
    void seekBackward(int seconds = 10);
    void playNextFile();
    void playPreviousFile();

    void setVolume(int volume);
    int volume() const;
    void setMuted(bool muted);
    bool isMuted() const;

    bool hasFileOpened() const;
    double getDuration() const;
    double getCurrentTime() const;

    QString getCurrentFile() const { return currentFile; }
    QString getCurrentDir() const { return currentDirPath; }

    static QStringList playlistFiles();
    static QString formatTime(double seconds);

signals:
    void playerActivated(PlayerWidget *player);
    void fileOpened(PlayerWidget *player, const QString &filePath);
    void stateChanged(PlayerWidget *player);
    void playlistChanged();

protected:
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;

private slots:
    void onProgressSliderMoved(int position);
    void onProgressSliderReleased();
    void onMuteToggled(bool checked);
    void updateFrame();
    void pumpAudio();
    void onVideoFrameReady();
    void onAudioFrameReady();
    void onDecodingFinished(quint64 session);
    void onDecodingError(const QString &error, quint64 session);
    void onSeekCompleted(double position);

private:
    enum PlayState { StateIdle, StatePlaying, StatePaused };

    int playerId;
    bool isActivePlayer;

    QLabel *videoLabel;
    QLabel *timeLabel;
    QSlider *progressSlider;
    QPushButton *muteButton;    // 小喇叭图标，🔊 有声 / 🔇 静音

    DecoderThread *decoderThread;

    // FFmpeg 视频侧资源
    AVFormatContext *formatContext;
    AVFrame *frameRGB;
    uint8_t *rgbBuffer;
    int rgbBufferSize;
    int rgbWidth;
    int rgbHeight;
    struct SwsContext *swsContext;
    int videoStreamIndex;
    int audioStreamIndex;

    PlayState playState;
    quint64 playSession;
    bool decoderFinished;
    QTimer *videoTimer;
    QTimer *audioTimer;
    QString currentFile;
    QString currentDirPath;
    double duration;
    bool sliderDragging;
    bool seeking;
    bool pendingPausedRefresh;

    // 同步时钟：有音频时以音频时钟为主，无音频时用墙钟推算视频参考时钟
    QElapsedTimer wallClock;
    double clockAnchorPts;
    qint64 clockAnchorMs;
    bool clockValid;
    qint64 pauseStartMs;

    // 音频输出（重采样后固定为 S16 交织 PCM）
    QAudioOutput *audioOutput;
    QIODevice *audioDevice;
    QByteArray audioBuffer;
    double audioBufferPts;
    double audioClockBasePts;
    qint64 audioClockBaseUSecs;
    int audioBytesPerSecond;
    int audioSampleRate;
    int audioChannels;
    AVSampleFormat audioSampleFormat;
    int volumeLevel;
    bool muted;

    bool initializeFFmpeg();
    void cleanupFFmpeg();
    bool allocRgbBuffer(int width, int height);
    void displayFrame(VideoFrame *videoFrame);
    void showVideoFrame(VideoFrame *videoFrame);
    void scheduleNextFrame();
    void updateActiveStyle();
    bool initAudioOutput();
    void closeAudioOutput();
    void applyVolume(QByteArray &pcm) const;
    void updateMuteButton();
    void resetClocks();
    void anchorVideoClock(double pts);
    double videoRefClock() const;
    double audioClock() const;
    double masterClock() const;
    void refreshTimeLabel(double current);
    void refreshPlaylistForFile(const QString &filePath);
    QString getNextFile() const;
    QString getPreviousFile() const;
    QAudioFormat pickSupportedAudioFormat(int srcRate, int srcChannels) const;

    static QList<QString> videoFiles;
    static std::vector<PlayerWidget*> allInstances;
};

#endif // PLAYERWIDGET_H
