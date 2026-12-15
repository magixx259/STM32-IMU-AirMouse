<img src=".github/cover.png" width="100%" alt="STM32-IMU-AirMouse">

# MC02 Air Mouse · STM32 有线体感鼠标

[![Host tests](https://github.com/magixx259/STM32-IMU-AirMouse/actions/workflows/test.yml/badge.svg)](https://github.com/magixx259/STM32-IMU-AirMouse/actions/workflows/test.yml)　[运动测试](Firmware/tests/mouse_logic_test.c) · [外壳模型](CAD/output) · [固件](Firmware/src)

A wired USB HID mouse built around the DM-MC02 and BMI088, with roll compensation, two independent buttons and a printable enclosure. **Prototype** · Host tests and firmware build verified. Hardware validation pending.

手腕向右转，光标向右走。抬高手柄前端，光标向上走。固件根据重力方向修正握持时的侧倾，让同样幅度的转动产生接近的光标位移。两根拨片分别驱动左右键，支持按住右键再点左键。

![外壳完整视图与剖视图，橙色和黄色分别表示左右键拨片](CAD/output/preview.png)

[STEP 装配](CAD/output/shell_assembly.step) · [外壳生成脚本](CAD/generate.py)

## 先在电脑上试算法

只需要 C11 编译器和数学库。以下命令均在仓库根目录执行。

```sh
gcc -std=c11 -Wall -Wextra -IFirmware/include Firmware/tests/mouse_logic_test.c Firmware/src/mouse_logic.c -lm -o mouse-test.exe
./mouse-test.exe
```

测试模拟了一个容易察觉的问题。手柄侧倾后，水平转动还会不会让光标斜着走？测试分别用平持和侧倾姿态模拟向右转 10°，要求两次水平位移相差不超过 1 个计数，垂直位移均为 0。另有慢速微调、纯侧滚、回转残差、异常采样和双键消抖测试。

| 参数 | 默认值 | 代码位置 |
| --- | --- | --- |
| 采样目标间隔 | 2 ms | [main.c](Firmware/src/main.c) |
| 静置校准 | 300 个样本 | [mouse_logic.c](Firmware/src/mouse_logic.c) |
| 移动灵敏度 | 24 个 HID 计数/度 | [mouse_logic.c](Firmware/src/mouse_logic.c) |
| 按键消抖 | 7 ms | [mouse_logic.c](Firmware/src/mouse_logic.c) |

HID 计数表示相对位移。屏幕上的实际像素距离还受系统指针速度和加速设置影响。

## 构建固件

目标为 DM-MC02 上的 STM32H723VGT6。安装 CMake 3.22+、Ninja 和 Arm GNU Toolchain，并确保能从命令行调用 `arm-none-eabi-gcc`。所需的 HAL、CMSIS 和 USB Device 源文件随仓库提供。

```sh
cmake -S Firmware -B Firmware/build -G Ninja
cmake --build Firmware/build
```

生成的 `mc02-air-mouse.hex`、`.bin` 和 `.elf` 位于 `Firmware/build/`。保留原板固件备份，确认板型与引脚后再通过 SWD 写入 HEX。

## 接线与首次试用

准备一块 DM-MC02、一根支持数据传输的 USB-C 线和 SWD 调试器。外壳按 ARBATOS V1.3 副板设计。只测试鼠标按键时，也可以用两颗常开按键分别将 PD15 和 PD14 接到 GND，固件已启用内部上拉。

> **断电接线。** 两块板从各自元件面编号，叠插时奇偶排相反。P16 的 2 脚是 VCC_IN，P1 的 2 脚是 GND。请勿按同号直连，先核对板卡版本和[主板原理图](https://github.com/dmBots/DM-MC02/blob/master/drawings/2d/schematics/CtrBoard-H7_V1.0-240124.pdf)。

| 功能 | DM-MC02 P16 | 副板 P1 |
| --- | --- | --- |
| 左键 SW1 | 9 · PD15 | 10 |
| 右键 SW2 | 11 · PD14 | 12 |
| 3.3 V | 8 · 3V3 | 7 · VCC |
| GND | 1、3、5、7 | 2、4、6、8 |

1. 先不装壳，用 USB-C 连接电脑，其他外设留空。静置约 1 秒完成零偏校准。
2. 让上盖箭头指向屏幕。裸板测试时，两个黑色大电机端子朝自己。
3. 检查电脑是否识别为 HID 鼠标，再分别测试横移、抬低、侧倾和同时按键。

## 外壳和连杆



完整外壳为 118 × 52 × 约 102 mm。打印件和 STEP 装配均以毫米为单位。上盖箭头指向正前方。两块板倒置叠装，副板按键朝向握把，Type-C 从侧壁接入。按键中心相隔 6.375 mm。[STEP 装配](CAD/output/shell_assembly.step)

| 打印件 | 文件 |
| --- | --- |
| 下壳 | [lower_housing.stl](CAD/output/lower_housing.stl) |
| 上盖 | [top_cover.stl](CAD/output/top_cover.stl) |
| 握把与拨片护圈 | [handgrip.stl](CAD/output/handgrip.stl) |
| 左键拨片 | [trigger_left.stl](CAD/output/trigger_left.stl) |
| 右键拨片 | [trigger_right.stl](CAD/output/trigger_right.stl) |

1. 断开 USB。把两根拨片的宽头从上往下放进下壳靠握把处的两个装入口，再沿正前方推约 9 mm，让拨片孔和支座孔对齐。
2. 从 Type-C 同侧下方的小圆孔穿入直径 2 mm 的共用轴，依次穿过两侧支座和两根拨片。轴两端用挡件限位。拨片尾部下方的低台各贴约 2 mm 厚的软硅胶泡棉，先空装确认拨片能回弹。
3. 把握把贴合下壳底面，从壳内向下拧入 M3 螺钉。达妙主板在上，副板在下，副板按键朝向拨片。断电对正 P16 和 P1 后插合两块板，对齐四个支柱，再用 M2 紧固件和绝缘垫圈固定。
4. 达妙板的 Type-C 对准下壳侧面的长方孔。两根拨片上的 M2 调节孔可用来微调行程，调到压下有点击、松开能回弹后合上上盖，锁紧上盖的 M3 螺钉。


### 修改外壳

尺寸来自 [board_geometry.json](CAD/board_geometry.json)。在独立 Python 环境中运行下列命令会重新生成并覆盖 `CAD/output/` 下的模型、预览和[几何检查结果](CAD/output/geometry_checks.json)。

```sh
python -m pip install cadquery==2.8.0 numpy "Pillow>=10.1"
python CAD/generate.py
```

## 验证范围

- 已通过 C 主机测试和 Arm GNU 13.3.1 交叉编译。外壳脚本检查了装板间隙、拨片装入路径和行程。
- 实板 USB 枚举、手持漂移、打印尺寸配合和拨片回弹仍需实测。图中为 CAD 渲染。
- [USB 描述符](Firmware/src/usb_descriptor.c)使用 ST 示例 VID/PID，仅用于原型验证。

## 来源与许可

开发和文档整理使用了 AI 辅助。硬件参考 [达妙 DM-MC02](https://github.com/dmBots/DM-MC02) 和 [Bosch BMI088](https://www.bosch-sensortec.com/en/products/motion-sensors/imus/bmi088)。本仓库仅包含外壳适配所需的几何参数，未附副板 EDA 工程。

第三方代码保留各自的声明与许可，详见 [CMSIS](Firmware/vendor/cmsis/LICENSE.txt)、[Device](Firmware/vendor/device/LICENSE.txt)、[HAL](Firmware/vendor/hal/LICENSE.txt) 和 [USB Device](Firmware/vendor/usb/LICENSE.md)。USB Device 中间件受 ST SLA0044 约束，仅限与 ST 器件配合使用。其余未单独标明许可的内容暂未授予再分发许可。

---

[← magixx259 · 更多嵌入式项目](https://github.com/magixx259)
