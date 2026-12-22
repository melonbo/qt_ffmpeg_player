#include "decoderthread.h"
#include <QDebug>
#include <cstdint>
#include <cstring>

const double DecoderThread::kSeekTolerance = 0.02;

DecoderThread::DecoderThread(QObject *parent)
    : QThread(parent),
      formatContext(nullptr),
      videoCodecContext(nullptr),
      audioCodecContext(nullptr),
      swrContext(nullptr),
      resampleBuffer(nullptr),
      resampleBufferSize(0),
      videoStreamIndex(-1),
      audioStreamIndex(-1),
      isDecoding(false),
      isPausedFlag(false),
      isStopped(true),
      seekPosition(-1.0),
      currentTime(0.0),
      audioSampleRate(44100),
      audioChannels(2),
      audioSampleFormat(AV_SAMPLE_FMT_S16),
      videoPtsFallback(0.0),
      audioPtsFallback(0.0),
      videoSeekDiscardBefore(-1.0),
      audioSeekDiscardBefore(-1.0),
      cachedDuration(0.0),
      sessionId(0)
{
}

DecoderThread::~DecoderThread()
{
    stopDecoding();
    wait();
    cleanup();
}

void DecoderThread::setFormatContext(AVFormatContext *formatContext)
{
    this->formatContext = formatContext;
    cachedDuration = 0.0;
}

void DecoderThread::setVideoStreamIndex(int index)
{
    videoStreamIndex = index;
    cachedDuration = 0.0;
}

void DecoderThread::setAudioStreamIndex(int index)
{
    audioStreamIndex = index;
}

void DecoderThread::setAudioOutputFormat(int sampleRate, int channels)
{
    if (sampleRate > 0) audioSampleRate = sampleRate;
    if (channels > 0) audioChannels = channels;
    audioSampleFormat = AV_SAMPLE_FMT_S16;
}

void DecoderThread::startDecoding()
{
    if (!formatContext || videoStreamIndex == -1) {
        emit decodingError("未设置格式上下文或视频流索引", sessionId);
        return;
    }

    isStopped = false;
    isPausedFlag = false;
    isDecoding = true;
    sessionId++;

    {
        QMutexLocker locker(&stateMutex);
        seekPosition = -1.0;
        videoPtsFallback = 0.0;
        audioPtsFallback = 0.0;
    }

    if (!isRunning()) {
        start();
    }
}

void DecoderThread::pauseDecoding()
{
    isPausedFlag = !isPausedFlag;
}

void DecoderThread::setPaused(bool paused)
{
    isPausedFlag = paused;
}

void DecoderThread::stopDecoding()
{
    isStopped = true;
    isDecoding = false;
    isPausedFlag = false;

    {
        QMutexLocker locker(&stateMutex);
        seekPosition = -1.0;
    }

    clearQueues();

    // 唤醒等待的线程
    videoQueueCondition.wakeAll();
    audioQueueCondition.wakeAll();
}

void DecoderThread::seekToPosition(double position)
{
    QMutexLocker locker(&stateMutex);
    seekPosition = position;
}

VideoFrame *DecoderThread::peekNextVideoFrame()
{
    QMutexLocker locker(&videoQueueMutex);
    if (videoFrameQueue.isEmpty()) {
        return nullptr;
    }
    return videoFrameQueue.head();
}

VideoFrame *DecoderThread::getNextVideoFrame()
{
    QMutexLocker locker(&videoQueueMutex);
    if (videoFrameQueue.isEmpty()) {
        return nullptr;
    }
    VideoFrame *frame = videoFrameQueue.dequeue();
    videoQueueCondition.wakeOne();  // 队列腾出空位，通知解码线程继续
    return frame;
}

AudioFrame *DecoderThread::getNextAudioFrame()
{
    QMutexLocker locker(&audioQueueMutex);
    if (audioFrameQueue.isEmpty()) {
        return nullptr;
    }
    AudioFrame *frame = audioFrameQueue.dequeue();
    audioQueueCondition.wakeOne();
    return frame;
}

bool DecoderThread::hasVideoFrames()
{
    QMutexLocker locker(&videoQueueMutex);
    return !videoFrameQueue.isEmpty();
}

bool DecoderThread::hasAudioFrames()
{
    QMutexLocker locker(&audioQueueMutex);
    return !audioFrameQueue.isEmpty();
}

int DecoderThread::videoQueueSize()
{
    QMutexLocker locker(&videoQueueMutex);
    return videoFrameQueue.size();
}

int DecoderThread::audioQueueSize()
{
    QMutexLocker locker(&audioQueueMutex);
    return audioFrameQueue.size();
}

bool DecoderThread::isPaused() const
{
    return isPausedFlag;
}

quint64 DecoderThread::currentSession() const
{
    return sessionId;
}

double DecoderThread::getDuration() const
{
    if (cachedDuration > 0.0) {
        return cachedDuration;
    }
    cachedDuration = computeDuration();
    return cachedDuration;
}

double DecoderThread::computeDuration() const
{
    if (!formatContext) {
        return 0.0;
    }

    // 优先使用视频流时长
    if (videoStreamIndex >= 0 && videoStreamIndex < int(formatContext->nb_streams)) {
        AVStream *stream = formatContext->streams[videoStreamIndex];
        if (stream->duration != AV_NOPTS_VALUE && stream->duration > 0 &&
            stream->time_base.num > 0 && stream->time_base.den > 0) {
            double duration = stream->duration * av_q2d(stream->time_base);
            if (duration > 0.0) {
                return duration;
            }
        }
    }

    // 很多容器不提供流级 duration，回退到容器总时长
    if (formatContext->duration != AV_NOPTS_VALUE && formatContext->duration > 0) {
        return formatContext->duration / double(AV_TIME_BASE);
    }

    // 最后扫描所有流取最大有效时长
    double best = 0.0;
    for (unsigned int i = 0; i < formatContext->nb_streams; i++) {
        AVStream *stream = formatContext->streams[i];
        if (stream->duration == AV_NOPTS_VALUE || stream->duration <= 0) {
            continue;
        }
        if (stream->time_base.num <= 0 || stream->time_base.den <= 0) {
            continue;
        }
        best = qMax(best, stream->duration * av_q2d(stream->time_base));
    }
    return best;
}

double DecoderThread::getCurrentTime() const
{
    QMutexLocker locker(&stateMutex);
    return currentTime;
}

double DecoderThread::getVideoFrameRate() const
{
    if (formatContext && videoStreamIndex >= 0 &&
        videoStreamIndex < int(formatContext->nb_streams)) {
        AVStream *stream = formatContext->streams[videoStreamIndex];
        if (stream->avg_frame_rate.num > 0 && stream->avg_frame_rate.den > 0) {
            return av_q2d(stream->avg_frame_rate);
        }
        if (stream->r_frame_rate.num > 0 && stream->r_frame_rate.den > 0) {
            return av_q2d(stream->r_frame_rate);
        }
    }
    return 25.0;
}

int DecoderThread::getAudioSampleRate() const
{
    return audioSampleRate;
}

int DecoderThread::getAudioChannels() const
{
    return audioChannels;
}

AVSampleFormat DecoderThread::getAudioSampleFormat() const
{
    return audioSampleFormat;
}

void DecoderThread::run()
{
    const quint64 session = sessionId;

    // 每次会话开始先清掉上一次残留的精确 seek 状态，避免新一轮解码被误丢帧
    videoSeekDiscardBefore = -1.0;
    audioSeekDiscardBefore = -1.0;

    if (!initializeVideoDecoder()) {
        emit decodingError("视频解码器初始化失败", session);
        cleanup();
        emit decodingFinished(session);
        return;
    }

    if (audioStreamIndex != -1 && !initializeAudioDecoder()) {
        qDebug() << "音频解码器初始化失败，继续只播放视频";
    }

    AVPacket *packet = av_packet_alloc();
    AVFrame *videoFrame = av_frame_alloc();
    AVFrame *audioFrame = av_frame_alloc();

    if (!packet || !videoFrame || !audioFrame) {
        emit decodingError("无法分配FFmpeg帧和包", session);
        av_packet_free(&packet);
        av_frame_free(&videoFrame);
        av_frame_free(&audioFrame);
        cleanup();
        emit decodingFinished(session);
        return;
    }

    int readErrors = 0;
    bool eofReached = false;
    qDebug() << "Decoder thread started, beginning decoding loop";

    while (!isStopped) {
        // seek 优先于暂停处理，保证暂停状态下拖动进度条也能刷新画面
        bool seeked = consumeSeekRequest();

        if (isPausedFlag && !seeked) {
            msleep(10);
            continue;
        }

        if (eofReached) {
            break;
        }

        int ret = av_read_frame(formatContext, packet);
        if (ret < 0) {
            av_packet_unref(packet);
            if (ret == AVERROR_EOF) {
                eofReached = true;
                continue;
            }
            // 非 EOF 的读取错误连续出现才放弃，避免瞬时错误导致死循环
            if (++readErrors > 32) {
                qDebug() << "连续读取失败，结束解码:" << ret;
                break;
            }
            msleep(2);
            continue;
        }
        readErrors = 0;

        if (packet->stream_index == videoStreamIndex && videoCodecContext) {
            if (!decodeVideoPacket(packet, videoFrame)) {
                av_packet_unref(packet);
                break;
            }
        } else if (packet->stream_index == audioStreamIndex && audioCodecContext && swrContext) {
            if (!decodeAudioPacket(packet, audioFrame)) {
                av_packet_unref(packet);
                break;
            }
        }

        av_packet_unref(packet);
    }

    // 正常读到文件末尾时排空解码器，避免丢掉尾部若干帧
    if (eofReached && !isStopped) {
        flushDecoders(videoFrame, audioFrame);
    }

    av_packet_free(&packet);
    av_frame_free(&videoFrame);
    av_frame_free(&audioFrame);

    // 每次解码会话结束都要释放编解码器上下文，否则重复打开文件会持续泄漏。
    // 注意这里不能调 cleanup()：它会 clearQueues()，把队列里尚未显示的
    // 片尾帧一并丢掉，表现为视频播不到最后一帧就黑屏。
    releaseDecoders();

    isDecoding = false;
    emit decodingFinished(session);
}

bool DecoderThread::decodeVideoPacket(AVPacket *packet, AVFrame *frame)
{
    int ret = avcodec_send_packet(videoCodecContext, packet);
    if (ret == AVERROR(EAGAIN)) {
        // 解码器输出未取空，先收帧再重发
        while (avcodec_receive_frame(videoCodecContext, frame) == 0) {
            if (!pushVideoFrame(frame)) {
                return false;
            }
        }
        ret = avcodec_send_packet(videoCodecContext, packet);
    }
    if (ret < 0) {
        qDebug() << "发送视频包到解码器失败:" << ret;
        return !isStopped;
    }

    while (true) {
        ret = avcodec_receive_frame(videoCodecContext, frame);
        if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) {
            break;
        }
        if (ret < 0) {
            qDebug() << "接收视频帧失败:" << ret;
            break;
        }
        if (!pushVideoFrame(frame)) {
            return false;
        }
    }
    return !isStopped;
}

bool DecoderThread::decodeAudioPacket(AVPacket *packet, AVFrame *frame)
{
    int ret = avcodec_send_packet(audioCodecContext, packet);
    if (ret == AVERROR(EAGAIN)) {
        while (avcodec_receive_frame(audioCodecContext, frame) == 0) {
            if (!pushAudioFrame(frame)) {
                return false;
            }
        }
        ret = avcodec_send_packet(audioCodecContext, packet);
    }
    if (ret < 0) {
        qDebug() << "发送音频包到解码器失败:" << ret;
        return !isStopped;
    }

    while (true) {
        ret = avcodec_receive_frame(audioCodecContext, frame);
        if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) {
            break;
        }
        if (ret < 0) {
            qDebug() << "接收音频帧失败:" << ret;
            break;
        }
        if (!pushAudioFrame(frame)) {
            return false;
        }
    }
    return !isStopped;
}

bool DecoderThread::pushVideoFrame(AVFrame *frame)
{
    double pts = framePtsSeconds(frame, true);
    if (pts < 0.0) {
        pts = videoPtsFallback;  // 时间戳缺失时按帧率推算
    }
    videoPtsFallback = pts + 1.0 / qMax(1.0, getVideoFrameRate());

    // 精确 seek：丢掉目标点之前的帧。关键帧可能比目标早好几秒，
    // 不丢的话画面会从旧位置重播一遍，进度条也会往回跳。
    if (videoSeekDiscardBefore >= 0.0) {
        if (pts + kSeekTolerance < videoSeekDiscardBefore) {
            {
                QMutexLocker locker(&stateMutex);
                if (pts > currentTime) {
                    currentTime = pts;
                }
            }
            return !isStopped;
        }
        videoSeekDiscardBefore = -1.0;
    }

    AVFrame *clone = av_frame_clone(frame);
    if (!clone) {
        return !isStopped;
    }

    VideoFrame *videoFrame = new VideoFrame();
    videoFrame->frame = clone;
    videoFrame->pts = pts;

    {
        QMutexLocker locker(&videoQueueMutex);
        // 队列满时阻塞等待，而不是丢弃最旧的帧——丢帧会直接破坏音视频同步。
        // 但等待条件里必须包含 seek：消费端一旦停止取帧（声卡初始化失败、
        // 或者处于暂停），只看 isStopped 会让解码线程永远卡在这里。
        while (!isStopped && !seekPending() && videoFrameQueue.size() >= kMaxVideoFrames) {
            videoQueueCondition.wait(&videoQueueMutex, 50);
        }
        // 有待处理的 seek 时这一帧马上就会被 clearQueues() 丢掉，不如直接丢
        const bool drop = isStopped || seekPending();
        if (!drop) {
            videoFrameQueue.enqueue(videoFrame);
        }
        locker.unlock();

        if (drop) {
            av_frame_free(&videoFrame->frame);
            delete videoFrame;
            // isStopped 要终止解码；seek 只是丢了这一帧，主循环会去处理 seek
            return !isStopped;
        }
    }

    {
        QMutexLocker locker(&stateMutex);
        if (pts > currentTime) {
            currentTime = pts;
        }
    }

    emit videoFrameReady();
    return true;
}

bool DecoderThread::pushAudioFrame(AVFrame *frame)
{
    if (!swrContext || audioChannels <= 0 || audioSampleRate <= 0 || !audioCodecContext) {
        return !isStopped;
    }

    int srcSampleRate = audioCodecContext->sample_rate;
    if (srcSampleRate <= 0) {
        return !isStopped;
    }

    // 输出样本数需要覆盖重采样器内部缓存的延迟
    int64_t delay = swr_get_delay(swrContext, srcSampleRate);
    int maxOutSamples = int(av_rescale_rnd(delay + frame->nb_samples,
                                           audioSampleRate, srcSampleRate, AV_ROUND_UP)) + 64;
    if (maxOutSamples <= 0) {
        return !isStopped;
    }

    int bytesPerSample = av_get_bytes_per_sample(AV_SAMPLE_FMT_S16);
    unsigned int needed = unsigned(maxOutSamples) * unsigned(audioChannels) * unsigned(bytesPerSample);
    av_fast_malloc(&resampleBuffer, &resampleBufferSize, needed);
    if (!resampleBuffer) {
        qDebug() << "重采样缓冲区分配失败";
        return !isStopped;
    }

    uint8_t *outData[1] = { resampleBuffer };
    int converted = swr_convert(swrContext, outData, maxOutSamples,
                                (const uint8_t **)frame->extended_data, frame->nb_samples);
    if (converted < 0) {
        qDebug() << "swr_convert 失败:" << converted;
        return !isStopped;
    }
    if (converted == 0) {
        return true;
    }

    double pts = framePtsSeconds(frame, false);
    if (pts < 0.0) {
        pts = audioPtsFallback;
    }
    audioPtsFallback = pts + converted / double(audioSampleRate);

    // 精确 seek：整帧落在目标点之前就丢掉。按帧粒度丢弃最多带来一帧
    // （约 20ms）的提前量，不做样本级裁剪，避免切口带来的爆音。
    // swr_convert 必须照常调用，否则重采样器内部状态会与输入失步。
    if (audioSeekDiscardBefore >= 0.0) {
        const double frameEnd = pts + converted / double(audioSampleRate);
        if (frameEnd + kSeekTolerance < audioSeekDiscardBefore) {
            return !isStopped;
        }
        audioSeekDiscardBefore = -1.0;
    }

    AudioFrame *audioFrame = new AudioFrame();
    audioFrame->data = QByteArray(reinterpret_cast<const char *>(resampleBuffer),
                                  converted * audioChannels * bytesPerSample);
    audioFrame->pts = pts;
    audioFrame->nbSamples = converted;

    {
        QMutexLocker locker(&audioQueueMutex);
        while (!isStopped && !seekPending() && audioFrameQueue.size() >= kMaxAudioFrames) {
            audioQueueCondition.wait(&audioQueueMutex, 50);
        }
        const bool drop = isStopped || seekPending();
        if (!drop) {
            audioFrameQueue.enqueue(audioFrame);
        }
        locker.unlock();

        if (drop) {
            delete audioFrame;
            return !isStopped;
        }
    }

    emit audioFrameReady();
    return true;
}

void DecoderThread::flushDecoders(AVFrame *videoFrame, AVFrame *audioFrame)
{
    if (videoCodecContext) {
        avcodec_send_packet(videoCodecContext, nullptr);
        while (avcodec_receive_frame(videoCodecContext, videoFrame) == 0) {
            if (!pushVideoFrame(videoFrame)) {
                break;
            }
        }
    }
    if (audioCodecContext && swrContext) {
        avcodec_send_packet(audioCodecContext, nullptr);
        while (avcodec_receive_frame(audioCodecContext, audioFrame) == 0) {
            if (!pushAudioFrame(audioFrame)) {
                break;
            }
        }
    }
}

bool DecoderThread::seekPending() const
{
    QMutexLocker locker(&stateMutex);
    return seekPosition >= 0.0;
}

bool DecoderThread::consumeSeekRequest()
{
    double target = 0.0;
    {
        QMutexLocker locker(&stateMutex);
        if (seekPosition < 0.0) {
            return false;
        }
        target = seekPosition;
        seekPosition = -1.0;
    }

    if (!formatContext || videoStreamIndex < 0) {
        emit seekCompleted(target);
        return false;
    }

    // seek 到片尾会把所有帧都判为“早于目标”而丢光，画面变黑屏，
    // 因此把目标钳到最后一帧之前一点点。
    const double duration = getDuration();
    if (duration > 0.1 && target > duration - 0.05) {
        target = duration - 0.05;
    }
    if (target < 0.0) {
        target = 0.0;
    }

    double timeBase = getVideoTimeBase();
    bool ok = false;
    if (timeBase > 0.0) {
        ok = av_seek_frame(formatContext, videoStreamIndex,
                           int64_t(target / timeBase), AVSEEK_FLAG_BACKWARD) >= 0;
    }
    if (!ok) {
        // 部分文件按流 seek 会失败，回退到容器级 seek
        ok = avformat_seek_file(formatContext, -1, INT64_MIN,
                                int64_t(target * AV_TIME_BASE), INT64_MAX, 0) >= 0;
    }
    if (!ok) {
        qDebug() << "seek 到" << target << "秒失败";
        emit seekCompleted(target);
        return false;
    }

    if (videoCodecContext) {
        avcodec_flush_buffers(videoCodecContext);
    }
    if (audioCodecContext) {
        avcodec_flush_buffers(audioCodecContext);
        // 重采样器内部缓存的是旧位置的样本，不重建会插到新位置前面
        createResampler();
    }
    clearQueues();

    videoSeekDiscardBefore = target;
    audioSeekDiscardBefore = target;

    {
        QMutexLocker locker(&stateMutex);
        videoPtsFallback = target;
        audioPtsFallback = target;
        currentTime = target;
    }

    emit seekCompleted(target);
    return true;
}

bool DecoderThread::initializeVideoDecoder()
{
    if (!formatContext || videoStreamIndex == -1) {
        return false;
    }

    AVCodecParameters *codecParameters = formatContext->streams[videoStreamIndex]->codecpar;
    const AVCodec *codec = avcodec_find_decoder(codecParameters->codec_id);

    if (!codec) {
        return false;
    }

    videoCodecContext = avcodec_alloc_context3(codec);
    if (!videoCodecContext) {
        return false;
    }

    if (avcodec_parameters_to_context(videoCodecContext, codecParameters) < 0) {
        avcodec_free_context(&videoCodecContext);
        return false;
    }

    if (avcodec_open2(videoCodecContext, codec, nullptr) < 0) {
        avcodec_free_context(&videoCodecContext);
        return false;
    }

    videoPtsFallback = 0.0;
    return true;
}

bool DecoderThread::initializeAudioDecoder()
{
    if (!formatContext || audioStreamIndex == -1) {
        return false;
    }

    AVCodecParameters *codecParameters = formatContext->streams[audioStreamIndex]->codecpar;
    const AVCodec *codec = avcodec_find_decoder(codecParameters->codec_id);

    if (!codec) {
        return false;
    }

    audioCodecContext = avcodec_alloc_context3(codec);
    if (!audioCodecContext) {
        return false;
    }

    if (avcodec_parameters_to_context(audioCodecContext, codecParameters) < 0) {
        avcodec_free_context(&audioCodecContext);
        return false;
    }

    if (avcodec_open2(audioCodecContext, codec, nullptr) < 0) {
        avcodec_free_context(&audioCodecContext);
        return false;
    }

    if (!createResampler()) {
        avcodec_free_context(&audioCodecContext);
        return false;
    }

    audioPtsFallback = 0.0;
    return true;
}

// 根据当前 audioCodecContext 建重采样器。可重复调用，旧的 swrContext 会先释放。
// seek 之后必须重建：swresample 没有 flush 接口，内部缓存的旧位置样本
// 会插到新位置前面。
bool DecoderThread::createResampler()
{
    if (!audioCodecContext) {
        return false;
    }

    int srcSampleRate = audioCodecContext->sample_rate;
    int srcChannels = ffCodecChannels(audioCodecContext);
    if (srcSampleRate <= 0 || srcChannels <= 0) {
        qDebug() << "音频流参数无效 rate:" << srcSampleRate << "channels:" << srcChannels;
        return false;
    }

    if (audioSampleRate <= 0) audioSampleRate = srcSampleRate;
    if (audioChannels <= 0) audioChannels = srcChannels;

    // 无论源格式是 S16P/FLTP/S32 还是声道数与声卡不匹配，都统一转为 S16 交织 PCM
    audioSampleFormat = AV_SAMPLE_FMT_S16;

    if (swrContext) {
        swr_free(&swrContext);
        swrContext = nullptr;
    }

#if FF_HAS_CH_LAYOUT
    AVChannelLayout inLayout;
    std::memset(&inLayout, 0, sizeof(inLayout));
    if (audioCodecContext->ch_layout.nb_channels == srcChannels &&
        audioCodecContext->ch_layout.order != AV_CHANNEL_ORDER_UNSPEC) {
        av_channel_layout_copy(&inLayout, &audioCodecContext->ch_layout);
    } else {
        av_channel_layout_default(&inLayout, srcChannels);
    }

    AVChannelLayout outLayout;
    std::memset(&outLayout, 0, sizeof(outLayout));
    av_channel_layout_default(&outLayout, audioChannels);

    if (swr_alloc_set_opts2(&swrContext,
                            &outLayout, AV_SAMPLE_FMT_S16, audioSampleRate,
                            &inLayout, audioCodecContext->sample_fmt, srcSampleRate,
                            0, nullptr) < 0) {
        swrContext = nullptr;
    }

    // swr_alloc_set_opts2 内部会拷贝布局，本地副本可以立即释放
    av_channel_layout_uninit(&inLayout);
    av_channel_layout_uninit(&outLayout);
#else
    int64_t inLayout = audioCodecContext->channel_layout;
    if (!inLayout) {
        inLayout = av_get_default_channel_layout(srcChannels);
    }
    int64_t outLayout = av_get_default_channel_layout(audioChannels);

    swrContext = swr_alloc_set_opts(nullptr,
                                    outLayout, AV_SAMPLE_FMT_S16, audioSampleRate,
                                    inLayout, audioCodecContext->sample_fmt, srcSampleRate,
                                    0, nullptr);
#endif

    if (!swrContext || swr_init(swrContext) < 0) {
        qDebug() << "swresample 初始化失败";
        if (swrContext) {
            swr_free(&swrContext);
            swrContext = nullptr;
        }
        return false;
    }

    return true;
}

// 只释放编解码器与重采样器，不动帧队列。
// 解码正常跑到文件末尾时用它，把队列里未播完的片尾帧留给播放端。
void DecoderThread::releaseDecoders()
{
    if (swrContext) {
        swr_free(&swrContext);
        swrContext = nullptr;
    }

    if (resampleBuffer) {
        av_freep(&resampleBuffer);
        resampleBufferSize = 0;
    }

    if (videoCodecContext) {
        avcodec_free_context(&videoCodecContext);
        videoCodecContext = nullptr;
    }

    if (audioCodecContext) {
        avcodec_free_context(&audioCodecContext);
        audioCodecContext = nullptr;
    }
}

void DecoderThread::cleanup()
{
    clearQueues();
    releaseDecoders();
}

void DecoderThread::clearQueues()
{
    {
        QMutexLocker locker(&videoQueueMutex);
        while (!videoFrameQueue.isEmpty()) {
            VideoFrame *frame = videoFrameQueue.dequeue();
            av_frame_free(&frame->frame);
            delete frame;
        }
        videoQueueCondition.wakeAll();
    }

    {
        QMutexLocker locker(&audioQueueMutex);
        qDeleteAll(audioFrameQueue);
        audioFrameQueue.clear();
        audioQueueCondition.wakeAll();
    }
}

double DecoderThread::framePtsSeconds(AVFrame *frame, bool video)
{
    int64_t pts = frame->best_effort_timestamp;
    if (pts == AV_NOPTS_VALUE) {
        pts = frame->pts;
    }
    if (pts == AV_NOPTS_VALUE) {
        return -1.0;
    }
    return pts * (video ? getVideoTimeBase() : getAudioTimeBase());
}

double DecoderThread::getVideoTimeBase() const
{
    if (formatContext && videoStreamIndex >= 0 &&
        videoStreamIndex < int(formatContext->nb_streams)) {
        AVRational tb = formatContext->streams[videoStreamIndex]->time_base;
        if (tb.num > 0 && tb.den > 0) {
            return av_q2d(tb);
        }
    }
    return 1.0 / 25.0; // 默认25fps
}

double DecoderThread::getAudioTimeBase() const
{
    if (formatContext && audioStreamIndex >= 0 &&
        audioStreamIndex < int(formatContext->nb_streams)) {
        AVRational tb = formatContext->streams[audioStreamIndex]->time_base;
        if (tb.num > 0 && tb.den > 0) {
            return av_q2d(tb);
        }
    }
    if (audioSampleRate > 0) {
        return 1.0 / audioSampleRate;
    }
    return 1.0 / 44100.0; // 默认44.1kHz
}
