#ifndef DECODERTHREAD_H
#define DECODERTHREAD_H

#include <QThread>
#include <QMutex>
#include <QWaitCondition>
#include <QQueue>
#include <QByteArray>

#ifdef __cplusplus
extern "C" {
#endif
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libswscale/swscale.h>
#include <libswresample/swresample.h>
#include <libavutil/imgutils.h>
#include <libavutil/mem.h>
#include <libavutil/version.h>
#include <libavutil/channel_layout.h>
#ifdef __cplusplus
}
#endif

// ---------------------------------------------------------------------------
// FFmpeg 版本兼容
// 5.1 (libavutil 57.28) 起声道布局改用 AVChannelLayout，
// 8.0 (libavutil 60) 起彻底移除 channels / channel_layout / swr_alloc_set_opts。
// ---------------------------------------------------------------------------
#define FF_HAS_CH_LAYOUT   (LIBAVUTIL_VERSION_INT >= AV_VERSION_INT(57, 28, 0))
#define FF_HAS_OLD_CHANNEL (LIBAVUTIL_VERSION_INT <  AV_VERSION_INT(60, 0, 0))

inline int ffCodecChannels(const AVCodecContext *ctx)
{
#if FF_HAS_CH_LAYOUT
    return ctx ? ctx->ch_layout.nb_channels : 0;
#elif FF_HAS_OLD_CHANNEL
    return ctx ? ctx->channels : 0;
#else
    return 0;
#endif
}

inline int ffParChannels(const AVCodecParameters *par)
{
#if FF_HAS_CH_LAYOUT
    return par ? par->ch_layout.nb_channels : 0;
#elif FF_HAS_OLD_CHANNEL
    return par ? par->channels : 0;
#else
    return 0;
#endif
}

struct VideoFrame {
    AVFrame *frame;
    double pts;  // 显示时间戳(秒)，无法确定时为负值
};

// 音频统一经 swresample 转为 S16 交织 PCM 后再入队，播放端无需再做格式转换
struct AudioFrame {
    QByteArray data;  // S16 交织 PCM
    double pts;       // 该帧首个样本的时间戳(秒)
    int nbSamples;    // 每声道采样数
};

class DecoderThread : public QThread
{
    Q_OBJECT

public:
    explicit DecoderThread(QObject *parent = nullptr);
    ~DecoderThread();

    void setFormatContext(AVFormatContext *formatContext);
    void setVideoStreamIndex(int index);
    void setAudioStreamIndex(int index);
    // 指定重采样输出格式，必须在 startDecoding() 之前调用
    void setAudioOutputFormat(int sampleRate, int channels);

    void startDecoding();
    void pauseDecoding();
    void setPaused(bool paused);
    void stopDecoding();
    void seekToPosition(double position);

    // 帧队列
    VideoFrame *peekNextVideoFrame();
    VideoFrame *getNextVideoFrame();
    AudioFrame *getNextAudioFrame();

    bool hasVideoFrames();
    bool hasAudioFrames();
    int videoQueueSize();
    int audioQueueSize();

    bool isPaused() const;
    quint64 currentSession() const;

    double getDuration() const;
    double getCurrentTime() const;
    double getVideoFrameRate() const;

    int getAudioSampleRate() const;
    int getAudioChannels() const;
    AVSampleFormat getAudioSampleFormat() const;

signals:
    void decodingFinished(quint64 session);
    void decodingError(const QString &error, quint64 session);
    void videoFrameReady();
    void audioFrameReady();
    void seekCompleted(double position);

protected:
    void run() override;

private:
    // FFmpeg 相关
    AVFormatContext *formatContext;
    AVCodecContext *videoCodecContext;
    AVCodecContext *audioCodecContext;
    SwrContext *swrContext;
    uint8_t *resampleBuffer;
    unsigned int resampleBufferSize;
    int videoStreamIndex;
    int audioStreamIndex;

    // 队列和同步
    QQueue<VideoFrame*> videoFrameQueue;
    QQueue<AudioFrame*> audioFrameQueue;
    QMutex videoQueueMutex;
    QMutex audioQueueMutex;
    QWaitCondition videoQueueCondition;
    QWaitCondition audioQueueCondition;

    // 控制变量
    bool isDecoding;
    bool isPausedFlag;
    bool isStopped;
    mutable QMutex stateMutex;  // 保护 seekPosition / currentTime / pts 回退计数
    double seekPosition;
    double currentTime;
    int audioSampleRate;        // 重采样输出采样率
    int audioChannels;          // 重采样输出声道数
    AVSampleFormat audioSampleFormat;
    double videoPtsFallback;    // 时间戳缺失时的推算值
    double audioPtsFallback;
    // 精确 seek：av_seek_frame 只能落到关键帧，关键帧可能远早于目标点，
    // 需要把目标点之前解出的帧丢掉。音视频解码进度并不同步，必须各记一份，
    // 否则先追上目标的一路会提前解除另一路的丢弃。
    // 仅由解码线程读写（run() 开头复位），无需加锁。
    double videoSeekDiscardBefore;
    double audioSeekDiscardBefore;
    mutable double cachedDuration;
    quint64 sessionId;          // 每次 startDecoding 递增，用于丢弃过期的跨线程信号

    // 辅助函数
    bool initializeVideoDecoder();
    bool initializeAudioDecoder();
    // 根据当前 audioCodecContext 建重采样器，可重复调用（seek 后需重建）
    bool createResampler();
    bool decodeVideoPacket(AVPacket *packet, AVFrame *frame);
    bool decodeAudioPacket(AVPacket *packet, AVFrame *frame);
    bool pushVideoFrame(AVFrame *frame);
    bool pushAudioFrame(AVFrame *frame);
    void flushDecoders(AVFrame *videoFrame, AVFrame *audioFrame);
    bool consumeSeekRequest();
    // 队满阻塞期间也要能察觉 seek 请求，否则消费端一停解码线程就再也醒不过来
    bool seekPending() const;
    void cleanup();
    void releaseDecoders();
    void clearQueues();
    double framePtsSeconds(AVFrame *frame, bool video);
    double getVideoTimeBase() const;
    double getAudioTimeBase() const;
    double computeDuration() const;

    enum {
        kMaxVideoFrames = 50,   // 视频队列上限，满时阻塞解码线程而非丢帧
        kMaxAudioFrames = 100
    };

    // 精确 seek 的时间戳容差（秒）
    static const double kSeekTolerance;
};

#endif // DECODERTHREAD_H
