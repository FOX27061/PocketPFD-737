PocketPFD 737 v4.2.0　|　Windows x64　|　X-Plane 12　|　Zibo 与 LevelUp

1. 安装
   退出模拟器。运行 PocketPFD-Setup.exe，确认 X-Plane.exe 所在目录，点“安装插件”。
   手动安装可将压缩包里的 PocketPFD 文件夹复制到 Resources\plugins。
   正确文件为 Resources\plugins\PocketPFD\win_x64\PocketPFD.xpl。
   Source、测试文件和独立的 Android USB 助手留在游戏目录之外。

2. 连接与配对
   加载 Zibo 或 LevelUp 737，打开游戏顶部的 Plugins → PocketPFD 737。
   Wi-Fi　手机与电脑连同一可信网络，选 Connect phone / tablet (QR) 并扫码。
   USB　用可传数据的线接入电脑。安卓开启 USB 网络共享，iPhone 或蜂窝版 iPad
        开启个人热点，按系统提示信任电脑。选 Connect by USB cable (QR) 并扫码。
        Windows 连接 Apple 设备可能需要 Apple 设备应用或 iTunes。
   若显示 WAITING FOR USB，请检查驱动和手机开关。多网卡可用 Next address / refresh。
   只输入局域网网址可看画面。需要操作时，请用手机浏览器打开模拟器的配对码。
   重启游戏或重新共享后，请重新扫码。电脑本机 127.0.0.1 链接可直接操作。

3. 安卓免热点直连（可选）
   仅当安卓没有 USB 网络共享时才需要此工具，例如部分 Wi-Fi 版安卓平板。
   准备 Google 官方 Android SDK Platform-Tools，在安卓设备上开启 USB 调试，
   只授权可信电脑。连接一台设备，运行 PocketPFD-Android-USB.exe，手选 adb.exe。
   保持助手窗口打开，在手机浏览器输入窗口给出的 http://127.0.0.1:端口/。
   用完先点“确定”撤销端口转发，再拔线。一般的 USB 共享和 Wi-Fi 不需要调试。
   仅充电线无法传输。Wi-Fi 版 iPad 请用局域网连接。

4. 屏幕与操作
   初始显示机长 PFD + ND。轻触进入全屏。再轻触唤出工具栏，静置 3 秒自动收起。
   选屏 → EFB 单屏、PFD + EFB，或自己组合原画。调整排布可排序、锁定列数或上下翻转。
   EFB　选“机载平板 EFB”后直接点原画，支持单屏和组合。左右滑动可翻页，
        长按可叫出工具栏。灰色、停用或被数字键盘遮住的区域不发送命令。
        机模原生 EFB 可直接操作。进入 AVITAB → MAP 后，滑动可平移，
        长按调出 − / + 缩放和 CTR 居中键。按 HOME 返回。仅当 AviTab 插件提供
        对应命令时可用。第三方应用内不支持任意位置点按或文字输入。
        地图底图由 AviTab 提供。只有飞机标记但底图全黑时，请检查电脑端地图。
   FMC　选左、右 CDU，按屏幕两侧短横线选行。两侧各有 69 个键。
   MCP　点按或上下拨动两侧 F/D、A/T 和 DISENGAGE。旋钮点 −/+，按住连调。
        模式和指示灯以机模反馈为准。回到“仪表”恢复原来的组合。

5. 机外与帧率
   在插件菜单选 Live view 下的 Chase、Left wing、Right wing、Front 或 Orbit。
   Return to cockpit 回驾驶舱。可在 X-Plane 键盘或摇杆设置中搜索 pocketpfd/view。
   Live outside 控制是否在原生追踪、环绕停更后自动切到可取图的外部相机。
   其他插件独占相机、塔台或自由视角可能停更。提示暂停时请选择 Live view。
   Capture 在 Auto、60、30、20 帧上限间轮换。实际更新取决于模拟器、屏幕变化、
   网络与设备。同一帧不重复发送。多屏卡顿时可减屏或限到 30 / 20 帧。

6. 保护配对信息
   只在可信网络使用。TCP 7371–7379 自动选一个端口，HTTP 未加密，勿映射公网。
   请保管好配对码。Stop sharing 断开设备并注销配对。卸载前退出模拟器，再移走
   Resources\plugins\PocketPFD。更多用法和限制见 PocketPFD-Guide.zh-CN.html。
   仅供模拟飞行。
