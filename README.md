# HoloCubic 写实鱼缸

给 HoloCubic 240 × 240 小屏做的独立鱼缸固件。鱼会游过礁石前后，转身时水平翻转并摆尾。水草和软珊瑚会随水摆动，长大后可以被鱼啃食。饱腹、捕食、繁殖、寿命、沉底饲料和底栖动物沿用赛博鱼缸的生态模拟。写实鱼缸有自己的存档。 [赛博鱼缸](https://github.com/6xdax/holocubic-cyber-aquarium) · [生态和物种参数](docs/ecology.md)

<img src="docs/realistic-preview-mature.png" width="240" alt="七条成年鱼在写实礁景中游动"> <img src="docs/realistic-preview-picker.png" width="240" alt="选鱼界面中的霓虹灯鱼">

两张图由固件的 LVGL 渲染器离屏生成，分别展示摆好的成年鱼场景和开缸后的选鱼界面。 [开缸画面](docs/realistic-preview.png)

## 在 HoloCubic 上运行

1. 用一张已格式化为 FAT32 的 TF 卡。把项目 `sd-card` 里的 [aquarium](sd-card/aquarium) 文件夹拷到卡的根目录，确认卡上有 `aquarium/realistic/water.rgb565`。
2. 在 VS Code 打开本项目文件夹，用 PlatformIO 的 **Build** 和 **Upload** 编译、烧录。对应的终端命令见下方。
3. 插卡启动，把板子放平等待陀螺仪校准。写实包加载后，115200 波特率的串口会显示 `TF aquarium textures loaded.`。卡或背景读取失败时，固件会显示自带的像素鱼缸。

```sh
pio run -e holocubic
pio run -e holocubic -t upload
```

硬件配置采用 ESP32-PICO-D4、ST7789 240 × 240 屏和 MPU6050。屏幕方向及 TF 卡引脚可在 [board_config.h](include/board_config.h) 调整。

| 动作 | 效果 |
| --- | --- |
| 摇一摇 | 喂食 |
| 左倾 | 选鱼 |
| 选鱼时短左倾或右倾 | 切换鱼种并预览 |
| 选鱼时前倾、后倾 | 前倾加入当前鱼种，后倾关掉菜单 |
| 持续右倾 10 秒 | 重置缸，随机放入四种鱼各一条 |

## 素材和渲染

当前包包含原创礁景、两块礁石的遮挡层、7 种鱼和 5 种水草或软珊瑚贴图。其余鱼种和底栖动物以像素图显示。鱼缸画面输出为 240 × 240，120 × 120 的背景在绘制时放大。约 54 KiB 的素材开机缓存到 RAM，由 LVGL 分条合成画面。实机帧率待测。

| 文件 | 格式 |
| --- | --- |
| `water.rgb565` | 120 × 120，小端 RGB565，每像素 2 字节 |
| `rock.mask` | 可选，120 × 120，每行 15 字节，字节内最低位对应左侧像素 |
| `fish_00.r565a` 等 | 可选。8 字节头为 `R5A1` 和两个小端 uint16 宽高，随后每像素小端 RGB565 和 8 位透明度。鱼源图统一朝右。 |
| `habitat_00.r565a` 等 | 与鱼的文件格式一致，源图底部对应生长基部。 |

鱼和造景的文件编号采用 [生态模型的枚举顺序](src/aquarium/aquarium_model.h)，贴图数据合计上限 24 KiB。可用下面的命令从 [源图](assets/source/README.md) 重新生成整包。

```sh
python -m pip install Pillow==11.3.0
python tools/build_asset_pack.py
```

## 在电脑上看小屏

用 USB 数据线连接 HoloCubic，关闭串口监视器，再运行以下命令。选择设备实际的 COM 口。预览程序默认打开本机浏览器。 [本机预览页](http://127.0.0.1:8765/)

```powershell
python -m pip install -r tools/requirements.txt
python tools/screen_mirror_usb.py --port COM3
```

同一局域网里的无线预览也可使用。把 [wifi_credentials.example.h](include/wifi_credentials.example.h) 复制为 `include/wifi_credentials.h`，填入 2.4 GHz Wi-Fi 信息并重新编译。设备连网后可以从串口日志的 `Screen mirror` 地址打开预览。 [默认局域网地址](http://realistic-aquarium.local:8082/)

## 参考和许可

配色与写实纹理是独立制作的。本项目参考了 zhangxianmao 的 ESP32-S3 写实鱼缸方案。固件沿用原赛博鱼缸的 GPL-3.0。 [参考项目](https://github.com/zhangxianmao/cyber-fish-tank) · [许可证](LICENSE) · [项目来源](docs/credits.md)
