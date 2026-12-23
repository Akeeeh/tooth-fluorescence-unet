# ESP32 轻量筛选与电脑端 E0 对照

## 板端如何接入

[fluorescence.hpp](fluorescence.hpp) 只依赖 C++11 和标准 C 头文件。把它放到摄像头项目里，传入已经采集的 320×240 RGB565 帧。摄像头初始化、引脚和曝光由实际板卡工程设置。先确认模组后缀、PSRAM 和字节序。固定曝光与白平衡，使用已知红蓝色块核对通道。

```cpp
#include "fluorescence.hpp"
static dental::Scanner<> scanner;
static dental::Rules rules;

// 参数为连续的 RGB565 字节和长度。示例假设高字节在前。
bool analyze(const uint8_t* data, size_t length, dental::Counts& result) {
    // 按取景位置修改牙面矩形 [40,280) × [40,200)
    return scanner.scan(data, length, true, 40, 40, 280, 200, rules, result);
}
```

- 输入帧占 153600 字节，无行填充。低字节在前时将 true 改为 false。JPEG 需要先解码。框选区域由调用方提供，程序不会自动找牙。返回 false 时丢弃本次结果。
- 程序跳过三通道都很亮的反光点，按红色亮度、红绿比例、蓝绿差值、红蓝比例筛选紫红像素。只保留 3×3 内含自身至少 5 个候选点的原候选。边界外按背景处理。细小目标也可能被滤掉。
- valid 为去反光后的区域像素数，raw 和 clean 为过滤前后候选像素数。valid 大于 0 时可算 100.0 * clean / valid，表示框内有效像素中的候选百分比。不能直接解释成牙面菌斑覆盖率。
- 三行缓冲共 966 字节，无动态分配。只统计面积时无需掩膜。需要图像时，在 result 后再传两个独立的 uint8_t 数组指针，每个至少 9600 字节，也可单独传 nullptr。按全图行优先编号 i = y * 320 + x，读位用 (mask[i >> 3] >> (i & 7)) & 1。勿与输入共享内存。同一实例串行使用。

从仓库根目录运行合成帧测试，需安装 g++。

```powershell
g++ -std=c++11 -O2 edge/test.cpp -o "$env:TEMP/dental_test.exe"
& "$env:TEMP/dental_test.exe"
```

## 电脑端如何使用预训练权重

[train.py](../train.py) 接受可信的本项目 E0 检查点。全模型迁移加载编码器、解码器和输出层。仅迁移编码器时，解码器和输出层保持随机初始化。两种方式都训练全部层，从第 1 轮重新开始，重建 Adam 并清空历史、最佳损失和学习率调整计数。输出 initialization.json 记录方式、来源轮次和文件哈希。原数据续训继续用 --resume，不能与 --pretrained 合用。

先按[主说明](../README.md)准备自采清单并按人员锁定分组。下方假设已激活环境且本地有权重，输出目录需要是新目录。仓库不含照片、清单或权重。

```powershell
$weights = 'outputs/plaque_v6_shift_v1/full/best.pt'
$common = @('--config','configs/e0.json','--manifest','data/approved.csv','--epochs','20')
python train.py @common --output outputs/random_e0
python train.py @common --pretrained $weights --encoder-only --output outputs/encoder_e0
python train.py @common --pretrained $weights --output outputs/full_e0
```

本地来源为 [dental-plaque v6](https://universe.roboflow.com/tooth-ytblb/dental-plaque/dataset/6) 偏移增强实验第 18 轮。公开图与自采荧光的成像条件可能不同。优先对照随机初始化和编码器迁移。仅有 4 张公开验证图，不能据此推断荧光识别效果。不要沿用公开集阈值。

## 实测前的检查

Rules 的初值仅供调试。用自采训练和验证图校准颜色及邻域阈值，另用验证集确定 E0 的概率阈值。比较同一批人工标注图，记录未滤波和滤波结果、阴性图误报、牙龈误检、边界误差，并按输入图目标短径 1–2、3–5、6 像素以上分别统计漏检。锁定方案后再评估测试集。板上另测耗时和整机峰值内存。现有合成测试只能验证程序行为。
