"""Build the English edition without modifying the original Chinese sources.
From the repo root: python tools/build_en.py [plugin setup cable testsetup readtest]
Requires Git, ZIG and XPSDK_DIR as in Source/BUILD.md. Output: build-en/.
"""
import os
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "build-en"
TRANSLATIONS = {
    "cable.c": {
        "请先启动 X-Plane 12 并确认 PocketPFD 正在共享，再打开本工具。": "Start X-Plane 12 and make sure PocketPFD is sharing before opening this helper.",
        "仅供需要免热点直连的安卓设备使用。\\n\\n": "Direct Android USB connection without tethering\\n\\n",
        "普通 USB 网络共享无需运行本工具。也可在模拟器中选 Connect by USB cable (QR)。\\n\\n": "For normal USB tethering, skip this tool and select Connect by USB cable (QR) in the simulator.\\n\\n",
        "直连请用数据线接入一台安卓设备，开启 USB 调试，仅授权你信任的电脑。下一步请选择 Google 官方平台工具里的 adb.exe。\\n\\n": "For a direct connection, attach one Android device with a data cable. Enable USB debugging only on a trusted PC. Next, select adb.exe from the official Google Platform-Tools.\\n\\n",
        "连接期间该设备可操作模拟器。确认要在本次连接中转发 PocketPFD 端口吗？": "The connected device will be able to control the simulated aircraft. Forward the PocketPFD port for this session?",
        "选择已安装的 Google Android SDK Platform-Tools 中的 adb.exe": "Select adb.exe from Google Android SDK Platform-Tools",
        "没有建立新连接。请检查数据线、USB 驱动和手机上的调试授权，仅连接一台设备。\\n\\n": "No new connection was made. Check the cable, USB driver and debugging authorization. Connect only one Android device.\\n\\n",
        "如果已经开着连接窗口，继续使用原窗口即可，本工具不会覆盖其他映射。": "If a connection window is already open, keep using it. This tool will not overwrite another mapping.",
        "已建立 USB 直连。在安卓设备浏览器打开\\n\\n": "USB connected. In your Android browser, open:\\n\\n",
        "请保留本窗口，使用期间不要更换设备。可直接操作 EFB、FMC 和 MCP，无需扫码。\\n\\n": "Keep this window open and do not swap devices. EFB, FMC and MCP controls are available without a QR code.\\n\\n",
        "结束使用时先点“确定”撤销本次转发，再拔线。不再需要调试时可以在手机上关闭。": "Click OK to remove the forwarding rule before unplugging. Turn off USB debugging when you no longer need it.",
        "未确认转发已撤销。请断开 USB 数据线并关闭手机的 USB 调试。": "Could not confirm removal of the forwarding rule. Unplug the USB cable and turn off USB debugging on the device."
    },
    "screens.py": {
        "机长 PFD": "Captain PFD",
        "副驾 PFD": "F/O PFD",
        "机长 ND": "Captain ND",
        "副驾 ND": "F/O ND",
        "上 DU · 发动机": "Upper DU · Engines",
        "下 DU · 系统": "Lower DU · Systems",
        "左 CDU": "Left CDU",
        "右 CDU": "Right CDU",
        "备用 ISFD": "Standby ISFD",
        "机长时钟": "Captain clock",
        "副驾时钟": "F/O clock",
        "机载平板 EFB": "EFB tablet",
        "MCP 数字窗": "MCP readouts",
        "ATC 应答机": "ATC transponder",
        "电气读数": "Electrical",
        "IRS 读数": "IRS readouts",
        "增压读数": "Pressurization",
        "HGS 显示": "HGS display",
        "Chinese name": "English name"
    },
    "setup.c": {
        "PocketPFD 737  ·  安装": "PocketPFD 737  ·  Setup",
        "选择 X-Plane 12 安装目录": "Choose your X-Plane 12 folder",
        "请先退出模拟器。点击“浏览”选择 X-Plane.exe，也可以粘贴主目录。": "Exit X-Plane. Browse for X-Plane.exe or paste the folder path below.",
        "将安装到  Resources\\\\plugins\\\\PocketPFD\\\\win_x64\\\\PocketPFD.xpl": "Target:  Resources\\\\plugins\\\\PocketPFD\\\\win_x64\\\\PocketPFD.xpl",
        "27 块机模原屏，支持机外显示、USB 连接和 EFB / FMC / MCP 操控。": "27 native displays, outside views, USB and EFB / FMC / MCP controls.",
        "安装完成，请启动 X-Plane 12": "Installed. Start X-Plane 12.",
        "1. 加载 Zibo 737 或 LevelUp 737，打开 Plugins → PocketPFD 737。": "1. Load Zibo or LevelUp 737. Open Plugins → PocketPFD 737.",
        "2. 用 Wi-Fi 选 Connect phone / tablet，有线选 Connect by USB cable。": "2. Choose Connect phone / tablet (Wi-Fi) or Connect by USB cable.",
        "3. 手机扫码配对。选屏后可直接点 EFB，也可切换 FMC 或 MCP。": "3. Scan to pair. Tap the EFB or switch to FMC or MCP.",
        "二维码可控制机模，请勿分享。仅在可信的专用网络允许通信。": "Keep the QR code private. Allow access only on trusted private networks.",
        "仅供模拟飞行   ·   无需在移动设备安装应用": "Flight simulation only   ·   No mobile app needed",
        "X-Plane 12 (X-Plane.exe)\\0X-Plane.exe\\0程序 (*.exe)\\0*.exe\\0\\0": "X-Plane 12 (X-Plane.exe)\\0X-Plane.exe\\0Programs (*.exe)\\0*.exe\\0\\0",
        "选择 X-Plane 12 主目录中的 X-Plane.exe": "Select X-Plane.exe in the X-Plane 12 folder",
        "请选择 X-Plane.exe 主程序。": "Select the X-Plane.exe application.",
        "检测到已有插件。安装会把旧文件备份为 .bak 后更新。是否继续？\\n\\n%ls": "An existing plugin was found. Back it up as a .bak file and install this version?\\n\\n%ls",
        "完成": "Done",
        "这个目录看起来属于旧版模拟器。请选 X-Plane 12 的主程序。": "This looks like an older simulator. Select the X-Plane 12 executable.",
        "未找到 X-Plane.exe 或 Resources\\\\plugins\\\\XPLM_64.dll。请选择完整的 X-Plane 12 主目录。": "X-Plane.exe or Resources\\\\plugins\\\\XPLM_64.dll was not found. Select the full X-Plane 12 folder.",
        "路径无效或太长。请重新选择主目录。": "The path is invalid or too long. Choose the simulator folder again.",
        "目标路径存在同名文件、目录或链接。请检查 PocketPFD 文件夹后再试。": "A conflicting file, folder or link exists. Check the PocketPFD folder and try again.",
        "无法备份已有插件，未替换原文件。请关闭模拟器并检查写入权限。": "Could not back up the existing plugin. The original was not replaced. Close X-Plane and check write permissions.",
        "插件文件校验未通过，请使用压缩包手动安装。": "The installed plugin failed verification. Try installing manually from the ZIP file.",
        "无法写入插件。请退出模拟器并检查路径、写入权限和剩余空间，或使用压缩包手动安装。": "Could not write the plugin. Exit X-Plane and check the path, write permissions and free space, or install manually from the ZIP file.",
        "%ls\\n\\nWindows 错误代码 %lu": "%ls\\n\\nWindows error %lu",
        "浏览…": "Browse…",
        "取消": "Cancel",
        "安装插件": "Install",
        "Microsoft YaHei UI": "Segoe UI"
    },
    "web/app.js": {
        "在 Safari 中点“分享”再添加到主屏幕，可隐藏地址栏。": "In Safari, tap Share → Add to Home Screen to hide the address bar.",
        "轻触全屏 · 选屏组合仪表，扫码操控 EFB / FMC / MCP": "Tap for full screen · Choose displays in Screens · Scan to control EFB / FMC / MCP",
        "已选 ": "Selected: ",
        "退出": "Exit",
        "全屏": "Full screen",
        "自动": "Auto",
        "上移": "Move up",
        "下移": "Move down",
        "移除": "Remove",
        "六块主屏": "Main displays",
        "辅助显示": "Auxiliary displays",
        "通信与导航": "Radios & navigation",
        "其他读数": "Other readouts",
        "请至少保留一块": "Keep at least one display",
        "正在连接仪表": "Connecting to instruments",
        "等待机模显示屏": "Waiting for aircraft displays",
        "浏览器限制了全屏。请从浏览器菜单进入全屏，或添加到主屏幕打开。": "Full screen is unavailable. Try the browser menu or launch from your home screen.",
        " 原画": " display",
        "图像接收中断": "Image stream interrupted",
        "正在重新连接模拟器": "Reconnecting to simulator",
        "浏览器不支持实时画面": "Live view unavailable in this browser",
        "请用新版 Chrome、Edge 或 Safari 打开": "Open in a recent version of Chrome, Edge or Safari",
        "正在切换机模": "Switching aircraft",
        "等待新的仪表画面": "Waiting for new instrument images",
        "机外视角没有仪表画面": "No instruments in this view",
        "请在插件菜单中开启 Live outside": "Enable Live outside in the plugin menu",
        "请在插件菜单选择 Live view: Chase，或切回驾驶舱": "Choose Live view: Chase in the plugin menu or return to the cockpit",
        "等待 737 机模": "Waiting for a 737",
        "请加载 Zibo 737 或 LevelUp 737 并进入驾驶舱": "Load a Zibo 737 or LevelUp 737 and enter the cockpit",
        "暂时无法读取面板": "Panel temporarily unavailable",
        "请在电脑的 PocketPFD 菜单中选择 Refresh cockpit capture": "Select Refresh cockpit capture in the PocketPFD menu on your PC",
        "等待仪表画面": "Waiting for instruments",
        "请保持模拟器运行，确认机模已加载完成": "Keep X-Plane running and wait for the aircraft to finish loading",
        "连接中断": "Disconnected",
        "请检查模拟器、无线网络或 USB 连接，页面会自动重连": "Check X-Plane and your Wi-Fi or USB connection. Retrying automatically.",
        "等待恢复连接": "Waiting to reconnect",
        "画面中断": "Stream interrupted",
        "正在等待新的仪表画面": "Waiting for fresh instrument images",
        "等待模拟器连接": "Waiting for X-Plane",
        "请检查 Wi-Fi 或 USB 连接": "Check your Wi-Fi or USB connection"
    },
    "web/deck.js": {
        "仅查看。请在电脑的 Plugins → PocketPFD 737 里选择 Wi-Fi 或 USB 连接，重新扫码配对。": "View only. In Plugins → PocketPFD 737, choose Wi-Fi or USB and scan the QR code again.",
        "配对状态未知，轻触右上角重试": "Pairing unknown. Tap the top right to retry.",
        "只读": "View only",
        "可控": "Control",
        "等待": "Wait",
        "已配对 · 仅在画面实时更新时允许操作": "Paired · Controls work only while the display is live",
        "输入已过期，请确认屏幕后重新按键": "Input expired. Check the display before pressing again.",
        "当前机模未提供这个按键": "This aircraft does not provide that key",
        "画面正在更新，请稍后再按": "Display updating. Try again shortly.",
        "输入过快，请稍候": "Too many inputs. Please wait.",
        "输入未确认，请核对机模画面": "Input not confirmed. Check the cockpit.",
        "没有收到确认，请先核对机模画面": "No response. Check the cockpit before retrying.",
        "机模画面或按键暂不可用": "Display or key temporarily unavailable",
        "输入过快，请核对机模画面": "Too many inputs. Check the cockpit.",
        "EXEC 指示灯": "EXEC light",
        " 原画": " display",
        "当前设备可操作机模。电脑端停止并重新共享可取消手机配对。": "This device can control the aircraft. Stop and restart sharing on the PC to unpair it."
    },
    "web/index.html": {
        "PocketPFD 737 · 仪表 / EFB / FMC / MCP": "PocketPFD 737 · Instruments / EFB / FMC / MCP",
        "737 驾驶舱原始画面": "737 cockpit displays",
        "外部视角 · 画面暂停 · 已锁定控制": "Outside view · Paused · Controls locked",
        "737 触屏控制": "737 touch controls",
        "切换面板": "Switch panel",
        "仪表": "View",
        "选择 CDU": "Select CDU",
        "机长侧": "Captain side",
        "左": "L",
        "副驾驶侧": "First officer side",
        "右": "R",
        "查看配对状态": "Check pairing status",
        "只读": "View only",
        "全屏": "Full screen",
        "CDU 原画": "CDU display",
        "正在连接模拟器": "Connecting to X-Plane",
        "等待驾驶舱画面": "Waiting for cockpit images",
        "显示设置": "Display settings",
        "AviTab 地图操作": "AviTab map controls",
        "画面控制": "View controls",
        "\n      选屏 ": "\n      Screens ",
        "机长": "CAPT",
        "副驾": "F/O",
        "收起控制栏": "Hide toolbar",
        "选择和排列屏幕": "Choose and arrange displays",
        "选择屏幕": "Screens",
        "调整排布": "Layout",
        "完成": "Done",
        "常用组合": "Presets",
        "机长双屏": "Captain pair",
        "副驾双屏": "F/O pair",
        "六块主屏": "Main six",
        "仅 PFD": "PFD only",
        "仅 ND": "ND only",
        "中央双屏": "Center DUs",
        "EFB 单屏": "EFB only",
        "双 CDU": "Both CDUs",
        "点选屏幕": "Displays",
        "组合": "Multi",
        "单选": "Single",
        "全部选中": "Select all",
        "恢复机长双屏": "Reset to captain pair",
        "按点选顺序排列。扫码配对后可直接点按 EFB 原画，长按唤出工具栏。操作 CDU 或 MCP 时，请切换到 FMC 或 MCP。未通电的设备可能显示黑屏。": "Displays appear in selection order. Once paired, tap the EFB to interact and hold to show the toolbar. Use FMC for CDU keys or MCP for the mode control panel. Unpowered displays may be black.",
        "每行屏幕数": "Columns",
        "上下翻转": "Flip vertically",
        "显示顺序": "Display order",
        "从左到右，从上到下": "Left to right, top to bottom",
        "本机自动记住选屏和排布。其他手机或平板可以选不同的组合。": "This device remembers your layout. Other phones and tablets can use different layouts.",
        "请允许浏览器运行 JavaScript 查看实时画面。": "Enable JavaScript to view live instruments.",
        "lang=\"zh-CN\"": "lang=\"en\""
    },
    "web/tablet.js": {
        "缩小": "Zoom out",
        "向左平移": "Pan left",
        "向上平移": "Pan up",
        "重新居中": "Recenter",
        "向下平移": "Pan down",
        "向右平移": "Pan right",
        "放大": "Zoom in",
        "AviTab · 滑动平移，长按调出缩放和居中": "AviTab · Drag to pan. Hold for zoom and centering.",
        "EFB 可控 · 点原画操作，长按唤出工具栏": "EFB · Tap to interact. Hold for tools.",
        "EFB 只读 · 请扫描模拟器内的配对码": "EFB view only · Scan the pairing code in X-Plane",
        "EFB · 等待机模": "EFB · Waiting for aircraft",
        "EFB 信号中断，已暂停输入": "EFB feed lost. Controls paused.",
        "当前页面没有启用这个按键": "Key unavailable on this page",
        "AviTab · 滑动平移，使用 − / + 缩放，CTR 居中": "AviTab · Drag to pan, − / + to zoom, CTR to recenter",
        "点按 EFB 原画 · 左右滑动翻页": "Tap the EFB · Swipe to turn pages",
        "EFB 原画触控，长按显示工具栏": "Touch EFB · Hold for tools",
        "EFB 原画触控 · 长按原画调出工具栏，左右滑动翻页": "Tap the EFB to interact. Hold for tools. Swipe to turn pages."
    },
    "tests/test_setup.py": {
        "安装插件": "Install"
    },
    "tests/test_ui.py": {
        "完成": "Done"
    },
    "tests/layout.inc": {
        "完成": "Done"
    },
    "tests/live.cjs": {
        "等待 737": "Waiting for a 737",
        "连接中断": "Disconnected"
    }
}

STYLE = """
/* Fit English labels without changing the geometry of instrument touch targets. */
#sheet .preset button, #sheet .foot button { white-space: normal; line-height: 1.2 }
#sheet .line span { text-align: right }
@media(max-width: 670px) {
  #tools nav { flex-direction:column; gap:4px }
  #tools .modeTabs { width:100% }
  #tools .modeTabs button { flex:1; min-height:34px }
}
@media(max-width: 430px) {
  #tools .viewTools button { font-size:12px; padding:0 6px; min-width:28px }
  #tools #choose svg { display:none }
  #tools #choose { gap:3px }
  #sheet .line span { font-size:11px }
  #panelBar #permission {font-size:11px; padding:0 2px}
}
@media(max-width: 359px) {
  #tools .viewTools button { padding:0 4px }
  #panelBar button { padding:0 4px; min-width:23px }
  #panelBar #permission i { display:none }
  #panelBar #permission {gap:0}
  #sheet .cols button {padding:0 5px;min-width:23px}
  #sheet .tabs button {font-size:13px; padding:0 8px}
}
"""

def stage():
    names = subprocess.check_output(["git","ls-files","-z","--","Source"], cwd=ROOT)
    files = [Path(n.decode()) for n in names.split(b"\0") if n]
    if not files or not set(TRANSLATIONS).issubset({p.relative_to("Source").as_posix() for p in files}):
        raise RuntimeError("Use a complete Git checkout.")
    if OUT.resolve() != OUT:
        raise ValueError("Unexpected build path")
    for path in files:
        src, dst = ROOT / path, OUT / path
        if src.resolve() != src or dst.resolve() != dst:
            raise ValueError(path)
        key = path.relative_to("Source").as_posix()
        data = src.read_bytes()
        if key in TRANSLATIONS:
            table = TRANSLATIONS[key]
            text = data.decode().replace("\r\n","\n")
            for token in table:
                if token not in text:
                    raise ValueError(f"Translation out of date in {key}: {token}")
            pattern = "|".join(map(re.escape, sorted(table, key=len, reverse=True)))
            text = re.sub(pattern, lambda m: table[m[0]], text)
            if not key.startswith("tests/") and re.search(r"[\u3400-\u9fff]", text):
                raise ValueError("Untranslated text in " + key)
            data = text.encode()
        if key == "web/style.css":
            data += STYLE.encode()
        dst.parent.mkdir(parents=True,exist_ok=True)
        dst.write_bytes(data)
    return files

if __name__ == "__main__":
    stage()
    subprocess.run([sys.executable,"-B","-X","utf8","build.py",*sys.argv[1:]],
                   cwd=OUT / "Source",env=dict(os.environ, BUILD_DIR=str(OUT)),check=True)
