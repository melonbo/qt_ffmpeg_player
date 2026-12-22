# QuadPlayer（FFmpeg 四窗口播放器）

基于 Qt 5 + FFmpeg 的多窗格视频播放器：一个窗口内 2×2 排列四个独立播放器，
可同时装载、播放不同视频，支持全局统一控制与播放列表管理。

## 技术栈

- Qt 5.12.0（MinGW 7.3.0 64 位），音频输出使用 Qt Multimedia（QAudioOutput）
- FFmpeg 8.0（依赖目录名为 `lib_ffmpeg-4.1.1-win64`，历史遗留命名，实际版本为 8.0）
  - 路径：`F:/share/projects/util/ffmpeg/lib_ffmpeg-4.1.1-win64`（见 `ff_basic_player.pro`）
- 解码在独立线程（`DecoderThread`），阻塞队列向 UI 线程供帧

## 构建

```powershell
$env:PATH = "D:\Qt\Qt5.12.0\5.12.0\mingw73_64\bin;D:\Qt\Qt5.12.0\Tools\mingw730_64\bin;" + $env:PATH
qmake ff_basic_player.pro
mingw32-make -f Makefile.Release
```

产物为 `release/QuadPlayer.exe`（`.pro` 中 `TARGET = QuadPlayer`）。
运行需 FFmpeg 与 Qt 的 dll 在 PATH 中（如 `lib_ffmpeg-4.1.1-win64\bin`、`Qt5.12.0\5.12.0\mingw73_64\bin`）。

> 链接时若报 `Permission denied`，通常是旧播放器进程占用 exe，先结束进程再编译。

## 功能

- **四窗格独立播放**：每个窗格独立装载文件、独立播放/暂停/静音/进度；点击窗格或按 1-4 切换活动窗口
- **装载方式**：命令行最多传入四个文件、Ctrl+O 打开、视频文件/文件夹拖拽到任意窗格、播放列表双击
- **播放列表**：右侧 dock（Ctrl+L 显示/隐藏）；正在播放的条目按窗格编号加粗着色高亮
  （`[1]`~`[4]` 前缀 + 每窗格一种底色），停止后自动取消高亮
- **全局操作**（播放菜单）：全部暂停、全部播放、全部停止、全部静音、全部对齐到起点播放（0:00）
- **进度条**：美化样式（圆角轨道 + 渐变已播段 + 圆形滑块）；支持点击任意位置跳转与拖动定位
- **静音控件**：窗格内 🔊 / 🔇 emoji 小喇叭按钮（无音量滑块），菜单/工具栏图标同步
- **音视频同步**：有声时以声卡已处理时长为音频主时钟；无声时退化为墙钟视频参考时钟；
  暂停时挂起声卡并补偿暂停期间流逝的墙钟时间
- **seek**：进度条点击/拖动、←/→ 前进后退 10 秒；seek 后重置时钟与音频缓冲

## 快捷键

| 快捷键 | 功能 |
|---|---|
| 1 / 2 / 3 / 4 | 切换活动播放窗口 |
| 空格 | 暂停 / 继续 |
| M | 静音 / 取消静音（活动窗口） |
| Shift + P | 全部暂停 |
| Ctrl + P | 全部播放 |
| Ctrl + Shift + P | 全部停止 |
| Ctrl + M | 全部静音 / 取消 |
| Ctrl + Home | 全部对齐到起点播放 |
| ← / → | 后退 / 前进 10 秒 |
| PageUp / PageDown | 上一个 / 下一个文件（以本窗格当前文件为基准） |
| Ctrl + L | 播放列表显示 / 隐藏 |
| Ctrl + O | 打开文件 |
| Ctrl + Enter | 全屏切换 |
| Esc | 退出全屏，否则退出程序 |

鼠标：进度条点击任意位置或拖滑块跳转；播放列表双击条目在活动窗口播放。
（程序内"帮助 → 快捷键说明"可查看同一份列表。）

## 代码结构

| 文件 | 职责 |
|---|---|
| `main.cpp` | 入口 |
| `mainwindow.h/.cpp` | 主窗口：菜单/工具栏/状态栏、播放列表 dock、全局操作、快捷键路由 |
| `playerwidget.h/.cpp` | 单个播放窗格：解码调度、音视频同步、时钟、进度条/静音 UI、拖拽装载 |
| `decoderthread.h/.cpp` | 解码线程：解复用/解码/重采样（swresample）、阻塞队列、seek 处理 |
| `mainwindow.ui` | 主窗口骨架（仅容器，控件多为代码构建） |

## 已知约定

- 路径比较统一经 `QDir::cleanPath()` 规范化为斜杠风格，避免 Windows 反斜杠与 QDir 斜杠不一致
- `QAudioOutput::reset()` 会使声卡进入 StoppedState：播放中 reset 后必须立即 `start()` 重启，
  暂停中则留给恢复播放时统一 `resume()/start()`
- 停止（stopPlayback）保留文件路径但释放解码上下文；"全部播放"对已停止窗格从起点重新打开
