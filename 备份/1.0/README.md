# 栖景 · 桌面助手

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

## 恢复与兼容性

栖景仅临时隐藏 Explorer 窗口，不删除桌面文件，不改系统自动隐藏选项，也不改变最大化窗口的工作区。部分应用最大化后可能仍为任务栏保留空白。开关表示栖景的隐藏操作，关闭开关会保留系统原先隐藏的图标。

如果在任务管理器中强制结束栖景，隐藏状态可能暂时保留。重新运行同一程序会尝试恢复上次标记的窗口。如果 Explorer 无响应，先保存工作，再通过任务管理器重启 Windows 资源管理器或注销后重新登录。

目标系统为 Windows 7 及以上的 32 位和 64 位 Windows，使用标准 Explorer 桌面。程序为 x86，静态链接 C++ 运行库，PE 子系统版本 6.01。已在 Windows 11 x64 单屏环境实测。Windows 7、8/8.1、10、多屏和第三方任务栏尚未实机验证。系统更新或替换桌面外壳可能影响窗口识别。

## 本机验证

- 核对了任务栏和图标的实际可见状态，连续 8 轮单项切换通过。另验证了一键净屏、全部恢复、面板收起与唤出、重复启动、退出恢复、预先隐藏图标的保留和强制终止后重新打开。
- 检查了四组全局热键的注册，使用窗口消息测试操作响应。未做实体键盘逐键测试。
- Windows 11 构建 26200，缩放 150%。7 次热启动从创建进程到 WaitForInputIdle 返回，中位数 51.62 ms。默认状态收起面板后的工作集约 14.08 MiB，私有提交内存约 2.16 MiB，空闲 6 秒采样的 CPU 占用为 0.0%。冷启动和其他机器结果会有差异。

## 构建与参考

后续规划见 [任务栏恢复与可选顶栏设计](DESIGN.md)，包含五个开源项目的版本与许可核对、界面示意和性能验收建议。当前版本尚未加入顶栏。

安装 Visual Studio 2022 或 Build Tools 2022 的 C++ 桌面工具和 Windows SDK 后，在 64 位 Windows 上运行 `build.cmd`。界面资源直接嵌入生成的 `Qijing.exe`。

功能参考了 [ButteryTaskbar](https://github.com/CrypticButter/ButteryTaskbar) 的任务栏隐藏思路、[taskbarhider](https://github.com/thefowlj/taskbarhider/blob/main/taskbarhider.cpp) 的多任务栏识别和 [desktop-icon-toggler](https://github.com/klimek-dev/desktop-icon-toggler) 的桌面视图控制。栖景使用 [RegisterHotKey](https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-registerhotkey) 接收快捷键，仅在启用隐藏时通过 [SetWinEventHook](https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-setwineventhook) 监听 Explorer 的显示事件。
