#include "playerwidget.h"
#include <QMessageBox>
#include <QDebug>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QMouseEvent>
#include <QStyle>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFileInfo>
#include <QDir>
#include <QFont>
#include <QtMath>
#include <cstring>

QList<QString> PlayerWidget::videoFiles;
std::vector<PlayerWidget*> PlayerWidget::allInstances;

namespace {
const int kVideoIdleRetryMs    = 30;    // 视频队列为空时的重试间隔
const int kAudioPumpIntervalMs = 20;    // 音频定时补充间隔
const double kEarlyThreshold   = 0.010; // 早于主时钟该值以内即视为到点，直接显示
const double kDropThreshold    = 0.500; // 落后超过该值且队列积压时丢帧追赶
const int kMaxScheduleMs       = 200;   // 单次定时器等待上限

// 静音状态图标：🔊 U+1F50A 有声，🔇 U+1F507 静音。
// 直接写 UTF-8 字节，不依赖编译器的字符集转换设置
const QString kIconSoundOn  = QString::fromUtf8("\xF0\x9F\x94\x8A");
const QString kIconSoundOff = QString::fromUtf8("\xF0\x9F\x94\x87");
const int kIconPixelSize    = 17;

const char *kVideoSuffixList[] = {
    "mp4", "avi", "mkv", "mov", "flv", "wmv", "ts", "m2ts",
    "m4v", "webm", "mpg", "mpeg", "rmvb", "3gp"
};

// 可点击跳转的进度条：原生 QSlider 只响应拖滑块，
// 这里左键按下时先按点击位置换算出值并设置，再交给基类，
// 滑块已落在鼠标下，点击后还能接着拖
class ClickableSlider : public QSlider
{
public:
    explicit ClickableSlider(Qt::Orientation orientation, QWidget *parent = nullptr)
        : QSlider(orientation, parent)
    {
    }

protected:
    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton && maximum() > minimum()) {
            const int handle = style()->pixelMetric(QStyle::PM_SliderLength, nullptr, this);
            const int span = qMax(1, width() - handle);
            const double ratio = qBound(0.0, double(event->pos().x() - handle / 2) / span, 1.0);
            setValue(minimum() + int(ratio * (maximum() - minimum())));
        }
        QSlider::mousePressEvent(event);
    }
};

bool isVideoFile(const QString &suffix)
{
    const QString lower = suffix.toLower();
    for (size_t i = 0; i < sizeof(kVideoSuffixList) / sizeof(kVideoSuffixList[0]); ++i) {
        if (lower == QLatin1String(kVideoSuffixList[i])) {
            return true;
        }
    }
    return false;
}
}

PlayerWidget::PlayerWidget(QWidget *parent)
    : QWidget(parent),
      playerId(-1),
      isActivePlayer(false),
      videoLabel(nullptr),
      timeLabel(nullptr),
      progressSlider(nullptr),
      muteButton(nullptr),
      decoderThread(nullptr),
      formatContext(nullptr),
      frameRGB(nullptr),
      rgbBuffer(nullptr),
      rgbBufferSize(0),
      rgbWidth(0),
      rgbHeight(0),
      swsContext(nullptr),
      videoStreamIndex(-1),
      audioStreamIndex(-1),
      playState(StateIdle),
      playSession(0),
      decoderFinished(false),
      videoTimer(nullptr),
      audioTimer(nullptr),
      duration(0.0),
      sliderDragging(false),
      seeking(false),
      pendingPausedRefresh(false),
      clockAnchorPts(0.0),
      clockAnchorMs(0),
      clockValid(false),
      pauseStartMs(0),
      audioOutput(nullptr),
      audioDevice(nullptr),
      audioBufferPts(0.0),
      audioClockBasePts(-1.0),
      audioClockBaseUSecs(0),
      audioBytesPerSecond(0),
      audioSampleRate(44100),
      audioChannels(2),
      audioSampleFormat(AV_SAMPLE_FMT_S16),
      volumeLevel(100),
      muted(false)
{
    setAcceptDrops(true);
    setFocusPolicy(Qt::NoFocus);

    allInstances.push_back(this);

    videoLabel = new QLabel(this);
    videoLabel->setAlignment(Qt::AlignCenter);
    videoLabel->setText("视频显示区域");
    videoLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    videoLabel->setMinimumSize(0, 0);

    progressSlider = new ClickableSlider(Qt::Horizontal, this);
    progressSlider->setEnabled(false);
    progressSlider->setFocusPolicy(Qt::NoFocus);
    progressSlider->setFixedHeight(18);
    // 美化进度条：细圆角轨道 + 蓝色渐变已播段 + 白色圆形滑块
    progressSlider->setStyleSheet(
        "QSlider::groove:horizontal {"
        "    height: 6px; border-radius: 3px; background: #d9dde2; }"
        "QSlider::sub-page:horizontal {"
        "    height: 6px; border-radius: 3px;"
        "    background: qlineargradient(x1:0, y1:0, x2:1, y2:0,"
        "                stop:0 #1f7fd6, stop:1 #4fb3ff); }"
        "QSlider::handle:horizontal {"
        "    width: 14px; height: 14px; margin: -4px 0; border-radius: 7px;"
        "    background: #ffffff; border: 2px solid #1f7fd6; }"
        "QSlider::handle:horizontal:hover { background: #e8f3ff; }"
        "QSlider::sub-page:horizontal:disabled { background: #b9c0c8; }"
        "QSlider::handle:horizontal:disabled { border: 2px solid #9aa2ab; }");

    timeLabel = new QLabel("00:00 / 00:00", this);
    // 时间戳用深色文字，浅色窗格背景下才看得清
    timeLabel->setStyleSheet("color: #2e343b; padding: 0 4px;");

    // 静音开关：去掉音量滑块，只用一个小喇叭图标表示当前状态
    muteButton = new QPushButton(kIconSoundOn, this);
    muteButton->setCheckable(true);
    muteButton->setFlat(true);
    muteButton->setFixedSize(26, 22);
    muteButton->setFocusPolicy(Qt::NoFocus);
    muteButton->setCursor(Qt::PointingHandCursor);
    muteButton->setToolTip("静音");
    muteButton->setStyleSheet(
                "QPushButton { border: none; padding: 0; }"
                "QPushButton:hover { border: 1px solid #5a5a5a; border-radius: 3px; }");

    // emoji 字形不在常规中文字体里，显式指定 Windows 的 emoji 字体；
    // 其它平台由 Qt 的字体回退机制接管
    QFont iconFont = muteButton->font();
    iconFont.setFamily(QStringLiteral("Segoe UI Emoji"));
    iconFont.setPixelSize(kIconPixelSize);
    muteButton->setFont(iconFont);

    QHBoxLayout *controlLayout = new QHBoxLayout();
    controlLayout->setSpacing(4);
    controlLayout->addWidget(progressSlider, 1);
    controlLayout->addWidget(timeLabel);
    controlLayout->addWidget(muteButton);

    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->addWidget(videoLabel, 1);
    mainLayout->addLayout(controlLayout);
    mainLayout->setSpacing(2);
    mainLayout->setContentsMargins(2, 2, 2, 2);
    setLayout(mainLayout);

    decoderThread = new DecoderThread(this);
    connect(decoderThread, SIGNAL(videoFrameReady()), this, SLOT(onVideoFrameReady()));
    connect(decoderThread, SIGNAL(audioFrameReady()), this, SLOT(onAudioFrameReady()));
    connect(decoderThread, SIGNAL(decodingFinished(quint64)), this, SLOT(onDecodingFinished(quint64)));
    connect(decoderThread, SIGNAL(decodingError(QString,quint64)), this, SLOT(onDecodingError(QString,quint64)));
    connect(decoderThread, SIGNAL(seekCompleted(double)), this, SLOT(onSeekCompleted(double)));

    videoTimer = new QTimer(this);
    videoTimer->setSingleShot(true);
    connect(videoTimer, SIGNAL(timeout()), this, SLOT(updateFrame()));

    audioTimer = new QTimer(this);
    audioTimer->setInterval(kAudioPumpIntervalMs);
    connect(audioTimer, SIGNAL(timeout()), this, SLOT(pumpAudio()));

    connect(progressSlider, SIGNAL(sliderMoved(int)), this, SLOT(onProgressSliderMoved(int)));
    connect(progressSlider, SIGNAL(sliderReleased()), this, SLOT(onProgressSliderReleased()));
    connect(progressSlider, &QSlider::sliderPressed, this, [this]() { sliderDragging = true; });
    connect(muteButton, SIGNAL(toggled(bool)), this, SLOT(onMuteToggled(bool)));

    initializeFFmpeg();
    updateActiveStyle();
}

PlayerWidget::~PlayerWidget()
{
    stopPlayback();
    cleanupFFmpeg();

    for (size_t i = 0; i < allInstances.size(); ++i) {
        if (allInstances[i] == this) {
            allInstances.erase(allInstances.begin() + i);
            break;
        }
    }
}

void PlayerWidget::setPlayerId(int id)
{
    playerId = id;
    if (playState == StateIdle) {
        videoLabel->setText(QString("播放器 %1").arg(id));
    }
}

int PlayerWidget::getPlayerId() const
{
    return playerId;
}

void PlayerWidget::setActive(bool active)
{
    isActivePlayer = active;
    updateActiveStyle();
}

bool PlayerWidget::isActive() const
{
    return isActivePlayer;
}

void PlayerWidget::updateActiveStyle()
{
    // 使用类型选择器，避免边框/背景样式级联到进度条、音量条等子控件
    if (isActivePlayer) {
        setStyleSheet("PlayerWidget { border: 2px solid blue; background-color: #1a1a2e; }");
        videoLabel->setStyleSheet("background-color: black; color: white; border: 1px solid blue;");
    } else {
        setStyleSheet("PlayerWidget { border: 1px solid gray; }");
        videoLabel->setStyleSheet("background-color: black; color: white; border: 1px solid gray;");
    }
}

bool PlayerWidget::initializeFFmpeg()
{
    frameRGB = av_frame_alloc();
    if (!frameRGB) {
        qDebug() << "Failed to allocate RGB frame";
        return false;
    }
    return true;
}

bool PlayerWidget::allocRgbBuffer(int width, int height)
{
    if (!frameRGB || width <= 0 || height <= 0) {
        return false;
    }

    int numBytes = av_image_get_buffer_size(AV_PIX_FMT_RGB24, width, height, 1);
    if (numBytes <= 0) {
        return false;
    }

    // 缓冲区可复用，只在尺寸变大时重新分配
    if (rgbBufferSize < numBytes) {
        av_free(rgbBuffer);
        rgbBuffer = static_cast<uint8_t *>(av_malloc(numBytes));
        if (!rgbBuffer) {
            rgbBufferSize = 0;
            return false;
        }
        rgbBufferSize = numBytes;
    }

    av_image_fill_arrays(frameRGB->data, frameRGB->linesize, rgbBuffer,
                         AV_PIX_FMT_RGB24, width, height, 1);
    rgbWidth = width;
    rgbHeight = height;
    return true;
}

void PlayerWidget::cleanupFFmpeg()
{
    // 必须先停解码线程，再释放 formatContext，否则解码线程会访问已释放的上下文
    if (decoderThread) {
        decoderThread->stopDecoding();
        decoderThread->wait();
        decoderThread->setFormatContext(nullptr);
        decoderThread->setVideoStreamIndex(-1);
        decoderThread->setAudioStreamIndex(-1);
    }

    if (swsContext) {
        sws_freeContext(swsContext);
        swsContext = nullptr;
    }

    if (rgbBuffer) {
        av_free(rgbBuffer);
        rgbBuffer = nullptr;
        rgbBufferSize = 0;
    }
    rgbWidth = 0;
    rgbHeight = 0;

    if (frameRGB) {
        av_frame_free(&frameRGB);
        frameRGB = nullptr;
    }

    if (formatContext) {
        avformat_close_input(&formatContext);
        formatContext = nullptr;
    }
}

void PlayerWidget::openFile(const QString &filename)
{
    stopPlayback();

    if (!frameRGB) {
        frameRGB = av_frame_alloc();
        if (!frameRGB) {
            QMessageBox::critical(this, "错误", "无法分配RGB帧");
            return;
        }
    }

    // 以下资源先放在局部变量里，全部就绪后再提交给成员，避免中途失败留下半初始化状态
    AVFormatContext *ctx = nullptr;
    SwsContext *sws = nullptr;

    qDebug() << "openFile :" << filename;
    if (avformat_open_input(&ctx, filename.toUtf8().constData(), nullptr, nullptr) != 0) {
        QMessageBox::critical(this, "错误", "无法打开文件：" + filename);
        return;
    }

    if (avformat_find_stream_info(ctx, nullptr) < 0) {
        QMessageBox::critical(this, "错误", "无法获取流信息");
        avformat_close_input(&ctx);
        return;
    }

    int vIndex = -1;
    int aIndex = -1;
    for (unsigned int i = 0; i < ctx->nb_streams; i++) {
        AVMediaType type = ctx->streams[i]->codecpar->codec_type;
        if (type == AVMEDIA_TYPE_VIDEO && vIndex == -1) {
            vIndex = int(i);
        } else if (type == AVMEDIA_TYPE_AUDIO && aIndex == -1) {
            aIndex = int(i);
        }
    }

    if (vIndex == -1) {
        QMessageBox::critical(this, "错误", "未找到视频流");
        avformat_close_input(&ctx);
        return;
    }

    AVCodecParameters *videoParams = ctx->streams[vIndex]->codecpar;
    sws = sws_getContext(videoParams->width, videoParams->height,
                         (AVPixelFormat)videoParams->format,
                         videoParams->width, videoParams->height,
                         AV_PIX_FMT_RGB24,
                         SWS_BILINEAR, nullptr, nullptr, nullptr);
    if (!sws) {
        QMessageBox::critical(this, "错误", "无法初始化SWS上下文");
        avformat_close_input(&ctx);
        return;
    }

    formatContext = ctx;
    swsContext = sws;
    videoStreamIndex = vIndex;
    audioStreamIndex = aIndex;
    // 统一成 QDir 的斜杠风格，保证与播放列表条目、videoFiles 的比较一致
    currentFile = QDir::cleanPath(filename);
    currentDirPath = QFileInfo(currentFile).absolutePath();

    if (!allocRgbBuffer(videoParams->width, videoParams->height)) {
        QMessageBox::critical(this, "错误", "无法分配视频缓冲区");
        stopPlayback();
        return;
    }

    decoderThread->setFormatContext(formatContext);
    decoderThread->setVideoStreamIndex(videoStreamIndex);
    decoderThread->setAudioStreamIndex(audioStreamIndex);

    // 音频：先确定声卡支持的输出格式，再让解码线程重采样到该格式
    if (audioStreamIndex != -1) {
        AVCodecParameters *audioParams = formatContext->streams[audioStreamIndex]->codecpar;
        QAudioFormat format = pickSupportedAudioFormat(audioParams->sample_rate,
                                                       ffParChannels(audioParams));
        audioSampleRate = format.sampleRate();
        audioChannels = format.channelCount();
        audioSampleFormat = AV_SAMPLE_FMT_S16;
        audioBytesPerSecond = audioSampleRate * audioChannels * 2;
        decoderThread->setAudioOutputFormat(audioSampleRate, audioChannels);
    } else {
        audioSampleRate = 0;
        audioChannels = 0;
        audioBytesPerSecond = 0;
    }

    duration = decoderThread->getDuration();

    progressSlider->blockSignals(true);
    progressSlider->setMaximum(duration > 0.0 ? int(duration * 1000) : 0);
    progressSlider->setValue(0);
    progressSlider->setEnabled(duration > 0.0);
    progressSlider->blockSignals(false);

    refreshTimeLabel(0.0);
    refreshPlaylistForFile(filename);

    resetClocks();
    wallClock.start();

    playState = StatePlaying;
    seeking = false;
    pendingPausedRefresh = false;
    decoderFinished = false;
    videoLabel->setText(QString());

    // 声卡必须在 startDecoding() 之前就绑定好：没有音频输出时 pumpAudio()
    // 会直接返回，音频队列无人消费而填满，解码线程阻塞后连视频也一并卡死。
    const bool audioReady = (audioStreamIndex != -1) && initAudioOutput();
    if (audioStreamIndex != -1 && !audioReady) {
        decoderThread->setAudioStreamIndex(-1);
        audioSampleRate = 0;
        audioChannels = 0;
        audioBytesPerSecond = 0;
    }

    decoderThread->startDecoding();
    playSession = decoderThread->currentSession();

    if (audioReady) {
        audioTimer->start();
    }

    videoTimer->start(1);

    emit fileOpened(this, filename);
    emit stateChanged(this);
}

void PlayerWidget::stopPlayback()
{
    const bool wasActive = (playState != StateIdle);

    videoTimer->stop();
    audioTimer->stop();

    playState = StateIdle;
    seeking = false;
    pendingPausedRefresh = false;
    decoderFinished = false;

    closeAudioOutput();
    cleanupFFmpeg();

    videoStreamIndex = -1;
    audioStreamIndex = -1;
    audioBytesPerSecond = 0;
    duration = 0.0;

    resetClocks();

    progressSlider->blockSignals(true);
    progressSlider->setEnabled(false);
    progressSlider->setMaximum(0);
    progressSlider->setValue(0);
    progressSlider->blockSignals(false);

    sliderDragging = false;
    refreshTimeLabel(0.0);
    videoLabel->setPixmap(QPixmap());
    videoLabel->setText(QString("播放器 %1").arg(playerId));

    if (wasActive) {
        emit stateChanged(this);
    }
}

void PlayerWidget::setPaused(bool paused)
{
    if (playState == StateIdle) {
        return;
    }

    if (paused && playState == StatePlaying) {
        playState = StatePaused;
        pauseStartMs = wallClock.isValid() ? wallClock.elapsed() : 0;
        decoderThread->setPaused(true);
        videoTimer->stop();
        audioTimer->stop();
        // 关键：同时挂起声卡，否则设备缓冲里的残余音频会继续播完
        if (audioOutput && audioOutput->state() == QAudio::ActiveState) {
            audioOutput->suspend();
        }
    } else if (!paused && playState == StatePaused) {
        playState = StatePlaying;
        if (clockValid) {
            // 把暂停期间流逝的墙钟时间从视频参考时钟里扣掉
            clockAnchorMs += (wallClock.isValid() ? wallClock.elapsed() : 0) - pauseStartMs;
        }
        decoderThread->setPaused(false);
        if (audioOutput) {
            if (audioOutput->state() == QAudio::SuspendedState) {
                audioOutput->resume();
            } else if (audioOutput->state() == QAudio::StoppedState) {
                // 暂停期间发生过 seek：声卡被 reset 停止，必须重新启动
                audioDevice = audioOutput->start();
            }
        }
        audioTimer->start();
        videoTimer->start(0);
    } else {
        return;
    }

    emit stateChanged(this);
}

void PlayerWidget::togglePause()
{
    setPaused(playState == StatePlaying);
}

void PlayerWidget::restartFromBeginning()
{
    if (currentFile.isEmpty()) {
        return;
    }

    // 空闲（含已停止）时解码上下文已释放，只能重新打开文件；
    // openFile 内部会先 stopPlayback，天然从 0 开始播
    if (playState == StateIdle || !formatContext) {
        openFile(currentFile);
        return;
    }

    seekToPosition(0);
    setPaused(false);
}

bool PlayerWidget::isPaused() const
{
    return playState == StatePaused;
}

bool PlayerWidget::isPlaying() const
{
    return playState == StatePlaying;
}

void PlayerWidget::seekToPosition(int position)
{
    if (!formatContext || videoStreamIndex == -1 || playState == StateIdle) {
        return;
    }

    double target = position / 1000.0;
    if (duration > 0.0) {
        target = qBound(0.0, target, duration);
    } else {
        target = qMax(0.0, target);
    }

    seeking = true;
    // 立即作废旧时钟并清空音频缓冲，防止把 seek 之前的数据继续播出去
    resetClocks();
    pendingPausedRefresh = (playState == StatePaused);
    decoderThread->seekToPosition(target);

    if (!sliderDragging) {
        refreshTimeLabel(target);
    }
}

void PlayerWidget::seekForward(int seconds)
{
    if (playState == StateIdle) {
        return;
    }

    double current = getCurrentTime();
    double target = (duration > 0.0) ? qMin(current + seconds, duration) : current + seconds;
    seekToPosition(int(target * 1000));
}

void PlayerWidget::seekBackward(int seconds)
{
    if (playState == StateIdle) {
        return;
    }

    double target = qMax(getCurrentTime() - seconds, 0.0);
    seekToPosition(int(target * 1000));
}

void PlayerWidget::onProgressSliderMoved(int position)
{
    // 拖动过程中只预览时间，松手后才真正 seek，避免连续 seek 抖动
    sliderDragging = true;
    refreshTimeLabel(position / 1000.0);
}

void PlayerWidget::onProgressSliderReleased()
{
    sliderDragging = false;
    seekToPosition(progressSlider->value());
}

void PlayerWidget::onSeekCompleted(double position)
{
    Q_UNUSED(position);

    seeking = false;
    resetClocks();

    if (playState == StateIdle) {
        return;
    }
    if (playState == StatePaused) {
        // 暂停状态下 seek：取一帧刷新画面作为预览
        pendingPausedRefresh = true;
    }
    if (!videoTimer->isActive()) {
        videoTimer->start(0);
    }
}

bool PlayerWidget::hasFileOpened() const
{
    return formatContext != nullptr && !currentFile.isEmpty();
}

double PlayerWidget::getDuration() const
{
    return duration;
}

double PlayerWidget::getCurrentTime() const
{
    // 优先用同步时钟，它才代表真实播放位置；解码线程的 currentTime 会领先若干帧
    double clock = masterClock();
    if (clock >= 0.0) {
        return clock;
    }
    return decoderThread->getCurrentTime();
}

void PlayerWidget::refreshPlaylistForFile(const QString &filePath)
{
    QDir dir(QFileInfo(filePath).absolutePath());
    if (!dir.exists()) {
        return;
    }

    QList<QString> found;
    const QFileInfoList entries = dir.entryInfoList(QDir::Files | QDir::NoDotAndDotDot, QDir::Name);
    for (const QFileInfo &entry : entries) {
        if (isVideoFile(entry.suffix())) {
            found.append(entry.absoluteFilePath());
        }
    }

    if (found.isEmpty() || found == videoFiles) {
        return;
    }

    videoFiles = found;
    qDebug() << "播放列表刷新，共" << videoFiles.size() << "个文件";
    emit playlistChanged();
}

QStringList PlayerWidget::playlistFiles()
{
    return QStringList(videoFiles);
}

QString PlayerWidget::getNextFile() const
{
    // 以本窗格当前装载的文件为基准取下一条，
    // 不受其它窗格播放进度的影响
    const int index = videoFiles.indexOf(currentFile);
    if (index < 0 || index >= videoFiles.size() - 1) {
        return QString();
    }
    return videoFiles[index + 1];
}

QString PlayerWidget::getPreviousFile() const
{
    const int index = videoFiles.indexOf(currentFile);
    if (index <= 0) {
        return QString();
    }
    return videoFiles[index - 1];
}

void PlayerWidget::playNextFile()
{
    const QString next = getNextFile();
    if (next.isEmpty()) {
        return;
    }
    openFile(next);
}

void PlayerWidget::playPreviousFile()
{
    const QString previous = getPreviousFile();
    if (previous.isEmpty()) {
        return;
    }
    openFile(previous);
}

// ---------------------------------------------------------------------------
// 视频显示与音视频同步
// ---------------------------------------------------------------------------

void PlayerWidget::scheduleNextFrame()
{
    const double fps = decoderThread->getVideoFrameRate();
    int interval = (fps > 1.0) ? int(1000.0 / fps) : 40;
    // 以半帧间隔轮询：到点后 updateFrame 会按主时钟精确重排下一次唤醒
    videoTimer->start(qMax(1, interval / 2));
}

void PlayerWidget::updateFrame()
{
    if (playState == StateIdle || seeking) {
        return;
    }

    if (playState == StatePaused) {
        // 暂停期间不推进画面，只在 seek 之后取一帧做预览
        if (!pendingPausedRefresh) {
            return;
        }
        VideoFrame *frame = decoderThread->getNextVideoFrame();
        if (!frame) {
            videoTimer->start(80);
            return;
        }
        showVideoFrame(frame);
        pendingPausedRefresh = false;
        return;
    }

    // 先窥视队首判断时机，真正出队后再使用出队返回的指针，避免持有失效指针
    VideoFrame *peeked = decoderThread->peekNextVideoFrame();
    if (!peeked) {
        if (decoderFinished && audioBuffer.isEmpty() && !decoderThread->hasAudioFrames()) {
            stopPlayback();   // 队列已排空，正常播放结束
            return;
        }
        videoTimer->start(kVideoIdleRetryMs);
        return;
    }

    const double clock = masterClock();
    if (clock >= 0.0) {
        const double delay = peeked->pts - clock;
        if (delay > kEarlyThreshold) {
            // 还没到显示时间，按主时钟精确等待
            videoTimer->start(qBound(1, int(delay * 1000.0), kMaxScheduleMs));
            return;
        }
    }

    VideoFrame *frame = decoderThread->getNextVideoFrame();
    if (!frame) {
        videoTimer->start(0);
        return;
    }

    if (clock < 0.0) {
        // 还没有可用的主时钟：立即显示这一帧，并以它的 pts 建立视频参考时钟
        const double pts = frame->pts;
        showVideoFrame(frame);
        if (masterClock() < 0.0) {
            anchorVideoClock(pts >= 0.0 ? pts : 0.0);
        }
        scheduleNextFrame();
        return;
    }

    // 落后过多且队列有积压时丢帧追赶，否则照常显示（宁可慢一点也不黑屏）
    if (frame->pts - clock < -kDropThreshold && decoderThread->videoQueueSize() > 3) {
        av_frame_free(&frame->frame);
        delete frame;
        videoTimer->start(0);
        return;
    }

    showVideoFrame(frame);
    scheduleNextFrame();
}

void PlayerWidget::showVideoFrame(VideoFrame *videoFrame)
{
    if (!videoFrame) {
        return;
    }

    const double pts = videoFrame->pts;
    displayFrame(videoFrame);

    av_frame_free(&videoFrame->frame);
    delete videoFrame;

    if (pts < 0.0) {
        return;
    }
    if (!sliderDragging) {
        progressSlider->setValue(int(pts * 1000));
    }
    refreshTimeLabel(pts);
}

void PlayerWidget::displayFrame(VideoFrame *videoFrame)
{
    if (!videoFrame || !videoFrame->frame || !frameRGB) {
        return;
    }

    AVFrame *src = videoFrame->frame;
    if (src->width <= 0 || src->height <= 0) {
        return;
    }

    // 分辨率变化时（同一窗格切换了不同规格的视频）重建转换上下文与缓冲
    if (src->width != rgbWidth || src->height != rgbHeight || !swsContext) {
        if (swsContext) {
            sws_freeContext(swsContext);
            swsContext = nullptr;
        }
        swsContext = sws_getContext(src->width, src->height, (AVPixelFormat)src->format,
                                    src->width, src->height, AV_PIX_FMT_RGB24,
                                    SWS_BILINEAR, nullptr, nullptr, nullptr);
        if (!swsContext) {
            return;
        }
        if (!allocRgbBuffer(src->width, src->height)) {
            return;
        }
    }

    sws_scale(swsContext, src->data, src->linesize, 0, src->height,
              frameRGB->data, frameRGB->linesize);

    const QSize target = videoLabel->size();
    if (target.width() <= 0 || target.height() <= 0) {
        return;
    }

    QImage image(rgbBuffer, src->width, src->height,
                 frameRGB->linesize[0], QImage::Format_RGB888);
    videoLabel->setPixmap(QPixmap::fromImage(image).scaled(
        target, Qt::KeepAspectRatio, Qt::SmoothTransformation));
}

void PlayerWidget::refreshTimeLabel(double current)
{
    timeLabel->setText(formatTime(current) + " / " + formatTime(duration));
}

QString PlayerWidget::formatTime(double seconds)
{
    if (!qIsFinite(seconds) || seconds < 0.0) {
        seconds = 0.0;
    }
    const qint64 total = qint64(seconds);
    const int hours = int(total / 3600);
    const int minutes = int((total % 3600) / 60);
    const int secs = int(total % 60);

    if (hours > 0) {
        return QString("%1:%2:%3")
                .arg(hours, 2, 10, QChar('0'))
                .arg(minutes, 2, 10, QChar('0'))
                .arg(secs, 2, 10, QChar('0'));
    }
    return QString("%1:%2")
            .arg(minutes, 2, 10, QChar('0'))
            .arg(secs, 2, 10, QChar('0'));
}

// ---------------------------------------------------------------------------
// 时钟：音频优先作为主时钟，无音频时用墙钟推算
// ---------------------------------------------------------------------------

void PlayerWidget::anchorVideoClock(double pts)
{
    clockAnchorPts = pts;
    clockAnchorMs = wallClock.isValid() ? wallClock.elapsed() : 0;
    clockValid = true;
}

void PlayerWidget::resetClocks()
{
    clockValid = false;
    clockAnchorPts = 0.0;
    clockAnchorMs = 0;
    pauseStartMs = 0;

    audioClockBasePts = -1.0;
    audioClockBaseUSecs = 0;
    audioBufferPts = 0.0;
    audioBuffer.clear();
    if (audioOutput) {
        // reset() 会清空声卡缓冲但同时进入 StoppedState：
        // 播放中必须立即重启声卡，暂停中则留给 setPaused(false) 统一恢复
        audioOutput->reset();   // 清空声卡缓冲，避免继续播出旧数据
        if (playState == StatePlaying) {
            audioDevice = audioOutput->start();
        }
    }
}

double PlayerWidget::videoRefClock() const
{
    if (!clockValid) {
        return -1.0;
    }
    const qint64 elapsed = wallClock.isValid() ? wallClock.elapsed() : clockAnchorMs;
    return clockAnchorPts + double(elapsed - clockAnchorMs) / 1000.0;
}

double PlayerWidget::audioClock() const
{
    if (!audioOutput || audioClockBasePts < 0.0) {
        return -1.0;
    }
    // processedUSecs 为声卡实际已处理的时长，暂停时自然停止推进
    return audioClockBasePts +
           double(audioOutput->processedUSecs() - audioClockBaseUSecs) / 1000000.0;
}

double PlayerWidget::masterClock() const
{
    const double audio = audioClock();
    if (audio >= 0.0) {
        return audio;
    }
    return videoRefClock();
}

void PlayerWidget::onVideoFrameReady()
{
    if (playState == StateIdle || seeking) {
        return;
    }
    if (!videoTimer->isActive()) {
        videoTimer->start(0);
    }
}

// ---------------------------------------------------------------------------
// 音频输出
// ---------------------------------------------------------------------------

QAudioFormat PlayerWidget::pickSupportedAudioFormat(int srcRate, int srcChannels) const
{
    QAudioDeviceInfo info = QAudioDeviceInfo::defaultOutputDevice();

    const int rates[] = { srcRate, 48000, 44100 };
    const int channels[] = { srcChannels, 2 };

    for (int r = 0; r < int(sizeof(rates) / sizeof(rates[0])); ++r) {
        if (rates[r] <= 0) {
            continue;
        }
        for (int c = 0; c < int(sizeof(channels) / sizeof(channels[0])); ++c) {
            if (channels[c] <= 0) {
                continue;
            }
            QAudioFormat format;
            format.setSampleRate(rates[r]);
            format.setChannelCount(channels[c]);
            format.setSampleSize(16);
            format.setCodec("audio/pcm");
            format.setByteOrder(QAudioFormat::LittleEndian);
            format.setSampleType(QAudioFormat::SignedInt);
            if (info.isFormatSupported(format)) {
                return format;
            }
        }
    }

    // 设备不支持上述任何组合，退化为最接近的格式
    QAudioFormat fallback;
    fallback.setSampleRate(srcRate > 0 ? srcRate : 44100);
    fallback.setChannelCount(srcChannels > 0 ? srcChannels : 2);
    fallback.setSampleSize(16);
    fallback.setCodec("audio/pcm");
    fallback.setByteOrder(QAudioFormat::LittleEndian);
    fallback.setSampleType(QAudioFormat::SignedInt);
    return info.nearestFormat(fallback);
}

bool PlayerWidget::initAudioOutput()
{
    closeAudioOutput();

    if (audioSampleRate <= 0 || audioChannels <= 0) {
        return false;
    }

    QAudioFormat format;
    format.setSampleRate(audioSampleRate);
    format.setChannelCount(audioChannels);
    format.setSampleSize(16);
    format.setCodec("audio/pcm");
    format.setByteOrder(QAudioFormat::LittleEndian);
    format.setSampleType(QAudioFormat::SignedInt);

    audioOutput = new QAudioOutput(format, this);
    audioOutput->setBufferSize(qMax(4096, audioBytesPerSecond / 5));  // 约 200ms 缓冲

    audioDevice = audioOutput->start();
    if (!audioDevice) {
        qDebug() << "无法启动音频输出";
        closeAudioOutput();
        return false;
    }

    // 新建的声卡缓冲本就是空的，不能再调 reset()：
    // 那会让刚 start() 的声卡回到 StoppedState，之后写入全部失效
    audioClockBasePts = -1.0;
    audioClockBaseUSecs = 0;
    audioBufferPts = 0.0;
    audioBuffer.clear();
    return true;
}

void PlayerWidget::closeAudioOutput()
{
    if (audioTimer) {
        audioTimer->stop();
    }
    if (audioOutput) {
        audioOutput->stop();
        audioOutput->deleteLater();
        audioOutput = nullptr;
    }
    audioDevice = nullptr;
    audioBuffer.clear();
    audioBufferPts = 0.0;
    audioClockBasePts = -1.0;
    audioClockBaseUSecs = 0;
}

void PlayerWidget::onAudioFrameReady()
{
    pumpAudio();
}

void PlayerWidget::pumpAudio()
{
    if (playState != StatePlaying || seeking) {
        return;
    }
    if (!audioOutput || !audioDevice) {
        return;
    }

    while (true) {
        if (audioBuffer.isEmpty()) {
            AudioFrame *frame = decoderThread->getNextAudioFrame();
            if (!frame) {
                break;
            }
            audioBuffer = frame->data;
            audioBufferPts = frame->pts;
            delete frame;
            if (audioBuffer.isEmpty()) {
                continue;
            }
            applyVolume(audioBuffer);
        }

        const qint64 freeBytes = audioOutput->bytesFree();
        if (freeBytes <= 0) {
            break;
        }

        const qint64 toWrite = qMin<qint64>(audioBuffer.size(), freeBytes);
        const qint64 written = audioDevice->write(audioBuffer.constData(), toWrite);
        if (written <= 0) {
            break;
        }

        if (audioClockBasePts < 0.0) {
            // 首次写入声卡：以这一刻作为音频主时钟的零点
            audioClockBasePts = audioBufferPts >= 0.0 ? audioBufferPts : 0.0;
            audioClockBaseUSecs = audioOutput->processedUSecs();
        }
        if (audioBytesPerSecond > 0 && audioBufferPts >= 0.0) {
            audioBufferPts += double(written) / audioBytesPerSecond;
        }
        audioBuffer.remove(0, int(written));
    }
}

void PlayerWidget::applyVolume(QByteArray &pcm) const
{
    qreal gain;
    if (muted || volumeLevel <= 0) {
        gain = 0.0;
    } else if (volumeLevel >= 100) {
        gain = 1.0;
    } else {
        // 滑块按对数感知刻度映射为线性增益，听感更均匀
        gain = QAudio::convertVolume(volumeLevel / 100.0,
                                     QAudio::LogarithmicVolumeScale,
                                     QAudio::LinearVolumeScale);
    }

    const int count = pcm.size() / int(sizeof(qint16));
    if (count <= 0) {
        return;
    }

    qint16 *samples = reinterpret_cast<qint16 *>(pcm.data());
    if (gain <= 0.0) {
        std::memset(samples, 0, size_t(count) * sizeof(qint16));
        return;
    }
    if (qFuzzyCompare(gain, 1.0)) {
        return;
    }
    for (int i = 0; i < count; ++i) {
        const int value = int(samples[i] * gain);
        samples[i] = qint16(qBound(-32768, value, 32767));
    }
}

void PlayerWidget::setVolume(int volume)
{
    volume = qBound(0, volume, 100);
    volumeLevel = volume;

    if (volume > 0 && muted) {
        setMuted(false);
    }
}

int PlayerWidget::volume() const
{
    return volumeLevel;
}

void PlayerWidget::setMuted(bool mute)
{
    muted = mute;
    muteButton->blockSignals(true);
    muteButton->setChecked(muted);
    muteButton->blockSignals(false);
    updateMuteButton();

    // 通知主窗口刷新工具栏静音图标与勾选态，
    // 否则从窗格按钮或 M 键静音时工具栏图标不会跟着变
    emit stateChanged(this);
}

bool PlayerWidget::isMuted() const
{
    return muted;
}

void PlayerWidget::onMuteToggled(bool checked)
{
    setMuted(checked);
}

void PlayerWidget::updateMuteButton()
{
    muteButton->setText(muted ? kIconSoundOff : kIconSoundOn);
    muteButton->setToolTip(muted ? "取消静音" : "静音");
}

// ---------------------------------------------------------------------------
// 解码线程状态回调
// ---------------------------------------------------------------------------

void PlayerWidget::onDecodingFinished(quint64 session)
{
    // session 不匹配说明这是上一次播放残留的过期信号，必须丢弃，
    // 否则新的播放会话刚开始就会被误判为结束
    if (session != playSession || playState == StateIdle) {
        return;
    }

    decoderFinished = true;
    if (!videoTimer->isActive()) {
        videoTimer->start(0);
    }
}

void PlayerWidget::onDecodingError(const QString &error, quint64 session)
{
    if (session != playSession) {
        return;
    }
    QMessageBox::critical(this, "解码错误", error);
    stopPlayback();
}

// ---------------------------------------------------------------------------
// 交互事件
// ---------------------------------------------------------------------------

void PlayerWidget::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData()->hasUrls()) {
        event->acceptProposedAction();
    }
}

void PlayerWidget::dropEvent(QDropEvent *event)
{
    const QMimeData *mimeData = event->mimeData();
    if (!mimeData->hasUrls()) {
        return;
    }

    const QList<QUrl> urls = mimeData->urls();
    for (const QUrl &url : urls) {
        QString path = url.toLocalFile();
        if (path.isEmpty()) {
            continue;
        }

        // 拖入目录时，播放其中第一个视频文件
        if (QFileInfo(path).isDir()) {
            QString first;
            const QFileInfoList entries = QDir(path).entryInfoList(QDir::Files, QDir::Name);
            for (const QFileInfo &entry : entries) {
                if (isVideoFile(entry.suffix())) {
                    first = entry.absoluteFilePath();
                    break;
                }
            }
            if (first.isEmpty()) {
                continue;
            }
            path = first;
        }

        emit playerActivated(this);
        openFile(path);
        break;  // 一个窗格只播放一个文件
    }

    event->acceptProposedAction();
}

void PlayerWidget::mousePressEvent(QMouseEvent *event)
{
    // 单击即激活，无需非得双击
    if (event->button() == Qt::LeftButton) {
        emit playerActivated(this);
    }
    QWidget::mousePressEvent(event);
}

void PlayerWidget::mouseDoubleClickEvent(QMouseEvent *event)
{
    Q_UNUSED(event);
    emit playerActivated(this);
}
