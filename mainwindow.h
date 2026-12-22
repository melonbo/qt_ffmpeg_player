#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QKeyEvent>
#include <QIcon>
#include <QStringList>
#include "playerwidget.h"

class QAction;
class QDockWidget;
class QLabel;
class QListWidget;
class QListWidgetItem;
class QTimer;

namespace Ui {
class MainWindow;
}

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

    // 命令行传入的文件（文件关联、从资源管理器拖入），
    // 依次填到 4 个窗格，超出部分忽略
    void openFiles(const QStringList &files);

private slots:
    void onPlayerActivated(PlayerWidget *player);
    void onPlayerStateChanged(PlayerWidget *player);
    void onPlayerFileOpened(PlayerWidget *player, const QString &filePath);
    void onPlaylistChanged();
    void onPlaylistItemDoubleClicked(QListWidgetItem *item);

    void openFile();
    void togglePlayPause();
    void stopActive();
    void playNext();
    void playPrevious();
    void toggleFullScreen();
    void toggleMute(bool muted);
    void pauseAll();
    void playAll();
    void stopAll();
    void toggleMuteAll(bool muted);
    void alignAllToStart();
    void showAbout();
    void refreshStatus();

private:
    Ui::MainWindow *ui;

    PlayerWidget *playerWidgets[4];
    int activePlayerIndex;

    QDockWidget *playlistDock;
    QListWidget *playlistWidget;
    QLabel *statusLabel;
    QTimer *statusTimer;

    QAction *openAction;
    QAction *playPauseAction;
    QAction *stopAction;
    QAction *prevAction;
    QAction *nextAction;
    QAction *fullScreenAction;
    QAction *muteAction;
    QAction *pauseAllAction;
    QAction *playAllAction;
    QAction *stopAllAction;
    QAction *muteAllAction;
    QAction *alignAllAction;
    QAction *playerActions[4];

    // 静音状态图标，🔊 有声 / 🔇 静音，由 emoji 渲染而来
    QIcon soundOnIcon;
    QIcon soundOffIcon;

    void buildPlaylistDock();
    void buildMenus();
    void buildToolBar();
    void buildStatusBar();

    void setActivePlayer(int index);
    void activatePlayer(int index);
    PlayerWidget *activePlayer() const;
    void updateActionState();
    void highlightPlaylistItems();
    void restoreFocus();

protected:
    void keyPressEvent(QKeyEvent *event) override;
};

#endif // MAINWINDOW_H
