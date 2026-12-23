# 栖景设计提案 · 任务栏恢复与可选顶栏

本页存档 1.0 之后的原始设计提案。1.1 已实现任务栏独立重试和可选顶栏，配色改为黑白玻璃。界面、使用方法和实际验证范围见 [README](README.md)。下文的旧版分析、蓝绿示意图和验收目标保留供对照。

**先保证用户能找回任务栏，再增加一个可选的鼠标入口。** 保留 Win32 单进程、x86 静态链接、无管理员权限、无联网和默认零轮询。普通隐藏模式继续保留用户的系统自动隐藏设置和工作区。新增顶栏仅在用户明确选择后预留顶部空间。

## 一、五个项目分别值得借鉴什么

| 项目与许可 | 系统范围和容易混淆的限制 | 落到栖景的选择 |
| --- | --- | --- |
| YASB · [MIT](https://github.com/amnweb/yasb/blob/v2.1.0/LICENSE) | [2.1.0 安装说明](https://github.com/amnweb/yasb/blob/v2.1.0/docs/Installation.md)列出 Win10/11，默认图标字体在 Win10 需另装。[3 开发版安装说明](https://github.com/amnweb/yasb/blob/e01ca820f74fd8efc70150141b37e8f3f53c2818/docs/Installation.md)以 Win11 为目标，Win10 未测试，栏和弹窗模糊要求 Win11。 | 采用[左中右布局、主屏选择、全屏避让](https://github.com/amnweb/yasb/blob/v2.1.0/docs/Configuration.md#L138-L152)。用栖景已有图标和 GDI 绘制，省去 Python、Qt、额外字体与布局解析器。 |
| Seelen UI · [AGPL v3](https://github.com/eythaann/Seelen-UI/blob/v2.8.13/LICENSE) | [2.8.13](https://github.com/eythaann/Seelen-UI/blob/v2.8.13/README.md#L209-L212)面向 Win10/11，需要 Edge 和 WebView 运行时。[Appx 清单](https://github.com/eythaann/Seelen-UI/blob/v2.8.13/src/templates/AppxManifest.xml#L58)最低构建 17763（1809），该数字只约束此包，不能保证每个组件都能运行。 | 借鉴[记录隐藏归属、取消过期操作](https://github.com/eythaann/Seelen-UI/blob/v2.8.13/src/service/modules/taskbar/application/mod.rs#L28-L116)。[其 Windows 实现](https://github.com/eythaann/Seelen-UI/blob/v2.8.13/src/service/modules/taskbar/application/windows.rs#L38-L85)会切换系统自动隐藏，源码还记录了重复设置引发重显的问题。栖景保留窗口级操作，不引入 Dock、服务和外壳注入。 |
| Windhawk · [框架 GPL v3](https://github.com/ramensoftware/windhawk/blob/v1.7.3/LICENSE) | [维护者曾说明旧版支持 Win7+](https://github.com/ramensoftware/windhawk/discussions/120)。[1.7.3](https://github.com/ramensoftware/windhawk/releases/tag/v1.7.3)属于旧版系列，未据此推断每个模组都支持 Win7。[2.0.0-beta.1 变更说明](https://github.com/ramensoftware/windhawk/releases/tag/2.0.0-beta.1)明确仅支持 Win10+ 的 x64/ARM64 系统，仍可处理 32 位进程。 | 借鉴[启用、配置变化、停用和清理](https://github.com/ramensoftware/windhawk/blob/v1.7.3/src/windhawk/engine/mod.cpp#L1098-L1189)。顶栏关闭就释放资源。诸如 [Windows 11 Taskbar Styler](https://github.com/ramensoftware/windhawk-mods/blob/main/mods/windows-11-taskbar-styler.wh.cpp) 的目标系统、架构与许可需独立核对。栖景不载入模组。 |
| TranslucentTB · [GPL v3](https://github.com/TranslucentTB/TranslucentTB/blob/2026.4/LICENSE.md) | [2026.4 包清单](https://github.com/TranslucentTB/TranslucentTB/blob/2026.4/AppPackage/Package.appxmanifest#L17)最低 18362（Win10 1903）。[说明](https://github.com/TranslucentTB/TranslucentTB/blob/2026.4/README.md)限定便携 ZIP 为 Win11，传统 Blur 仅 Win10 和 Win11 构建 22000。不能将 Blur 的限制套到 Acrylic。 | 借鉴[收到 TaskbarCreated 时重建状态](https://github.com/TranslucentTB/TranslucentTB/blob/2026.4/TranslucentTB/taskbar/taskbarattributeworker.cpp#L357-L360)和[显示事件订阅](https://github.com/TranslucentTB/TranslucentTB/blob/2026.4/TranslucentTB/taskbar/taskbarattributeworker.cpp#L1254)。保留原生任务栏样式，集中美化自己的窗口。 |
| Rainmeter · [GPL v2](https://github.com/rainmeter/rainmeter/blob/v5.0.1.5402/LICENSE) | [5.0 系列](https://www.rainmeter.net/)需要 Win11 或 64 位 Win10 1903+。[4.5.28](https://www.rainmeter.net/legacy/)覆盖安装 Platform Update 的 Win7 SP1、Win8、8.1、10，含 32 位。 | 借鉴[数据采集和显示分开控制更新频率](https://github.com/rainmeter/rainmeter/blob/v5.0.1.5402/Library/Skin.cpp#L3484-L3507)。时钟按分钟刷新，其他内容按事件刷新。无需皮肤引擎、脚本或硬件采集插件。 |

本次只提取交互和工程思路，图示使用栖景原有色彩重新绘制。未复制上游实现、主题、字体或图标。未来若要直接使用文件，先按具体版本、文件和依赖核对授权及分发义务。YASB 的许可文件含两段 MIT 声明，应保留适用的完整声明。框架许可不能代替单个模组或皮肤的授权。

## 二、先修复恢复路径

[desktop.h](desktop.h) 已用窗口属性标记栖景隐藏的窗口，退出和下次启动只恢复带标记的窗口。保留这个机制。它不能保证强制终止时立即恢复，窗口销毁后标记也随之消失。重新连接 Explorer 时须重新识别窗口。

| 现有路径 | 建议改动 | 验收方法 |
| --- | --- | --- |
| [main.cpp](main.cpp) 的 `TaskbarCreated` 只等 850 ms，`WM_TIMER` 不分 ID。桌面或任务栏尚未建好时，`desktop::set` 会清空两项。 | 区分恢复和时钟定时器。收到重建事件后保留两个开关的目标，分别检查托盘、任务栏、图标。可先尝试一次，再间隔 250、750、2000 ms 有限重试。每次只补未完成项。恢复、退出或更新的请求到来时取消过期动作。 | 模拟任务栏先就绪、图标晚 2 秒。已成功项不闪回。重试中点恢复，等待 5 秒不应再次隐藏。超时只提示失败项，停止重试。 |
| `desktop::set` 未检查监听是否成功，`shown` 忽略隐藏失败。当前开关只反映请求。 | 分开记录用户请求和最近确认的结果。监听失败时显示“仅本次隐藏”，保留手动恢复。窗口缺失时显示“等待资源管理器”，不把成功项一起复位。退出恢复失败需提示重新打开程序的办法。 | 模拟监听失败、单个窗口不可用，检查提示、标记和可重试行为。原本隐藏的图标不得因任务栏操作被显示。 |
| `isBar` 用同线程顶层 Button 识别 Win7 开始按钮。多屏会遇到多个任务栏句柄。 | 保留主副任务栏的 Explorer 进程校验。Win7 独立开始按钮还要校验与任务栏的几何位置，无法确认时跳过。显示器变化后重新枚举。 | 在 Win7 上分别验证底部、左右停靠和开始按钮。Win10/11 验证副屏热插拔，检查其他窗口和用户自动隐藏设置不受影响。 |
| 面板收起且任务栏被隐藏时，托盘不可点击。 | 保留 F11 组合键和再次启动唤出面板。若唤出键和恢复相关快捷键都不可用，收起前明确告知再次启动的方法。 | 注册冲突时仍能用鼠标或 Win + R 打开同一实例并恢复。 |

这里的有限重试只针对外壳重建等暂时性故障。正常空闲时仍由 Explorer 进程范围的 `EVENT_OBJECT_SHOW` 事件驱动。

## 三、可选顶栏的交互和配置

![栖景常规顶栏、窄屏与净屏示意](topbar-design.png)

在 [panel.h](panel.h) 现有两行开关下加一行“隐藏任务栏时显示顶栏”，默认关。说明文字为“在主屏顶部预留一行，净屏时自动收起”。沿用深蓝背景、薄荷绿操作按钮和中文标签。第一版只在当前会话记住选项，不写注册表或配置文件，重启后不会自动隐藏桌面。

- **触发条件**为用户已开启顶栏、任务栏由栖景成功隐藏、当前不处于净屏。沿用现有“两个开关都打开即净屏”的约定。因此用 F8 和 F9 组合进入净屏也收起顶栏。
- **左侧**打开已有面板。**中间**显示本地日期和 24 小时时钟。**右侧**点击“恢复任务栏”复用原有恢复逻辑，明确将任务栏目标设为显示，保留图标状态。重复点击仍为恢复。快捷键冲突时不显示无效提示。
- **空间不足**按顺序隐藏快捷键、状态文字、日期、时间。始终优先保留面板入口和恢复按钮。按实测文字宽度布局，逻辑高度从 40 像素起，随字体和 DPI 调整。恢复项须支持键盘操作。
- **净屏和退出**都撤销顶栏占位并停止时钟。全屏临时遮盖时将顶栏放到底层，暂停时钟，退出全屏后只在仍满足触发条件时恢复。
- **预留空间**通过系统 AppBar 协商。注册后依次查询和提交顶部矩形，收到位置变更时重算，关闭时注销。若无法注册或空间不足，取消本次占位、提示原因并保留面板入口。不得强制覆盖其他栏或直接写系统工作区。顶部占位不会消除系统任务栏可能在底部留下的空白。

### Win7 基线与功能降级

| 能力 | 已核实的版本边界和处理方式 |
| --- | --- |
| 隐藏、监听与快捷键 | [SetWindowPos](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setwindowpos)、[SetWinEventHook](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setwineventhook)、[RegisterHotKey](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerhotkey) 均覆盖 Win7。Explorer 窗口类与层级仍需实测。无法确认目标时停止该项，避免按标题猜测。 |
| 原生顶栏与时钟 | [SHAppBarMessage](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/nf-shellapi-shappbarmessage) 从 XP 起可用，[SetTimer](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-settimer) 覆盖 Win7。遵循[桌面工具栏的全屏与位置通知](https://learn.microsoft.com/en-us/windows/win32/shell/application-desktop-toolbars)。常规最大化和真正全屏分别测试。 |
| 缩放 | Win7/8 使用现有系统 DPI。Win8.1 起可在启用每显示器 DPI 感知后处理 [WM_DPICHANGED](https://learn.microsoft.com/en-us/windows/win32/hidpi/wm-dpichanged)。[GetDpiForWindow](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getdpiforwindow) 从 Win10 1607 起可用，若采用则动态查询，失败时退回系统 DPI。 |
| 透明与玻璃 | 首版统一使用不透明 GDI。若后续需要整体透明，[分层顶层窗口](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setlayeredwindowattributes) 可覆盖 Win7，但文字会一起变淡。[旧 DWM 模糊](https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/nf-dwmapi-dwmenableblurbehindwindow) 在 Win8 起失去原效果，[系统背景材质](https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/ne-dwmapi-dwm_systembackdrop_type) 要求 Win11 构建 22621+。仅考虑用于自有窗口，不支持、高对比度或调用失败时回到纯色。 |

### 如何证明仍然轻量

1. **启动**。顶栏关闭时不创建其窗口、不注册 AppBar、不启动时钟。主面板沿用现有消息循环。时钟显示时按下一分钟边界安排一次更新，系统时间调整和休眠唤醒后重新对时。只重绘变化区域。
2. **测量**。现版同机基线见 [README](README.md)，7 次热启动中位数 51.62 ms，面板收起后工作集 14.08 MiB、私有提交 2.16 MiB。旧的 6 秒空闲采样仅作参考。后续在同一主机、同一缩放下比较旧版和候选版，各做 3 组、每组 7 次热启动，沿用 WaitForInputIdle 口径，另记首次绘制耗时和冷启动。
3. **建议验收线**。默认关闭时热启动中位数回退不超过 10%，私有提交增量不超过 0.5 MiB。单独对比仅隐藏任务栏和隐藏后启用顶栏两种状态，各采样 5 分钟，记录 CPU 时间、工作集、私有提交与唤醒次数。顶栏开启时私有提交增量目标不超过 2 MiB，静止时无每秒刷新。连续开关 100 次后，检查 GDI/USER 句柄、定时器和顶部占位无累积。以上为待测目标。
4. **兼容性**。核对最终 PE x86、子系统 6.01 和静态导入。实机或虚拟机覆盖 Win7 x86/x64（含未安装 Platform Update 的环境）、Win8/8.1、Win10、Win11，重点测试原生自动隐藏开关、初始隐藏图标、Explorer 重启、全屏视频和混合 DPI。旧系统缺少验证时继续标注“目标支持，尚未实测”。
