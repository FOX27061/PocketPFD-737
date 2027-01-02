# PocketPFD 737

**简体中文** · [English](README.en.md) · [Download English installer](https://github.com/FOX27061/PocketPFD-737/releases/download/v4.2.0/PocketPFD-Setup-EN.exe)

把 X-Plane 12 里 **Zibo 737 / LevelUp 737** 的真实仪表画面送到手机和平板。电脑端安装一个 Windows x64 插件，移动端用浏览器扫码打开，默认显示机长 PFD 和 ND。

**Windows x64 · X-Plane 12 · v4.2.0**　[下载 Windows 安装器](https://github.com/FOX27061/PocketPFD-737/releases/download/v4.2.0/PocketPFD-Setup.exe)　·　[完整安装包](https://github.com/FOX27061/PocketPFD-737/releases/download/v4.2.0/PocketPFD-737-v4.2.0-Win64.zip)　·　[所有下载](https://github.com/FOX27061/PocketPFD-737/releases/tag/v4.2.0)　·　[快速开始](docs/README-快速开始.txt)　·　[构建和测试](Source/BUILD.md)

## 安装和连接

1. 在本仓库的 **Releases** 下载 `PocketPFD-Setup.exe`。退出模拟器，运行安装器，选择包含 `X-Plane.exe` 的文件夹，点“安装插件”。升级步骤相同。
2. 启动 X-Plane 12，加载 Zibo 737 或 LevelUp 737，确认仪表已经通电。
3. 手机与电脑接入同一可信局域网。在模拟器里选择 **Plugins → PocketPFD 737 → Connect phone / tablet (QR)**，用手机相机扫码并在浏览器中打开。
4. 轻触仪表申请全屏，再点一下唤出工具栏。工具栏静置约 3 秒自动收起，画面继续刷新。浏览器不允许全屏时可尝试“添加到主屏幕”。

手动安装可下载 `PocketPFD-737-v4.2.0-Win64.zip`，仅将其中的 `PocketPFD` 文件夹复制到 `Resources\plugins`。正确位置为 `Resources\plugins\PocketPFD\win_x64\PocketPFD.xpl`。卸载时退出模拟器，移走这个插件文件夹。请将测试程序和安卓助手留在模拟器外。

## 在设备上操作

| 要做什么 | 操作方式 |
| --- | --- |
| 同时看多块仪表 | 在“选屏”中从 27 个原画区域里选取。可组合机长和副驾 PFD、ND、上下 DU、左右 CDU、EFB、备用仪表、无线电等。 |
| 改变布局 | 在“调整排布”中排序、设置列数或上下翻转。每台设备独立保存布局。 |
| 控制 FMC | 打开 FMC，选择左或右 CDU，按原画两边的选行键和下方的 737 风格键盘。每侧 69 键。 |
| 控制 MCP | 在 MCP 中点按或拨动 F/D、A/T、DISENGAGE 开关。点 − / + 微调，按住连续调整。数字窗取自机模，开关和指示灯跟随机模反馈。 |
| 操作机载平板 | 选“EFB 单屏”、“PFD + EFB”或在自选布局加入“机载平板 EFB”。直接点按原生 EFB，左右滑动翻页，长按叫出工具栏。 |
| 使用 AviTab 地图 | 进入 AVITAB → MAP 后滑动平移，长按调出缩放和居中键。需要 AviTab 提供相应命令，第三方应用内不支持任意位置点按或文字输入。 |
| 切换到机外 | 在插件菜单选择 Live view 下的 Chase、Left wing、Right wing、Front 或 Orbit。用 Return to cockpit 回驾驶舱。 |

### 数据线连接

- **安卓 USB 网络共享**　使用数据线连接电脑，打开手机的 USB 网络共享。在插件菜单选择 **Connect by USB cable (QR)** 并扫码。此方式无需 USB 调试。
- **iPhone 或蜂窝版 iPad**　若设备与套餐支持，开启个人热点，按系统提示信任电脑，选择相同的 USB 菜单。Windows 可能需要 Apple 设备驱动。Wi-Fi 版 iPad 请使用局域网。
- **安卓无 USB 共享选项**　可选用 `PocketPFD-Android-USB.exe` 和 [Google Android SDK Platform-Tools](https://developer.android.com/tools/releases/platform-tools)。只向可信电脑授权 USB 调试，连接一台设备，手动选择 `adb.exe`。保持助手窗口打开，在安卓浏览器输入窗口显示的本地地址。结束时先点“确定”撤销转发，再拔线。

USB 已测试网卡识别与转发参数。尚未连接实体手机验证整条链路，设备驱动与系统版本可能影响可用性。

### 画面、清晰度和帧率

插件直接读取机模面板绘制的像素，通过无损 PNG 传输有变化的区域。仪表外框、座舱玻璃反光和透视效果不属于这层画面。全屏放大无法增加原始细节。

在测试的 Zibo 标准版、Zibo 4K 和 LevelUp 上，机长 PFD 为 **496 × 498** 像素，ND 为 **480 × 488** 像素，仪表贴图为 2048 × 2048。大平板上并排显示 PFD 和 ND，能减少放大造成的模糊。其他机模版本可能使用不同的贴图布局。

**Capture** 可设置 Auto、60、30 或 20 帧上限。实际更新率受模拟器帧率、画面变化、设备性能和网络限制。卡顿时可减少同时显示的区域或降到 30 帧。静止画面不会反复传送。

**Live outside** 可在原生追踪或环绕视角停止刷新时切换到可取图的机外视角。塔台、自由相机、VR 或其他插件独占相机时，X-Plane 可能停止绘制面板。页面会显示暂停并锁定控制，请切至插件的 Live view 或回驾驶舱。

### 连接与隐私

- 仅在可信网络使用。服务在 TCP 7371–7379 中选择可用端口，使用未加密的 HTTP。不要映射到公网。
- 局域网直接输入地址可查看仪表。控制需要本次会话的配对二维码，电脑本机的回环地址可直接操作。二维码和配对链接请勿公开。
- 工具栏显示只读时请重新扫码。多网卡环境可选 **Next address / refresh**。选择 **Stop sharing** 会断开连接并注销配对。重新共享或重启后要重新扫码。
- 安装器和助手未做代码签名。下载后可在 PowerShell 运行 `Get-FileHash .\PocketPFD-Setup.exe -Algorithm SHA256`，与同一版本的 `SHA256SUMS.txt` 核对。

## 开发与依赖

[构建说明与测试命令](Source/BUILD.md) 包含 Windows 构建环境、面板坐标、渲染、命令和测试方式。发布包使用 Zig 0.14.1 和 X-Plane SDK 4.3。机模、X-Plane SDK、测试截图和 Android Platform-Tools 需要自行准备。详见[第三方许可](PocketPFD/ThirdParty.txt)。

构建完成后，在 Git 仓库根目录运行 `python .\tools\package.py --build .\Source\bin`，将安装包和 SHA-256 校验文件输出至 `dist`。如果使用其他编译目录，请相应替换 `--build` 的值。

本项目独立开发，仅供模拟飞行使用。
