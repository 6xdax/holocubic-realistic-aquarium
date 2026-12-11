# HoloCubic 写实鱼缸 · Realistic Aquarium

给 HoloCubic 240 × 240 小屏做的独立鱼缸固件。鱼会游过礁石前后，鱼身随游向连续抬头或下潜。平游多在水平上下 20° 内，最大倾角为 45°。水草和珊瑚会随水摆动，长大后可以被鱼啃食。礁石上的龙魂金火柴会摆动金橙色长触手。翡翠蟹、清洁虾和马蹄螺会从沙地爬上后方的礁石。饱腹、捕食、繁殖、寿命和沉底饲料沿用赛博鱼缸的生态模拟。写实鱼缸有自己的存档。 [赛博鱼缸](https://github.com/6xdax/holocubic-cyber-aquarium) · [AIO 版](https://github.com/6xdax/HoloCubic_AIO) · [生态和物种参数](docs/ecology.md)

<img src="docs/realistic-preview-mature.png" width="240" alt="七条成年鱼和三只底栖动物在写实礁景中活动"> <img src="docs/realistic-preview-picker.png" width="240" alt="选鱼界面中的霓虹灯鱼">

左图用本版固件的 LVGL 渲染器离屏生成，展示七条成年鱼与三只底栖动物。右图展示开缸后的选鱼界面。 [开缸画面](docs/realistic-preview.png)

## 最新动图

这段 14 秒动图由独立写实版固件离屏生成，使用蓝光珊瑚礁素材。可以看到鱼在珊瑚前后穿游、追逐和受惊躲藏，黑白小丑也会叼饲料喂奶嘴海葵。

![独立写实鱼缸的蓝光礁景、礁缝穿游和海葵喂食](docs/media/reef-interactions.gif)

## 演示视频

30 秒 AIO 演示先展示写实礁景、翡翠蟹爬礁和倾斜选鱼，再切换到像素鱼缸。画面录自 AIO 固件的离屏运行，手势由模拟输入触发。

https://github.com/user-attachments/assets/d80bdcfe-1896-46d4-8248-6e3e5755dff3

## 在 HoloCubic 上运行

1. 在 VS Code 打开本项目文件夹，用 PlatformIO 的 **Build** 和 **Upload** 编译、烧录。对应的终端命令见下方。
2. 插入已格式化为 FAT32 的 TF 卡。写实模式需要卡上的礁景素材。可以用 USB 串口上传素材，也可以用读卡器把 [aquarium](sd-card/aquarium) 文件夹拷到卡的根目录。
3. 上电时把板子放平等待陀螺仪校准。写实素材加载后，115200 波特率的串口会显示 `TF aquarium textures loaded.`。卡或背景读取失败时，固件会显示自带的像素鱼缸。

```sh
pio run -e holocubic
pio run -e holocubic -t upload
```

硬件配置采用 ESP32-PICO-D4、ST7789 240 × 240 屏和 MPU6050。屏幕方向及 TF 卡引脚可在 [board_config.h](include/board_config.h) 调整。

| 动作 | 效果 |
| --- | --- |
| 摇一摇 | 喂食 |
| 左倾 | 选鱼 |
| 选鱼时左倾或右倾 | 保持倾斜可逐条循环预览 |
| 添加鱼种 | 按选鱼窗口的提示倾斜设备，加入一条当前鱼种 |
| 关闭选鱼后持续右倾 10 秒 | 重置缸，随机放入四种鱼各一条 |

鱼会穿过礁石缝隙，在珊瑚前后游动，也会彼此追逐。黑白小丑喜欢钻奶嘴海葵，吃饱后会从新投下的饲料中叼一粒送过去。 [栖息与社交](docs/ecology.md#栖息与社交)

## 用 USB 串口上传写实素材

首次烧录这版固件后，TF 卡可以留在 HoloCubic 里。接上 USB 数据线，关闭串口监视器及 USB 投屏，在项目根目录运行以下命令。将 `COM3` 换成板子对应的端口。

```powershell
python -m pip install -r tools/requirements.txt
python tools/upload_assets_usb.py --port COM3
```

脚本默认上传 `sd-card/aquarium/realistic` 下的素材。用 `--assets` 指定另一套素材所在的目录。脚本以 115200 波特率使用 `!HCTF1` 协议。固件逐个把文件写到 TF 卡并读回校验 CRC32，整包通过后会尝试立即加载。若脚本提示重启，请重启设备以加载已写入的素材。上传无需联网。

串口上传在 `aquarium/realistic/usb0` 和 `aquarium/realistic/usb1` 两个目录交替写入。固件按上传记录校验素材包，优先加载最新的有效版本。读卡器复制的文件放在 `aquarium/realistic` 下，作为两套 USB 素材均不可用时的后备。每次从一个目录加载整套主题，缺少的鱼和造景贴图由 Flash 补齐。

**蓝光珊瑚礁**是可选写实主题，包含蓝紫水光、荧光珊瑚和礁石遮挡。用原有串口脚本选中这套素材就能切换造景。

```powershell
python tools/upload_assets_usb.py --port COM3 --assets "sd-card/aquarium/blue-reef"
```

上传默认素材包可恢复原来的造景。

## 素材和渲染

内置写实贴图涵盖全部 13 种可选鱼、5 种水草与软珊瑚，以及翡翠蟹、清洁虾和马蹄螺。鱼和造景默认从 Flash 读取，TF 卡上的同名贴图可覆盖内置版本。原版 TF 素材包可直接使用。有效礁景加载后，LVGL 将 120 × 120 的水底背景放大到 240 × 240，并按遮挡层在礁石前后合成鱼群。背景不可用时，鱼缸会使用带纵向水色渐变的像素画面。

| 文件 | 格式 |
| --- | --- |
| `water.rgb565` | 120 × 120，小端 RGB565，每像素 2 字节 |
| `rock.mask` | 可选，120 × 120，每行 15 字节，字节内最低位对应左侧像素 |
| `fish_00.r565a` 等 | 可选。8 字节头为 `R5A1` 和两个小端 uint16 宽高，随后每像素小端 RGB565 和 8 位透明度。鱼源图统一朝右。 |
| `habitat_00.r565a` 等 | 与鱼的文件格式一致，源图底部对应生长基部。 |

鱼和造景的文件编号采用 [生态模型的枚举顺序](src/aquarium/aquarium_model.h)。旧版 `R5A1` 文件可继续使用。USB 上传包的贴图像素数据上限为 24 KiB，不含文件头。固件最多缓存 24 KiB 的自定义贴图，与内置版本相同的文件继续从 Flash 读取。

在项目根目录用 Python 3.10 或更新版本运行以下命令。第一条脚本命令从原图重建原版 TF 包。第二条脚本命令从该包和新增生物图集生成内置贴图。 [源图和生成提示](assets/source/README.md)

```sh
python -m pip install Pillow==11.3.0
python tools/build_asset_pack.py
python tools/build_aquarium_sprites.py
```

## 在电脑上看小屏

用 USB 数据线连接 HoloCubic，关闭串口监视器，等素材上传结束后再运行以下命令。选择设备实际的 COM 口。预览程序默认打开本机浏览器。 [本机预览页](http://127.0.0.1:8765/)

```powershell
python -m pip install -r tools/requirements.txt
python tools/screen_mirror_usb.py --port COM3
```

同一局域网里的无线预览也可使用。把 [wifi_credentials.example.h](include/wifi_credentials.example.h) 复制为 `include/wifi_credentials.h`，填入 2.4 GHz Wi-Fi 信息并重新编译。设备连网后可以从串口日志的 `Screen mirror` 地址打开预览。 [默认局域网地址](http://realistic-aquarium.local:8082/)

## 参考和许可

配色与写实纹理是独立制作的。本项目参考了 zhangxianmao 的 ESP32-S3 写实鱼缸方案。固件沿用原赛博鱼缸的 GPL-3.0。 [参考项目](https://github.com/zhangxianmao/cyber-fish-tank) · [许可证](LICENSE) · [项目来源](docs/credits.md)
