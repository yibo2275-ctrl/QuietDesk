# 栖景 1.1 · 桌面助手

双击 **Qijing.exe** 打开面板。只需这一个文件，无需安装、联网或管理员权限。启动时默认保留当前桌面，不添加自启动项。

![栖景界面](preview.png)

| 快捷键 | 操作 |
| --- | --- |
| Ctrl + Alt + F8 | 隐藏或恢复任务栏 |
| Ctrl + Alt + F9 | 隐藏或恢复桌面图标 |
| Ctrl + Alt + F10 | 同时隐藏两项，再按一次全部恢复 |
| Ctrl + Alt + F11 | 收起或唤出控制面板 |

- 想只留下壁纸，可以在面板收起后按 Ctrl + Alt + F10。已打开的应用窗口不受影响。
- 点击右上角的减号或按 Esc 收起面板，开关继续生效。任务栏可见时也能右键单击托盘图标操作。
- 点击「全部恢复」可撤销本程序的隐藏操作。点右上角 × 或按 Alt + F4 会恢复并退出。
- 如果快捷键被其他软件占用，面板会显示「快捷键冲突」。再次双击程序即可唤出面板。也可按 Win + R 输入 `G:\项目\Windows桌面美化\Qijing.exe` 并回车。

## 可选顶栏

打开「隐藏任务栏时显示顶栏」，再按 **Ctrl + Alt + F8**。顶栏会在主屏顶部显示日期、星期和时间。点击左侧「栖景」打开面板，点击右侧「恢复任务栏」只恢复任务栏。关闭顶栏开关可以在保留任务栏隐藏状态的同时释放顶部空间。

![顶栏实测](topbar.png)

- 默认关闭，仅本次运行有效。也可从托盘右键菜单开启。时钟按分钟更新，窄屏优先保留面板入口和恢复按钮。
- 当任务栏和桌面图标均由栖景设为隐藏时，程序进入净屏模式，同时撤下顶栏。按 Ctrl + Alt + F10 可退出净屏。
- 顶栏通过 Windows AppBar 在主屏预留约 40 个逻辑像素。关闭顶栏、净屏或退出会释放占位。收到全屏通知时，顶栏会退到下层并暂停时钟。
- 若顶栏暂时无法注册，栖景会有限重试。仍未成功时可在面板关闭再打开顶栏开关。面板显示「仅本次隐藏」时，表示未能监听资源管理器后续的显示事件。

## 恢复与兼容性

栖景仅临时隐藏 Explorer 窗口，不删除桌面文件，不改系统自动隐藏选项，顶栏关闭时不调整工作区。部分应用最大化后可能仍为任务栏保留空白。开关表示栖景的隐藏操作，关闭开关会保留系统原先隐藏的图标。

资源管理器重建后，程序会分别核对任务栏和图标，失败时按 250、750、2000 毫秒的间隔重试。新操作覆盖旧请求。

如果在任务管理器中强制结束栖景，隐藏状态可能暂时保留。重新运行同一程序会尝试恢复上次标记的窗口。如果 Explorer 无响应，先保存工作，再通过任务管理器重启 Windows 资源管理器或注销后重新登录。

目标系统为 Windows 7 及以上的 32 位和 64 位 Windows，使用标准 Explorer 桌面。程序为 x86，静态链接 C++ 运行库，PE 子系统版本 6.01。已在 Windows 11 x64 单屏环境实测。Windows 7、8/8.1、10、多屏和第三方任务栏尚未实机验证。系统更新或替换桌面外壳可能影响窗口识别。

面板和顶栏采用黑白玻璃风格。Windows 11 构建 22621 及以上会尝试启用[系统背景材质](https://learn.microsoft.com/windows/win32/api/dwmapi/ne-dwmapi-dwm_systembackdrop_type)，实际效果取决于系统设置。旧系统或材质不可用时使用不透明灰阶渐变。高对比度模式下停用背景纹理。

## 本机验证

Windows 11 x64 构建 26200，单屏 2560 × 1440，缩放 150%。程序 225,792 字节（220.5 KiB）。从创建进程到 WaitForInputIdle 返回，1.0 与 1.1 各测三组、每组七次，同机中位数分别为 51.59 ms、54.13 ms。该指标不代表冷启动或首帧时间。

| 面板收起后的状态 | 工作集 | 私有提交 | 空闲 CPU |
| --- | --- | --- | --- |
| 默认 | 14.24 MiB | 2.19 MiB | 0.0% |
| 仅隐藏任务栏 | 14.24 MiB | 2.19 MiB | 0.0% |
| 隐藏任务栏并开启顶栏 | 14.46 MiB | 2.19 MiB | 0.0% |

每种状态空闲采样 12 秒，结果按一位小数显示。短时采样不能代表长期运行或跨分钟刷新时的开销。

- 实际核对任务栏和桌面图标可见性、顶栏鼠标与键盘恢复、图标预隐藏、单实例、正常退出、强制终止后重新打开。顶栏占位时工作区顶部从 0 变为 60 物理像素，关闭后恢复到 0。
- 验证四组快捷键注册，使用窗口消息触发操作。全屏、显示变化和资源管理器重建通过消息模拟，未强制重启用户的 Explorer，未实测独占全屏游戏。
- [隔离回归测试](tests/check.cpp)使用模拟外壳和 AppBar 位置，验证图标延迟就绪、取消过期请求、顶栏注册失败重试和 100 次开关。两轮测试的 GDI 句柄均保持 7，USER 句柄分别保持 16 和 18。

## 构建与参考

[原设计与上游项目核对](DESIGN.md)记录开源许可、技术选择和兼容性边界。最终界面以本页实测图为准。原版程序与源文件保留在 `备份\1.0`。

安装 Visual Studio 2022 或 Build Tools 2022 的 C++ 桌面工具和 Windows SDK 后，在 64 位 Windows 上运行 `build.cmd`。界面资源直接嵌入生成的 `Qijing.exe`。可在 VS 2022 x86 开发者命令提示符中运行以下命令复测。

```bat
cl /nologo /std:c++17 /utf-8 /W4 /O1 /MT /Fo:build\check.obj tests\check.cpp build\app.res user32.lib gdi32.lib shell32.lib dwmapi.lib /link /SUBSYSTEM:CONSOLE /OUT:build\check.exe
build\check.exe
```

功能参考了 [ButteryTaskbar](https://github.com/CrypticButter/ButteryTaskbar) 的任务栏隐藏思路、[taskbarhider](https://github.com/thefowlj/taskbarhider/blob/main/taskbarhider.cpp) 的多任务栏识别和 [desktop-icon-toggler](https://github.com/klimek-dev/desktop-icon-toggler) 的桌面视图控制。栖景使用 [RegisterHotKey](https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-registerhotkey) 接收快捷键，仅在启用隐藏时通过 [SetWinEventHook](https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-setwineventhook) 监听 Explorer 的显示事件。
