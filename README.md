<div align="center">

# ZVE10-Plugin

**让第一代 Sony ZV-E10（`ILCE-ZV-E10`）解锁更多实用功能的轻量化相机插件**

无需破坏原厂系统 · 极简半透明悬浮菜单 · 随时一键还原

<p>
  <img src="https://img.shields.io/badge/适用机型-Sony%20ZV--E10%20(一代)-black?style=flat-square" height="20" alt="适用机型">
  <a href="LICENSE"><img src="https://img.shields.io/badge/开源协议-GPLv3-blue?style=flat-square" height="20" alt="GPL-3.0 License"></a>
  <a href="https://github.com/nolan2628/ZVE10-Plugin/stargazers"><img src="https://img.shields.io/github/stars/nolan2628/ZVE10-Plugin?style=flat-square" height="20" alt="GitHub Stars"></a>
  <a href="https://github.com/nolan2628/ZVE10-Plugin/issues"><img src="https://img.shields.io/github/issues/nolan2628/ZVE10-Plugin?style=flat-square" height="20" alt="GitHub Issues"></a>
  <a href="https://discord.gg/wdF3y3xCYR"><img src="https://img.shields.io/badge/Discord-交流群-5865F2?style=flat-square&logo=discord&logoColor=white" height="20" alt="Discord"></a>
  <a href="#赞助支持"><img src="https://img.shields.io/badge/赞助-Token%20支持-ff69b4?style=flat-square&logo=githubsponsors&logoColor=white" height="20" alt="赞助支持"></a>
</p>

[English](README.en.md) · **简体中文**

[功能亮点](#-功能亮点) · [AI Agent 安装](#-如果你是-ai-agent请看这里) · [使用指南](#-使用指南) · [功能进度](#-功能进度) · [安全保障](#-安全保障) · [开发者说明](#️-安装与开发者说明) · [社区交流](#-社区交流) · [赞助支持](#赞助支持) · [致谢](#-致谢开源项目)

</div>

---

## ✨ 功能亮点

> [!NOTE]
> 当前插件处于积极开发阶段，已上线的核心功能均已在实机上验证稳定；菜单中其余入口为后续规划预留。

- **🎨 自定义胶片滤镜 (LUT) · 7 项实时微调 & 双内置包/SD 热导入**  
  集成 `ZV-E10-Custom-LUT v0.2.1` 滤镜套件与 `v0.2.0` 内核重采样修复：默认内置 **18 款**（索尼 8 + 富士 RFCEX 重训 8 + 理光 2），另附 **「内置富士12」** 包（额外含 `RealaAce`、`Eterna`、`BleachBypass`、`Acros`）可免 SD 卡一键切换；支持分类筛选、7 项实时微调与 SD 卡 `ZVC\` 热导入 `ZVLOOK01` `.bin`。

- **🌈 实时二维调色盘 · 色彩/色调与白平衡四维漂移 & 长按 Fn 呼出**  
  取景左下角悬浮触控二维面板，支持 **调色盘**（`Color` 冷暖浓郁 / `Tone` 通透深沉，`-9.0 ~ +9.0`）与 **白平衡偏移**（`B-A` 蓝琥珀 / `M-G` 洋红绿，`-9.0 ~ +9.0`）双模式切换；可直接在原厂色彩或任意自定义 LUT 上实时叠加并刷入 ISP 生效，侧边支持快捷切换滤镜与一键归零，**长按 `Fn` 键（`≥500ms`）即可快速开关**（短按仍保留原厂 Fn 菜单）。

- **👆 原厂菜单、Fn 与回放全界面触控 (MTF2)**  
  为第一代 ZV-E10 补全原生触控：支持原厂 **MENU 主菜单**（标签、页码点、左右滑翻页、高亮进入）、**二级弹出列表**、**Fn 2×6 快捷网格**，以及**回放单图滑动切图、双击/双指捏合缩放与拖动平移**，可在设置页随时一键开关。

- **📐 构图纵横比遮罩 · 12 档画幅参考线**  
  支持实时取景画幅参考遮罩（2.39:1、2.35:1、16:9、4:3、1:1、9:16 等 12 档）、透明压暗浓度调节与三分构图辅助线。

- **🖥️ 11-bit 屏幕实时校色 · 仅作用于 LCD 屏显**  
  直接驱动机身显示管线（3×3 色彩矩阵 + 3×33 点 1D LUT），只改善机背 LCD 观感，**完全不影响拍照 JPG/RAW 与视频成片**。支持色温、色调、饱和度、对比度、伽马与 RGB 三通道增益（`-30 ~ +30`）8 项微调，提供 `D65 标准 / 苹果风 / 冷白 / 高对比 / 低饱和` 等预设及「一键对比原色」，纯 RAM 源模板全量固化生效（切换相册与半按快门零闪回、后台零轮询耗电）。

- **📶 5GHz Wi-Fi 一键切换 · 合规中国区频段**  
  直接在 **「设置与安全」** 中一键切换 5GHz / 原厂 2.4GHz 频段（不篡改原生菜单），默认采用中国区合规 5GHz 信道方案（`Auto` 自动信道），传图更稳。

- **🔊 自定义快门音效 · 连拍每帧发声 & 拍摄小悬浮窗**  
  自带 **「清脆快门」** 与 **「电子提示」** 两款预设，支持读取 SD 卡 `.WAV` 音频；通过监听底层 OSAL 曝光通知实现**单拍及长按连拍（机械/静音）每帧同步发声**，还可在取景画面左上角打开迷你小悬浮窗随时切换与试听。

- **🎛️ 极简半透明浮窗 · 按键触控全兼容**  
  半透明黑白高对比界面直接叠加在取景画面上，不遮挡原生拍摄参数。支持手指触控滑动、自拍翻转屏（180° 自动适应方向），也完整兼容机身方向键、`OK` 键与波轮操作。

- **🛡️ 多重安全门禁 · 随时秒回原厂**  
  拔掉 SD 卡或在卡里放一个名为 `ZVP_OFF` 的空文件即可立即停用插件；菜单内也提供一键「安全复位」，瞬间恢复至原厂设置。

---

## 🤖 如果你是 AI Agent，请看这里

> [!IMPORTANT]
> **AI Agent 安装与运维入口**：本仓库已内置完整的安装规范与安全红线。
> - 全局路由入口：[AGENTS.md](AGENTS.md)
> - 安装与排错 Skill：[`.agents/skills/zve10-plugin-install/SKILL.md`](.agents/skills/zve10-plugin-install/SKILL.md)
>
> **执行前必读**：如果你正在帮用户编译、校验或安装本插件到真机，请**先完整阅读** `SKILL.md` 中的检查清单与安全约束（包括：严禁并发执行 USB / `camtool` 命令、编译后必跑 `verify_elf_abi.py` 校验、先执行 `--check` 再 `--stage-tmp` 与 `--enable-preload`）。
>
> **普通用户小贴士**：不会手动命令行也没关系，直接让你的 AI 编程助手（如 Antigravity / Claude Code / Cursor 等）读取本项目的 `.agents/skills/zve10-plugin-install/SKILL.md` 并连接相机 USB，即可由 Agent **按你的语言偏好自动选择中文/英文版** 并一步步帮你完成检测与安装。

---

## 📖 使用指南

### 1. 如何打开与操作菜单
- **呼出 / 关闭菜单**：按下机身顶部 **C1 键** 即可显示或隐藏插件界面。
- **防止日常误触**：在 **「设置与安全」** 中可将 C1 键模式切换为 **「长按 ≥500ms」**。开启后，短按 C1 仍保留你原来的相机功能，长按才呼出插件菜单。
- **操作方式**：
  - **触控操作**：直接点击按钮或上下滑动左侧菜单栏，支持翻折自拍时屏幕 180° 自动转向。
  - **按键操作**：使用机身方向键、波轮及 `OK` 键均可流畅切换并设置所有功能。

### 2. 如何导入自己的快门音效
1. 准备一段 `.wav`（或 `.WAV`）格式的音频文件（可在仓库的 [assets/sounds/](assets/sounds/) 目录直接获取现成的机械快门和提示音示例）。
2. 将音频文件放入 SD 卡的以下任意目录中（推荐第一个）：
   ```text
   /PRIVATE/M4ROOT/GENERAL/SOUNDS/
   /PRIVATE/SONY/PRO/SOUNDS/
   /SOUNDS/
   ```
3. 插卡开机后，进入插件的 **「快门音效」** 页面即可选中、试听并启用；开启 **「拍摄界面小悬浮窗」** 后，在拍照界面左上角就能一键切换不同音效。

> [!NOTE]
> **格式化 SD 卡会清空自定义音效。** 如果希望在格式化/换卡后仍保留音效，可以把 WAV 同时复制到相机内部持久目录 `/tmp/zvp_sounds/`（`/tmp` 为 nflasha10 持久分区，重启不会丢失；插件会先扫描 SD 卡的 `SOUNDS` 目录，再扫描该内部目录，同名文件以 SD 卡优先）。

**持久化到相机内部**：连接相机 USB（大容量存储模式）后，在仓库根目录执行：

```bash
uv run python tools/persist_zve10_sounds.py path/to/your-sounds/*.wav
```

工具会先校验 WAV 格式、大小和时长，再通过 `cam.py put` 写入 `/tmp/zvp_sounds/`；固件 2.03 如遇 `0xFF01` 写入限制，可加 `--staging` 走 Jiritsu 中转。加 `--dry-run` 可只校验、不连接相机。

> [!TIP]
> **音频格式小贴士**：请使用常见的**未压缩 PCM 编码 WAV 文件**（支持 `8/16/24/32-bit`、单/双声道、`8000–192000 Hz` 采样率），单个文件请控制在 **1 MB 以内、时长不超过 5 秒**（推荐 `0.1 ~ 1.5 秒`，连拍体验更佳）。

### 3. 如何导入自定义 LUT 滤镜包
1. 将符合 `ZVLOOK01` 格式的 `.bin` 滤镜包放入 SD 卡以下任一目录（推荐第一个）：
   ```text
   /ZVC/
   /PRIVATE/SONY/PRO/LUT/
   ```
2. 进入插件 **「滤镜」** 页面，点击顶栏最右端 **SD 导入图标** 即可扫描、校验并热导入自定义包，也可随时在列表末尾的 **「内置默认」(18款)** 与 **「内置富士12」(12款)** 之间免卡一键切换。

> [!NOTE]
> 通过「SD导入」加载的 LUT 包会保存到相机内部 `/setting/zvc/`，**格式化 SD 卡不会删除已导入的 LUT**；但 SD 卡上的 `ZVLOOK01` 源包会被清空，需要重新导入时再拷贝一次即可。

### 4. 原厂菜单 & Fn 菜单全界面触控
- 插件菜单隐藏时，直接触摸操作机身原生 **MENU 主菜单**（点选标签与页码点、左右滑翻页、点选行与二级弹窗、上下滑/点外部取消）与 **Fn 快捷网格**（点选切换、二次点击进入、点画面上方退出）。
- 如需恢复原生无触控菜单体验，可在 **「设置」** 页随时关闭 **「原厂菜单/Fn触控」**。

---

## 📋 功能进度

插件左侧共包含 **8 个一级菜单入口**，当前已上线 **滤镜（外观+LUT）、快门音效、比例（纵横比遮罩）、屏幕校色、设置与安全（含 5GHz Wi-Fi 开关、原厂菜单/Fn 全界面触控与安全复位）** 等核心模块：

| 序号 | 菜单名称 | 状态 | 说明 |
| :---: | :--- | :---: | :--- |
| 1 | **滤镜** | ✅ 已可用 | 合并外观与 LUT：18 款默认 + 12 款富士双内置包 + 7 项实时微调 + 调色盘/白平衡偏移 + SD `.bin` 热导入 |
| 2 | **快门音** | ✅ 已可用 | 内置 2 款预设 + SD 卡 WAV + 连拍每帧发声 + 拍摄悬浮窗快速试听切换 |
| 3 | **比例** | ✅ 已可用 | 12 档构图纵横比遮罩、透明压暗调节与三分辅助线 |
| 4 | **校色** | ✅ 已可用 | 11-bit 硬件显示管线实时校色（8 项参数 + 5 预设 + 一键对比原色 + 纯数据段固化零闪回），仅影响机背屏显 |
| 5 | **cRAW** | 🧪 实验阶段 | 2K cRAW 纯内存录制测试入口与遥测状态监测 |
| 6 | **外录** | 🚧 规划中 | 菜单已预留位置，功能正在开发中 |
| 7 | **超采** | 🚧 规划中 | 菜单已预留位置，功能正在开发中 |
| 8 | **设置** | ✅ 已可用 | 5GHz Wi-Fi 一键开关（中国区标准）、C1 按键唤醒切换、翻转屏触控适配、原厂菜单/Fn 全界面触控开关、一键安全复位 |

---

## 🛡️ 安全保障

本插件在设计时将**相机安全与可逆性**放在首位，提供三种零门槛回退原厂的方式：

1. **拔卡即停**：开机时若未检测到 SD 卡，插件会自动保持休眠，相机以 100% 原厂状态启动。
2. **SD 卡开关（`ZVP_OFF`）**：在 SD 卡根目录新建一个名为 `ZVP_OFF`（无后缀名）的空文件，开机后插件会自动禁用，适合临时借给他人或不想加载插件时使用。
3. **界面一键安全复位**：在 **「设置与安全」** 页面，3 秒内连续点击两次 **「安全复位」**，即可将滤镜与调色盘、屏幕校色、5GHz Wi-Fi、快门音效和按键设置全部还原为原厂默认状态。

> [!CAUTION]
> **免责声明**：本插件属于非官方扩展工具，仅适用于第一代 **Sony ZV-E10 (`ILCE-ZV-E10`)**，不支持 ZV-E10 II 等其他型号。使用前请妥善备份个人设置，使用过程中产生的一切风险由使用者自行承担。

---

## 🛠️ 安装与开发者说明

> 现阶段通过电脑 USB 连接相机部署到 `/log/libzve10plugin.so`，由原生 `dmode=3p`（`preload`）引导加载。由于零售机 `2.02 / 2.03` 默认的 `warm.mode=2` 暖启动会跳过 `bootin.elf` 引导加载器导致重启后不生效，需要开机自动持久生效并保持 ~1 秒快启时，可使用工具链提供的 `--enable-coldboot`（先备份再安全切换为 `warm.mode=0`），随时也可一键还原。

> [!WARNING]
> **Windows 连机驱动与屏幕提示必读**：
> 1. **首次连接请安装双 PID `libusbK` 驱动**：下载 [`zadig-2.9.exe`](https://github.com/pbatard/libwdi/releases/download/v1.5.1/zadig-2.9.exe)，相机开机且 USB 模式设为 **大容量存储 (Mass Storage)**（若为 MTP / PC遥控 `0x0994` 请先改回大容量存储）后接上电脑；在 Zadig 勾选 `Options -> List All Devices`，为相机日常存储设备 **`054C:0D95`** 与切入 Sony 服务模式后的 **`054C:0336`** 安装 **`libusbK`** 驱动。
> 2. **切勿拔掉数据线**：连接 USB 或通信期间，若相机屏幕弹出 **「请检查所连接的设备」**，这属于**完全正常的联机现象，绝对不能拔掉数据线**，保持连接继续操作即可。
> 3. **兼容固件 `2.01 / 2.02 / 2.03`**：部署脚本已统一通过 Jiritsu (`/tmp/jiritsu/`) 通道收发文件，自动绕开 `2.03` 固件禁用的旧 `0xff01` 通道与机端缺失的 `od` 工具。

<details>
<summary><b>点此展开：编译环境、测试命令、相机载入与项目目录（面向开发者与进阶用户）</b></summary>

### 1. 环境准备
- **仅直接推送使用**：安装 [`uv`](https://docs.astral.sh/uv/)，并使用 `git clone --recursive`（或运行 `git submodule update --init third_party/camtool third_party/pmca`）获取内置调试工具与认证层，即可直接推送双语预编译产物：
  - **简体中文版（默认）**：[`prebuilt/libzve10plugin.so`](prebuilt/libzve10plugin.so)
  - **英文轻量版**：[`prebuilt/libzve10plugin-en.so`](prebuilt/libzve10plugin-en.so)（裁剪中文字库，体积更小）
- **自行修改编译**（可选）：
  - 主机测试：Linux / WSL2（`cmake`、`gcc`）
  - 交叉编译：`arm-linux-gnueabi-gcc` / `arm-linux-gnueabi-g++`
  - 拉取全部子模块源码（LVGL `v9.2.2` + Camtool + PMCA）：`git clone --recursive ...` 或运行 `git submodule update --init --recursive`

### 2. 主机单元测试与交叉编译（可选）
```bash
# 1. 拉取 LVGL 子模块（仅重新编译需要）
git submodule update --init --recursive

# 2. 运行主机端单元测试
cmake -S . -B build-host -DZVP_BUILD_HOST_TESTS=ON
cmake --build build-host -j
ctest --test-dir build-host --output-on-failure

# 3. 交叉编译适用于 ZV-E10 的 ARMv7 软浮点库（中文默认 / 英文版加 -DZVP_LANG_EN=ON）
cmake -S . -B build-arm -DCMAKE_TOOLCHAIN_FILE=cmake/zve10_arm_soft.cmake
cmake --build build-arm -j

cmake -S . -B build-arm-en -DCMAKE_TOOLCHAIN_FILE=cmake/zve10_arm_soft.cmake -DZVP_LANG_EN=ON
cmake --build build-arm-en -j
```
```powershell
# 校验 ELF 与 glibc 2.11.2 兼容性（可校验 build-arm* 或 prebuilt 中英文产物）
uv run --with pyelftools python tools/verify_elf_abi.py prebuilt/libzve10plugin.so
uv run --with pyelftools python tools/verify_elf_abi.py prebuilt/libzve10plugin-en.so

# 若修改了 UI 文案，重新生成中英文子集字库
uv run --with pillow python tools/gen_zh_font.py
```

### 3. 通过电脑连接相机载入体验
部署脚本支持 `--lang zh`（中文默认）与 `--lang en`（英文轻量版），会自动优先选用对应的本地 `build-arm*` 编译产物，若未编译则回退使用 `prebuilt/libzve10plugin.so` 或 `prebuilt/libzve10plugin-en.so`，并自动调用内置子模块 `third_party/camtool/cam.py`（也可通过 `--cam-py` / `ZVP_CAM_PY` 指定其他路径）。

1. **配置 Windows USB 驱动（首次需要）**：下载并运行 [`zadig-2.9.exe`](https://github.com/pbatard/libwdi/releases/download/v1.5.1/zadig-2.9.exe)，相机开机且 USB 连接模式设为 **大容量存储** 后接上电脑；在 Zadig 勾选 `Options -> List All Devices`，为 **`054C:0D95`** 与服务模式 **`054C:0336`** 安装 **`libusbK`** 驱动。
2. **连接注意**：相机屏幕出现 **「请检查所连接的设备」** 时**属于正常现象，绝对不能拔掉数据线**！保持联机依次执行下列命令：

```powershell
# 1. 检查相机连接状态、warm.mode 与固件校验字节（只读，兼容 2.02/2.03）
uv run python tools/probe_zve10_runtime.py --check

# 2. 查看当前 preload、warm.mode 与开机看门狗状态（只读）
uv run python tools/probe_zve10_runtime.py --preload-status

# 3. 自动清理机端旧文件与日志，并上传插件到 /log/libzve10plugin.so（自动走 Jiritsu 通道并校验 ABI；英文版加 --lang en）
uv run python tools/probe_zve10_runtime.py --lang zh --stage-tmp

# 4. 启用原生 preload 引导（重启相机后生效）
uv run python tools/probe_zve10_runtime.py --enable-preload

# 5. （可选，2.02/2.03 零售机开启约 1 秒冷启持久化）备份 /setting/kemco.txt 并安全切为 warm.mode=0
uv run python tools/probe_zve10_runtime.py --enable-coldboot

# 6. 重启相机并等待重新连线
uv run python tools/probe_zve10_runtime.py --reboot

# 7. 查看运行日志（若之前触发看门狗熔断可用 --reset-boot-guard 清理计数）
uv run python tools/probe_zve10_runtime.py --logs

# 8. 关闭注入并恢复原厂启动（随后 --reboot 重启生效；如改过冷启动可用 --restore-warmboot 恢复 warm.mode=2）
uv run python tools/probe_zve10_runtime.py --disable-preload
uv run python tools/probe_zve10_runtime.py --restore-warmboot
```

> **提示**：切勿同时并发运行多个 `camtool` / USB 命令，推送、重启与拉取日志请依次执行。

### 4. 目录结构
```text
ZVE10-Plugin/
├── .agents/skills/         # AI Agent 自动化安装与运维 Skill
├── assets/
│   ├── lut/              # ZVC 内核模块与内置默认 LUT 包
│   └── sounds/           # 示例 WAV 快门音效与说明
├── cmake/                # 交叉编译工具链与符号脚本
├── docs/assets/          # 静态图片资源
├── include/              # 核心头文件
├── liro/                 # 2K cRAW 纯内存钩子工程与链接脚本
├── prebuilt/             # 预编译好的相机端共享库 (libzve10plugin.so / libzve10plugin-en.so)
├── src/                    # 插件源码与生成字体
├── tests/                  # 单元测试
├── third_party/
│   ├── camtool/            # Sony-ZVE-10-Camtool USB 调试工具 (Git Submodule)
│   ├── lvgl/               # LVGL v9.2.2 界面库 (Git Submodule)
│   └── pmca/               # Sony-PMCA-RE USB 认证层依赖 (Git Submodule)
├── tools/                  # 字库生成、ABI 校验与部署工具
├── AGENTS.md               # AI Agent 入口与安全守则
├── CMakeLists.txt
├── LICENSE
├── README.md
└── README.en.md
```

</details>

---

## 🤝 社区交流

欢迎加入 Discord 社区交流使用体验、反馈问题或讨论新功能想法：

<p>
  <a href="https://discord.gg/wdF3y3xCYR"><img src="https://img.shields.io/badge/Discord-加入交流群-5865F2?style=for-the-badge&logo=discord&logoColor=white" height="28" alt="Discord"></a>
</p>

---

## 赞助支持

如果本项目对你开展索尼相机固件逆向或插件开发研究有所帮助，欢迎通过微信或支付宝扫码赞助支持——**希望多多赞助 token 费用**，用于持续推进 AI 辅助逆向分析、工程开发与设备测试开销：

| 微信支付 (WeChat Pay) | 支付宝 (Alipay) |
| :---: | :---: |
| <img src="docs/assets/sponsor-wechat.jpg" width="220" alt="微信赞助"> | <img src="docs/assets/sponsor-alipay.jpg" width="220" alt="支付宝赞助"> |

---

## 🙏 致谢开源项目

本项目的实现离不开以下优秀开源项目的技术启发与参考：

| 项目 | 开源协议 | 贡献与参考内容 |
| :--- | :---: | :--- |
| [Erlla/sony-a7m4-custom-firmware](https://github.com/erlla/sony-a7m4-custom-firmware) | `GPL-3.0` | 索尼快门音频编码、示例 WAV 音效及 LUT 研究参考 |
| [nolan2628/ZVE10-Astra-Public](https://github.com/nolan2628/ZVE10-Astra-Public) | `MIT` | ZV-E10 屏幕叠加层绘制与按键触控框架基础 |
| [dino2048/ZV-E10-5GHz-WiFi-Unlock](https://github.com/dino2048/ZV-E10-5GHz-WiFi-Unlock) | `MIT` | 一代 ZV-E10 原生 5GHz Wi-Fi 频段与信道解锁参考 |
| [dino2048/ZV-E10-Custom-LUT](https://github.com/dino2048/ZV-E10-Custom-LUT) | `See repo` | 一代 ZV-E10 `zvc_fl4` 内核 LUT 注入协议与 `ZVLOOK01` 包格式参考 |
| [ivica00/bionz-x-research](https://github.com/ivica00/bionz-x-research) | `See repo` | ZV-E10 原厂主菜单与 Fn 菜单全界面触控 (`MTF2`) 逆向研究与验证 |
| [nolan2628/Sony-ZVE-10-Camtool](https://github.com/nolan2628/Sony-ZVE-10-Camtool) | `See repo` | ZV-E10 USB 调试、文件推送与重启通道（内置为 `third_party/camtool` 子模块） |
| [ma1co/Sony-PMCA-RE](https://github.com/ma1co/Sony-PMCA-RE) | `MIT` | Sony USB MSC/Senser 握手与服务认证底层库（内置为 `third_party/pmca` 子模块） |
| [lvgl/lvgl](https://github.com/lvgl/lvgl) | `MIT` | 驱动相机屏幕悬浮菜单的轻量级图形界面库 |

---

<div align="center">
本项目原创代码与文档基于 <a href="LICENSE">GNU GPLv3</a> 开源 · 引用的第三方组件遵循其各自开源协议
</div>
