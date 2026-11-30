# 自定义快门音效 / Custom Shutter Sounds

ZVE10-Plugin 的个人快门音效备份，可直接用于一代 Sony ZV-E10（`ILCE-ZV-E10`）。

| 文件 | 时长 | 大小 | 格式 |
| :--- | ---: | ---: | :--- |
| `CIALLO.wav` | 1.066 s | 100 KB | PCM 16-bit 单声道 48 kHz |
| `LANPIAN.wav` | 1.154 s | 109 KB | PCM 16-bit 单声道 48 kHz |
| `MANBO.wav` | 0.622 s | 59 KB | PCM 16-bit 单声道 48 kHz |

## 使用方法

把 WAV 复制到 SD 卡：

```text
/PRIVATE/M4ROOT/GENERAL/SOUNDS/
```

或相机内部持久目录（格式化 SD 后仍保留）：

```text
/tmp/zvp_sounds/
```

然后在插件 **C1 → 快门音效** 页面选中即可。插件扫描顺序为 SD `SOUNDS` → `/tmp/zvp_sounds`，同名文件以 SD 卡优先。

## 说明

- 这些是个人使用的音效素材；如需公开再分发，请先确认你拥有相应版权/授权。
- 音效格式要求：未压缩 PCM WAV，≤ 1 MiB，≤ 5 秒；单拍建议 0.1–1.5 秒。
