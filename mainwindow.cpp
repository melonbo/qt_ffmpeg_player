#include "mainwindow.h"
#include "ui_mainwindow.h"

#include <QAction>
#include <QActionGroup>
#include <QBrush>
#include <QColor>
#include <QDebug>
#include <QDir>
#include <QDockWidget>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QGridLayout>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QStatusBar>
#include <QTimer>
#include <QToolBar>

namespace {
const char *kOpenFilter =
        "视频文件 (*.mp4 *.avi *.mkv *.mov *.flv *.wmv *.ts *.m2ts *.m4v *.webm *.mpg *.mpeg *.rmvb *.3gp);;"
        "所有文件 (*)";

// 静音状态图标：🔊 U+1F50A 有声，🔇 U+1F507 静音。
// 直接写 UTF-8 字节，不依赖编译器的字符集转换设置
const QString kIconSoundOn  = QString::fromUtf8("\xF0\x9F\x94\x8A");
const QString kIconSoundOff = QString::fromUtf8("\xF0\x9F\x94\x87");

// 工具栏只显示图标，把 emoji 用系统 emoji 字体画到 QPixmap 上，
// 这样不必额外准备图片资源
QIcon renderEmojiIcon(const QString &text)
{
    const int size = 20;
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);

    QFont font(QStringLiteral("Segoe UI Emoji"));
    // 字号贴近画布尺寸，emoji 才够醒目，不会发灰发暗
    font.setPixelSize(size - 2);

    QPainter painter(&pixmap);
    painter.setFont(font);
    painter.setPen(QColor(0x22, 0x22, 0x22));
    painter.drawText(pixmap.rect(), Qt::AlignCenter, text);
    painter.end();

    return QIcon(pixmap);
}
}

MainWindow::MainWindow(QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::MainWindow),
    activePlayerIndex(0),
    playlistDock(nullptr),
    playlistWidget(nullptr),
    statusLabel(nullptr),
    statusTimer(nullptr),
    openAction(nullptr),
    playPauseAction(nullptr),
    stopAction(nullptr),
    prevAction(nullptr),
    nextAction(nullptr),
    fullScreenAction(nullptr),
    muteAction(nullptr),
    pauseAllAction(nullptr),
    playAllAction(nullptr),
    stopAllAction(nullptr),
    muteAllAction(nullptr),
    alignAllAction(nullptr)
{
    ui->setupUi(this);

    for (int i = 0; i < 4; i++) {
        playerWidgets[i] = nullptr;
        playerActions[i] = nullptr;
    }

    QWidget *centralWidget = new QWidget(this);
    QGridLayout *gridLayout = new QGridLayout(centralWidget);
    gridLayout->setSpacing(4);
    gridLayout->setContentsMargins(8, 8, 8, 8);

    for (int i = 0; i < 4; i++) {
        playerWidgets[i] = new PlayerWidget(centralWidget);
        playerWidgets[i]->setPlayerId(i + 1);
        connect(playerWidgets[i], SIGNAL(playerActivated(PlayerWidget*)),
                this, SLOT(onPlayerActivated(PlayerWidget*)));
        connect(playerWidgets[i], SIGNAL(stateChanged(PlayerWidget*)),
                this, SLOT(onPlayerStateChanged(PlayerWidget*)));
        connect(playerWidgets[i], SIGNAL(fileOpened(PlayerWidget*,QString)),
                this, SLOT(onPlayerFileOpened(PlayerWidget*,QString)));
        connect(playerWidgets[i], SIGNAL(playlistChanged()),
                this, SLOT(onPlaylistChanged()));
    }

    gridLayout->addWidget(playerWidgets[0], 0, 0);
    gridLayout->addWidget(playerWidgets[1], 0, 1);
    gridLayout->addWidget(playerWidgets[2], 1, 0);
    gridLayout->addWidget(playerWidgets[3], 1, 1);

    centralWidget->setLayout(gridLayout);
    // 中央区域接管焦点，未被子控件消费的按键才能上抛到 keyPressEvent
    centralWidget->setFocusPolicy(Qt::StrongFocus);
    setCentralWidget(centralWidget);

    buildPlaylistDock();
    buildMenus();
    buildToolBar();
    buildStatusBar();

    setActivePlayer(0);

    setWindowTitle("四窗口播放器");
    resize(1200, 900);

    updateActionState();
    refreshStatus();
}

MainWindow::~MainWindow()
{
    for (int i = 0; i < 4; i++) {
        delete playerWidgets[i];
    }
    delete ui;
}

// ---------------------------------------------------------------------------
// 界面构建
// ---------------------------------------------------------------------------

void MainWindow::buildPlaylistDock()
{
    playlistWidget = new QListWidget(this);
    playlistWidget->setFocusPolicy(Qt::NoFocus);
    playlistWidget->setAlternatingRowColors(true);
    playlistWidget->setToolTip("双击在当前活动窗口中播放");
    connect(playlistWidget, SIGNAL(itemDoubleClicked(QListWidgetItem*)),
            this, SLOT(onPlaylistItemDoubleClicked(QListWidgetItem*)));

    playlistDock = new QDockWidget("播放列表", this);
    playlistDock->setObjectName("playlistDock");
    playlistDock->setWidget(playlistWidget);
    playlistDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    playlistDock->setFeatures(QDockWidget::DockWidgetClosable | QDockWidget::DockWidgetMovable);
    // 播放列表重新显示时刷新一次高亮，避免隐藏期间窗格状态已变
    connect(playlistDock, &QDockWidget::visibilityChanged, this, [this](bool visible) {
        if (visible) {
            highlightPlaylistItems();
        }
    });
    addDockWidget(Qt::RightDockWidgetArea, playlistDock);
    playlistDock->hide();   // 拖入文件后自动显示
}

void MainWindow::buildMenus()
{
    QMenu *fileMenu = menuBar()->addMenu("文件(&F)");
    openAction = fileMenu->addAction("打开文件(&O)...", this, SLOT(openFile()));
    openAction->setShortcut(QKeySequence::Open);
    fileMenu->addSeparator();
    fileMenu->addAction("退出(&X)", this, SLOT(close()));

    QMenu *playMenu = menuBar()->addMenu("播放(&P)");
    playPauseAction = playMenu->addAction("暂停(&P)", this, SLOT(togglePlayPause()));
    playPauseAction->setShortcut(Qt::Key_Space);
    stopAction = playMenu->addAction("停止(&S)", this, SLOT(stopActive()));
    playMenu->addSeparator();
    prevAction = playMenu->addAction("上一个文件(&V)", this, SLOT(playPrevious()));
    prevAction->setShortcut(Qt::Key_PageUp);
    nextAction = playMenu->addAction("下一个文件(&N)", this, SLOT(playNext()));
    nextAction->setShortcut(Qt::Key_PageDown);
    playMenu->addSeparator();

    QAction *backwardAction = playMenu->addAction("后退 10 秒(&B)");
    backwardAction->setShortcut(Qt::Key_Left);
    connect(backwardAction, &QAction::triggered, this, [this]() {
        activePlayer()->seekBackward(10);
        restoreFocus();
    });

    QAction *forwardAction = playMenu->addAction("前进 10 秒(&F)");
    forwardAction->setShortcut(Qt::Key_Right);
    connect(forwardAction, &QAction::triggered, this, [this]() {
        activePlayer()->seekForward(10);
        restoreFocus();
    });

    playMenu->addSeparator();
    soundOnIcon = renderEmojiIcon(kIconSoundOn);
    soundOffIcon = renderEmojiIcon(kIconSoundOff);
    muteAction = playMenu->addAction("静音活动窗口(&M)");
    muteAction->setCheckable(true);
    muteAction->setIcon(soundOnIcon);
    muteAction->setToolTip("静音 / 取消静音");
    muteAction->setShortcut(Qt::Key_M);
    connect(muteAction, SIGNAL(toggled(bool)), this, SLOT(toggleMute(bool)));

    playMenu->addSeparator();

    pauseAllAction = playMenu->addAction("全部暂停(&A)");
    pauseAllAction->setShortcut(QKeySequence("Shift+P"));
    pauseAllAction->setToolTip("暂停所有正在播放的窗口");
    connect(pauseAllAction, &QAction::triggered, this, [this]() { pauseAll(); });

    playAllAction = playMenu->addAction("全部播放(&L)");
    playAllAction->setShortcut(QKeySequence("Ctrl+P"));
    playAllAction->setToolTip("继续所有暂停的窗口，未开始的从起点播放");
    connect(playAllAction, &QAction::triggered, this, [this]() { playAll(); });

    stopAllAction = playMenu->addAction("全部停止(&T)");
    stopAllAction->setShortcut(QKeySequence("Ctrl+Shift+P"));
    stopAllAction->setToolTip("停止所有窗口的播放");
    connect(stopAllAction, &QAction::triggered, this, [this]() { stopAll(); });

    muteAllAction = playMenu->addAction("全部静音(&U)");
    muteAllAction->setCheckable(true);
    muteAllAction->setShortcut(QKeySequence("Ctrl+M"));
    muteAllAction->setIcon(soundOffIcon);
    muteAllAction->setToolTip("所有窗口静音 / 取消静音");
    connect(muteAllAction, SIGNAL(toggled(bool)), this, SLOT(toggleMuteAll(bool)));

    alignAllAction = playMenu->addAction("全部对齐到起点播放(&H)");
    alignAllAction->setShortcut(QKeySequence("Ctrl+Home"));
    alignAllAction->setToolTip("所有窗口回到 0:00 并开始播放");
    connect(alignAllAction, &QAction::triggered, this, [this]() { alignAllToStart(); });

    QMenu *viewMenu = menuBar()->addMenu("视图(&V)");
    fullScreenAction = viewMenu->addAction("全屏(&F)", this, SLOT(toggleFullScreen()));
    fullScreenAction->setShortcut(QKeySequence("Ctrl+Enter"));
    viewMenu->addSeparator();
    // 播放列表开关：给 dock 自带的 toggleViewAction 补一个全局快捷键
    playlistDock->toggleViewAction()->setShortcut(QKeySequence("Ctrl+L"));
    viewMenu->addAction(playlistDock->toggleViewAction());
    viewMenu->addSeparator();

    QActionGroup *playerGroup = new QActionGroup(this);
    playerGroup->setExclusive(true);
    for (int i = 0; i < 4; i++) {
        playerActions[i] = viewMenu->addAction(QString("活动窗口 &%1").arg(i + 1));
        playerActions[i]->setCheckable(true);
        playerActions[i]->setActionGroup(playerGroup);
        playerActions[i]->setShortcut(Qt::Key_1 + i);
        connect(playerActions[i], &QAction::triggered, this, [this, i]() {
            activatePlayer(i);
            restoreFocus();
        });
    }

    QMenu *helpMenu = menuBar()->addMenu("帮助(&H)");
    helpMenu->addAction("快捷键说明(&K)", this, SLOT(showAbout()));
}

void MainWindow::buildToolBar()
{
    QToolBar *toolBar = addToolBar("主工具栏");
    toolBar->setObjectName("mainToolBar");
    toolBar->setMovable(false);
    toolBar->setFocusPolicy(Qt::NoFocus);

    toolBar->addAction(openAction);
    toolBar->addSeparator();
    toolBar->addAction(prevAction);
    toolBar->addAction(playPauseAction);
    toolBar->addAction(stopAction);
    toolBar->addAction(nextAction);
    toolBar->addSeparator();
    toolBar->addAction(fullScreenAction);
    toolBar->addSeparator();
    for (int i = 0; i < 4; i++) {
        toolBar->addAction(playerActions[i]);
    }
}

void MainWindow::buildStatusBar()
{
    statusLabel = new QLabel(this);
    statusBar()->addWidget(statusLabel, 1);

    statusTimer = new QTimer(this);
    statusTimer->setInterval(500);
    connect(statusTimer, SIGNAL(timeout()), this, SLOT(refreshStatus()));
    statusTimer->start();
}

// ---------------------------------------------------------------------------
// 活动窗口管理
// ---------------------------------------------------------------------------

PlayerWidget *MainWindow::activePlayer() const
{
    if (activePlayerIndex < 0 || activePlayerIndex >= 4) {
        return playerWidgets[0];
    }
    return playerWidgets[activePlayerIndex];
}

void MainWindow::setActivePlayer(int index)
{
    if (index < 0 || index >= 4) return;

    for (int i = 0; i < 4; i++) {
        playerWidgets[i]->setActive(i == index);
    }
    activePlayerIndex = index;

    updateActionState();
}

void MainWindow::activatePlayer(int index)
{
    if (index < 0 || index >= 4) return;
    setActivePlayer(index);
}

void MainWindow::onPlayerActivated(PlayerWidget *player)
{
    for (int i = 0; i < 4; i++) {
        if (playerWidgets[i] == player) {
            setActivePlayer(i);
            break;
        }
    }
}

void MainWindow::onPlayerStateChanged(PlayerWidget *player)
{
    if (player == activePlayer()) {
        updateActionState();
    }
    // 播放 / 暂停 / 停止都会影响“在播”高亮，同步刷新播放列表
    highlightPlaylistItems();
    refreshStatus();
}

void MainWindow::onPlayerFileOpened(PlayerWidget *player, const QString &filePath)
{
    Q_UNUSED(filePath);
    highlightPlaylistItems();
    if (player == activePlayer()) {
        updateActionState();
    }
}

void MainWindow::updateActionState()
{
    PlayerWidget *player = activePlayer();
    const bool opened = player && player->hasFileOpened();

    playPauseAction->setEnabled(opened);
    stopAction->setEnabled(opened);
    prevAction->setEnabled(opened);
    nextAction->setEnabled(opened);
    muteAction->setEnabled(opened);

    playPauseAction->setText(player && player->isPaused() ? "继续(&P)" : "暂停(&P)");

    for (int i = 0; i < 4; i++) {
        playerActions[i]->setChecked(i == activePlayerIndex);
    }

    muteAction->blockSignals(true);
    muteAction->setChecked(player && player->isMuted());
    muteAction->blockSignals(false);
    muteAction->setIcon(muteAction->isChecked() ? soundOffIcon : soundOnIcon);

    // 全局（全部窗口）操作：只要任一窗格装载了文件就可用
    int loaded = 0, mutedLoaded = 0;
    for (int i = 0; i < 4; i++) {
        const bool has = playerWidgets[i]->hasFileOpened() ||
                         !playerWidgets[i]->getCurrentFile().isEmpty();
        if (has) {
            loaded++;
            if (playerWidgets[i]->isMuted()) {
                mutedLoaded++;
            }
        }
    }
    const bool anyLoaded = loaded > 0;
    pauseAllAction->setEnabled(anyLoaded);
    playAllAction->setEnabled(anyLoaded);
    stopAllAction->setEnabled(anyLoaded);
    muteAllAction->setEnabled(anyLoaded);
    alignAllAction->setEnabled(anyLoaded);

    muteAllAction->blockSignals(true);
    muteAllAction->setChecked(loaded > 0 && mutedLoaded == loaded);
    muteAllAction->blockSignals(false);
}

void MainWindow::restoreFocus()
{
    // 菜单/工具栏/对话框操作之后把焦点交还中央区域，保证快捷键持续可用
    if (centralWidget()) {
        centralWidget()->setFocus();
    }
}

// ---------------------------------------------------------------------------
// 播放控制（作用于当前活动窗口）
// ---------------------------------------------------------------------------

void MainWindow::openFile()
{
    QString startDir = activePlayer()->getCurrentDir();
    if (startDir.isEmpty()) {
        startDir = QDir::homePath();
    }

    const QString path = QFileDialog::getOpenFileName(this, "打开视频文件", startDir, kOpenFilter);
    if (path.isEmpty()) {
        restoreFocus();
        return;
    }

    activePlayer()->openFile(path);
    restoreFocus();
}

void MainWindow::openFiles(const QStringList &files)
{
    QStringList missing;
    int pane = 0;

    for (const QString &file : files) {
        if (pane >= 4) {
            break;   // 只有四个窗格，多余的忽略
        }
        const QFileInfo info(file);
        if (!info.exists() || !info.isFile()) {
            missing << file;
            continue;
        }
        playerWidgets[pane]->openFile(QDir::toNativeSeparators(info.absoluteFilePath()));
        pane++;
    }

    if (pane > 0) {
        setActivePlayer(0);
    }
    if (!missing.isEmpty()) {
        QMessageBox::warning(this, "无法打开",
                             QString("以下文件不存在：\n%1").arg(missing.join("\n")));
    }
}

void MainWindow::togglePlayPause()
{
    activePlayer()->togglePause();
    updateActionState();
    restoreFocus();
}

void MainWindow::stopActive()
{
    activePlayer()->stopPlayback();
    updateActionState();
    highlightPlaylistItems();
    restoreFocus();
}

void MainWindow::playNext()
{
    activePlayer()->playNextFile();
    highlightPlaylistItems();
    restoreFocus();
}

void MainWindow::playPrevious()
{
    activePlayer()->playPreviousFile();
    highlightPlaylistItems();
    restoreFocus();
}

void MainWindow::toggleFullScreen()
{
    if (isFullScreen()) {
        showNormal();
    } else {
        showFullScreen();
    }
    restoreFocus();
}

void MainWindow::toggleMute(bool muted)
{
    activePlayer()->setMuted(muted);
    restoreFocus();
}

void MainWindow::pauseAll()
{
    for (int i = 0; i < 4; i++) {
        playerWidgets[i]->setPaused(true);
    }
    updateActionState();
    restoreFocus();
}

void MainWindow::playAll()
{
    for (int i = 0; i < 4; i++) {
        PlayerWidget *p = playerWidgets[i];
        if (p->isPlaying() || p->isPaused()) {
            p->setPaused(false);
        } else if (!p->getCurrentFile().isEmpty()) {
            p->restartFromBeginning();
        }
    }
    updateActionState();
    restoreFocus();
}

void MainWindow::stopAll()
{
    for (int i = 0; i < 4; i++) {
        playerWidgets[i]->stopPlayback();
    }
    updateActionState();
    highlightPlaylistItems();
    restoreFocus();
}

void MainWindow::toggleMuteAll(bool muted)
{
    for (int i = 0; i < 4; i++) {
        // 只作用于装载了文件的窗格，避免污染空窗格的默认音量状态
        if (playerWidgets[i]->hasFileOpened() || !playerWidgets[i]->getCurrentFile().isEmpty()) {
            playerWidgets[i]->setMuted(muted);
        }
    }
    restoreFocus();
}

void MainWindow::alignAllToStart()
{
    for (int i = 0; i < 4; i++) {
        playerWidgets[i]->restartFromBeginning();
    }
    updateActionState();
    restoreFocus();
}

void MainWindow::showAbout()
{
    QMessageBox::information(this, "快捷键说明",
        "1 / 2 / 3 / 4      切换活动播放窗口\n"
        "空格                暂停 / 继续\n"
        "M                   静音 / 取消静音\n"
        "Shift + P           全部暂停\n"
        "Ctrl + P            全部播放\n"
        "Ctrl + Shift + P    全部停止\n"
        "Ctrl + M            全部静音 / 取消\n"
        "Ctrl + Home         全部对齐到起点播放\n"
        "← / →              后退 / 前进 10 秒\n"
        "PageUp / PageDown   上一个 / 下一个文件\n"
        "Ctrl + Enter        全屏切换\n"
        "Ctrl + L            播放列表显示 / 隐藏\n"
        "Ctrl + O            打开文件\n"
        "Esc                 退出全屏，否则退出程序\n\n"
        "鼠标操作：\n"
        "进度条点击任意位置 / 拖滑块   跳转\n"
        "播放列表双击条目              在活动窗口播放\n\n"
        "也可以直接把视频文件或文件夹拖到任意窗格，\n"
        "或用命令行传入最多四个文件：QuadPlayer.exe a.mp4 b.mp4");
    restoreFocus();
}

// ---------------------------------------------------------------------------
// 播放列表
// ---------------------------------------------------------------------------

void MainWindow::onPlaylistChanged()
{
    const QStringList files = PlayerWidget::playlistFiles();

    playlistWidget->clear();
    for (const QString &file : files) {
        QListWidgetItem *item = new QListWidgetItem(QFileInfo(file).fileName(), playlistWidget);
        item->setToolTip(file);
        item->setData(Qt::UserRole, file);
    }

    if (!files.isEmpty()) {
        playlistDock->show();
    }
    highlightPlaylistItems();
}

void MainWindow::highlightPlaylistItems()
{
    if (!playlistWidget) {
        return;
    }

    // 各窗格当前在播（含暂停）的文件；已停止的窗格不算在播
    QString paneFile[4];
    for (int i = 0; i < 4; i++) {
        paneFile[i] = playerWidgets[i]->hasFileOpened()
                          ? playerWidgets[i]->getCurrentFile() : QString();
    }

    // 四个窗格各配一种低饱和底色，一眼能看出哪个窗格在播哪条
    static const QColor kPaneColors[4] = {
        QColor(0xcf, 0xe5, 0xff), QColor(0xd6, 0xf5, 0xd6),
        QColor(0xff, 0xe9, 0xc7), QColor(0xf3, 0xd6, 0xf0)
    };

    for (int row = 0; row < playlistWidget->count(); ++row) {
        QListWidgetItem *item = playlistWidget->item(row);
        const QString path = item->data(Qt::UserRole).toString();

        // 收集装载该文件的窗格号，同一文件可能被多个窗格同时装载
        QString tag;
        for (int i = 0; i < 4; i++) {
            if (!paneFile[i].isEmpty() && paneFile[i] == path) {
                tag += (tag.isEmpty() ? QString::number(i + 1) : "," + QString::number(i + 1));
            }
        }

        QFont font = item->font();
        font.setBold(!tag.isEmpty());
        item->setFont(font);

        const QString name = QFileInfo(path).fileName();
        if (tag.isEmpty()) {
            item->setBackground(QBrush());
            item->setText(name);
        } else {
            item->setBackground(kPaneColors[tag.left(1).toInt() - 1]);
            item->setText(QString("[%1] %2").arg(tag, name));
        }
    }
}

void MainWindow::onPlaylistItemDoubleClicked(QListWidgetItem *item)
{
    if (!item) {
        return;
    }
    const QString path = item->data(Qt::UserRole).toString();
    if (path.isEmpty()) {
        return;
    }

    activePlayer()->openFile(path);
    restoreFocus();
}

// ---------------------------------------------------------------------------
// 状态栏
// ---------------------------------------------------------------------------

void MainWindow::refreshStatus()
{
    if (!statusLabel) {
        return;
    }

    PlayerWidget *player = activePlayer();
    QString text = QString("活动窗口: 播放器 %1").arg(activePlayerIndex + 1);

    if (player && player->hasFileOpened()) {
        QString state = "已停止";
        if (player->isPlaying()) {
            state = "播放中";
        } else if (player->isPaused()) {
            state = "已暂停";
        }
        text += QString("    %1    %2 / %3    [%4]")
                    .arg(QFileInfo(player->getCurrentFile()).fileName(),
                         PlayerWidget::formatTime(player->getCurrentTime()),
                         PlayerWidget::formatTime(player->getDuration()),
                         state);
    } else {
        text += "    未打开文件（拖拽视频到窗格，或按 Ctrl+O）";
    }

    statusLabel->setText(text);
}

// ---------------------------------------------------------------------------
// 键盘
// ---------------------------------------------------------------------------

void MainWindow::keyPressEvent(QKeyEvent *event)
{
    // 大部分按键已由菜单 QAction 的快捷键处理，这里保留窗口级按键与兜底分支
    if ((event->key() == Qt::Key_Enter || event->key() == Qt::Key_Return) &&
        event->modifiers() == Qt::ControlModifier) {
        toggleFullScreen();
        return;
    }

    switch (event->key()) {
    case Qt::Key_1:
        activatePlayer(0);
        break;
    case Qt::Key_2:
        activatePlayer(1);
        break;
    case Qt::Key_3:
        activatePlayer(2);
        break;
    case Qt::Key_4:
        activatePlayer(3);
        break;
    case Qt::Key_Left:
        playerWidgets[activePlayerIndex]->seekBackward(10);
        break;
    case Qt::Key_Right:
        playerWidgets[activePlayerIndex]->seekForward(10);
        break;
    case Qt::Key_Space:
        togglePlayPause();
        break;
    case Qt::Key_PageUp:
        playPrevious();
        break;
    case Qt::Key_PageDown:
        playNext();
        break;
    case Qt::Key_M:
        muteAction->toggle();
        break;
    case Qt::Key_Escape:
        if (isFullScreen()) {
            showNormal();
        } else {
            close();
        }
        break;
    default:
        QMainWindow::keyPressEvent(event);
    }
}
