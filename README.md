# 银狼·3D ｜ Silver Wolf for Codex

[![代码许可 MIT](https://img.shields.io/badge/Code-MIT-24734d)](LICENSE)　[银狼角色素材另行说明](ASSETS_NOTICE.md)

在 Windows 桌面上陪你写代码。任务运行时，银狼展开全息终端打字。等你确认时，她会举手提醒。多个任务同时运行时，每完成一个就庆祝一次，然后继续工作。

**[下载安装器 · Windows x64](https://github.com/Sun-Lebs-For-DeepOM/SilverWolf-Codex-Pet/releases/latest/download/SilverWolf-Setup-x64.exe)**　·　[所有版本和校验值](https://github.com/Sun-Lebs-For-DeepOM/SilverWolf-Codex-Pet/releases)　·　[问题反馈](https://github.com/Sun-Lebs-For-DeepOM/SilverWolf-Codex-Pet/issues)

| 动作一览 | 多角度预览 |
| :---: | :---: |
| ![原生图集动作演示](docs/motion.gif) | ![转身演示](docs/look.gif) |

## 开始使用

支持 Windows x64，需要带自定义宠物功能的 Codex 桌面端。实时渲染需要 Direct3D 11，安装器使用 .NET Framework 4.x。项目由社区独立开发，与 OpenAI、米哈游无官方关联。

1. 打开一次 Codex，确认设置里有宠物页面。下载上方安装器，核对发布页的 SHA-256。安装器和辅助程序均未签名。请遵循系统的安全提示。
2. 运行安装器。它会先查找 CODEX_HOME，默认使用 %USERPROFILE%\.codex。若数据在其他位置，请浏览到 **pets 的上级目录**。按需勾选登录启动，点击「安装并启动」。
3. 打开 **Codex → 设置 → 宠物**，刷新，选中并显示 **银狼·3D**。移开鼠标，查看托盘状态是否为「实时渲染中」。发起一条新任务试试。

安装器仅为当前用户安装。已有同名宠物且文件完全相同时会复用，内容不同时会停止。升级前先退出旧程序并用旧版安装器卸载。手动安装的旧版请先移走不同的同名资源，避免同时启动两个版本。

## 操作与提醒

| 操作或状态 | 效果 |
| --- | --- |
| 鼠标靠近、拖动或点击 | 暂时交还 Codex 原生交互，移开后恢复实时画面 |
| 按住 Shift 再靠近，用左键或右键拖动 | 自由旋转模型，Shift 加中键回正 |
| 双击托盘图标 | 暂停或恢复实时联动 |
| 任务运行 | 每轮 4.55 秒，两段连击共 16 次落键 |
| 多个任务结束 | 逐个庆祝，失败时跌坐，手动中断跳过失败动作 |
| 等待确认 | 保留感叹号，每 20 秒挥手。回到 Codex 作答 |
| 隐藏或切换宠物 | 释放实时渲染资源，暂停任务监听 |

![左侧为早期版本，右侧为当前打字节奏](docs/typing-comparison.gif)

左侧为早期版本，右侧为当前实时动作。上方表格里的动图展示原生备用动画。

## 两种运行方式

**实时模式**使用独立的 WolfHybrid.exe。它通过 Windows 辅助功能识别桌宠，暂时裁剪原生窗口的角色区域，在同一位置绘制实时模型。第二个同名进程负责在主程序意外退出后恢复显示。程序不修改 Codex 安装文件。

**只用原生动画**可下载 [原生资源包](https://github.com/Sun-Lebs-For-DeepOM/SilverWolf-Codex-Pet/releases/latest/download/SilverWolf-Native.zip)，将其中的 silverwolf-3d 文件夹放到 Codex 数据目录下的 pets 中，再刷新选择。无需运行 EXE。动画由客户端控制，自由旋转、实时头发物理和每 20 秒提醒仅在实时模式下可用。

## 隐私、资源与兼容性

- 实时联动在本机只读查询 thread_history_1.sqlite 和 state_5.sqlite。为识别待回复问题，SQLite 会检查消息 JSON 中的提问字段、回复标记与编号。程序不保存问答正文，不向外发送任务数据，也不会替你批准操作。
- 程序目录为 %LOCALAPPDATA%\SilverWolf-Codex-Pet。codex-home.txt 保存所选目录，runtime.txt 保存本地运行状态。请勿公开上传个人数据库、目录配置或聊天记录。
- 开发机上，采用同一渲染器的 1.4.1 版在 204 × 222 像素、工作动画运行时，主进程工作集一次采样约 132 MiB。该数字不含 Codex 和恢复进程。实际占用随显卡驱动、尺寸和动作变化。
- 联动依赖客户端的窗口结构、辅助功能标签和本地数据库格式。版本更新或界面语言变化可能影响识别。短暂审批可能漏报。以 Codex 界面提示为准。

## 排查与卸载

- **找不到宠物**　确认所选目录下有 pets\silverwolf-3d\pet.json 和 silverwolf-3d.webp，再刷新。
- **只有原生动画**　确认系统动画已开启、名称包含「·3D」、鼠标已移开。查看 runtime.txt，renderer=1 表示已启动实时渲染，covered=1 表示正覆盖显示。退出后若显示异常，可隐藏再显示宠物。
- **任务无响应**　检查 db_ready=1 和 questions_ready=1。检查安装时的数据目录是否与当前 Codex 一致。程序不会跨目录猜测账号。
- **重新启动或卸载**　重新运行同版安装器。卸载前从托盘退出并切换到其他宠物，再点「卸载」。安装前已存在的相同宠物资源会保留。

## 构建与测试

在 Windows x64 上准备 PowerShell 7、MinGW-w64（g++、windres 和 Windows SDK 兼容头文件）以及系统 .NET Framework 4.x 编译器。

~~~powershell
./build.ps1 -Test
~~~

输出在 out 目录。完整测试需要可用的 Direct3D 设备，使用独立测试窗口。无显示环境使用 ./build.ps1 -Test -Headless 检查编译、任务状态与安装流程。仓库包含运行时代码、安装器、预编译模型和着色器、原生图集。

## 开源许可与角色素材

本项目的程序代码和构建脚本采用 [MIT 许可证](LICENSE)。可以复用、修改、分发和商用代码，分发时请保留版权声明和许可文本。

银狼·3D 是基于《崩坏：星穹铁道》角色的非官方同人作品。角色模型、贴图、图标、动画图集和演示画面不在 MIT 许可范围内。详见[素材来源与授权范围](ASSETS_NOTICE.md)。

## 版本记录

- **1.5.0**　首次公开发布。新增独立安装器、可选登录启动、安全卸载、自定义目录和 Windows 自动化测试。
- **1.4.1**　调整打字连击和肩腕回弹，保留多任务提醒与原生动画切换。
