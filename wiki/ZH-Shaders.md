[English](Shaders.md) · [Deutsch](DE-Shaders.md) · **中文** · [Русский](RU-Shaders.md)

[首页](ZH-Home.md) · [使用菜单](ZH-Using-the-menu.md) · [来源](ZH-Sources.md)

内置和自定义着色器，以及它们的运行顺序。

**本页内容**

- [常见场景](#shaders-examples)
- [滤镜链控制](#shaders-chain-controls)
- [AiUpscale Photo 2x](#shaders-aiupscale-photo-2x)
- [AMD CAS](#shaders-amd-cas)
- [Anime4K CNN 2x M](#shaders-anime4k-cnn-2x-m)
- [抗振铃](#shaders-anti-ringing)
- [ArtCNN C4F16](#shaders-artcnn-c4f16)
- [双边降噪](#shaders-bilateral-denoise)
- [CfL Prediction](#shaders-cfl-prediction)
- [色度降噪](#shaders-chroma-denoise)
- [清晰度](#shaders-clarity)
- [CuNNy 2x12 DS](#shaders-cunny-2x12-ds)
- [DPID](#shaders-dpid)
- [FineDehalo](#shaders-finedehalo)
- [FSRCNNX 2x](#shaders-fsrcnnx-2x)
- [引导细节增强](#shaders-guided-detail-enhance)
- [hdeband](#shaders-hdeband)
- [KrigBilateral](#shaders-krigbilateral)
- [neo-f3kdb](#shaders-neo-f3kdb)
- [NLMeans](#shaders-nlmeans)
- [PixelClipper](#shaders-pixelclipper)
- [RAVU Zoom AR R2](#shaders-ravu-zoom-ar-r2)
- [RAVU Zoom AR R3](#shaders-ravu-zoom-ar-r3)
- [RAVU Zoom R3](#shaders-ravu-zoom-r3)
- [SSimDownscaler](#shaders-ssimdownscaler)
- [着色器列表与自定义文件](#shaders-shader-list-and-custom-files)

<a id="shaders-examples"></a>

## 常见场景

以下是日常观看中的例子。每次只更改一项设置，并对比同一场景。

![放大着色器与两种普通滤镜的比较，细树枝放大两倍](images/shader-upscalers-719x355.webp)

放大着色器与两种普通滤镜的比较，细树枝放大两倍。 **bilinear** 和 **ewa_lanczos** 较柔和，着色器使树枝更突出。

![同样的比较，使用文字](images/shader-upscalers-lettering-719x355.webp)

同样的比较，使用文字。着色器的边缘比 **ewa_lanczos** 更锐利。

![缩小着色器，从 4K 缩小的细树枝](images/shader-downscalers-719x174.webp)

缩小着色器，从 4K 缩小的细树枝。 **SSimDownscaler** 对比最强， **DPID** 保留许多细枝，不使用着色器的 **mitchell** 最柔和。

| 情况 | 设置 | 检查要点 |
| --- | --- | --- |
| 在大屏幕上播放旧动漫 DVD。 | [Anime4K CNN 2x M](#shaders-anime4k-cnn-2x-m)或 [ArtCNN C4F16](#shaders-artcnn-c4f16)。 | 线条应当干净。用 Ctrl+J 检查渲染时间。 |
| 在 4K 电视上播放旧真人 DVD 或 720p 文件。 | [FSRCNNX 2x](#shaders-fsrcnnx-2x)或 [RAVU Zoom AR R2](#shaders-ravu-zoom-ar-r2)。 | 头发和织物应更细腻，且没有人工光晕。 |
| 晚上用手机拍摄的视频噪点很多。 | [NLMeans](#shaders-nlmeans)。 | 细纹理和胶片颗粒应保留。 |
| 暗部有彩色斑块跳动。 | [色度降噪](#shaders-chroma-denoise)。 | 细小的彩色细节不应糊掉。 |
| 流媒体文件的暗色渐变有阶梯。 | [hdeband](#shaders-hdeband)或 [neo-f3kdb](#shaders-neo-f3kdb)。 | 也可以先试试“处理”页面中的[去色带](ZH-Processing.md#processing-debanding)。 |
| 旧胶片扫描，暗色物体周围有明亮轮廓。 | [FineDehalo](#shaders-finedehalo)。 | 原本应有的轮廓应保留。 |
| 画面略显柔和。 | [AMD CAS](#shaders-amd-cas)，使用较低强度。 | 过强会突出噪点和光晕。 |
| 画面平淡、发雾。 | [清晰度](#shaders-clarity)。 | 过强会使人脸显得生硬。 |
| 在 1080p 笔记本上播放 4K 视频。 | [SSimDownscaler](#shaders-ssimdownscaler)，缩小器选择 **mitchell**。 | 平移时细密图案不应闪烁。 |
| 红色文字或红色衣物的颜色边缘模糊。 | [KrigBilateral](#shaders-krigbilateral)或 [CfL Prediction](#shaders-cfl-prediction)。 | 颜色边缘应与轮廓对齐。 |
| 想快速对比着色器的效果。 | [禁用所有着色器](#shaders-chain-controls-disable-all-shaders)，最好设置[快捷键](ZH-Shortcuts.md)。 | 顺序和数值会保留。 |

<a id="shaders-chain-controls"></a>

## 滤镜链控制

着色器在何时运行取决于其处理阶段。有些只在放大或缩小画面时运行。请每次只对比一种效果。

| 设置 | 作用 |
| --- | --- |
| <a id="shaders-chain-controls-disable-all-shaders"></a>**禁用所有着色器** | 关闭整个内置着色器链，同时保留已保存的参数和顺序。在普通的着色器页面上，此操作显示为“全关”。 |

<a id="shaders-chain-controls-automatic-order"></a>

### 自动排序

**开启**时，自动排列同一处理阶段内的兼容着色器。**关闭**时，可手动选择已启用着色器的位置。为此请使用着色器设置中的 **链位置** 。

<a id="shaders-aiupscale-photo-2x"></a>

## AiUpscale Photo 2x

<a id="shaders-aiupscale-photo-2x-enabled"></a>

面向照片类内容的 2 倍放大，可选锐化。

![放大两倍的文字特写](images/shader-aiupscale-719x204.webp)

放大两倍的文字特写。选择 **On** （开启）时边缘更锐利，但会出现暗边。

| 设置 | 作用 |
| --- | --- |
| <a id="shaders-aiupscale-photo-2x-sharpen-sharp"></a>**锐化 (SHARP)** | **开启**时在放大过程中加入锐化。文字或皮肤可能显得更生硬。**关闭**时使用普通的放大版本。 |

<a id="shaders-aiupscale-photo-2x-chain-position"></a>

[链顺序](#shaders-chain-controls-automatic-order)决定已启用的着色器在其处理阶段中的位置。

<a id="shaders-amd-cas"></a>

## AMD CAS

<a id="shaders-amd-cas-enabled"></a>

对比度自适应锐化。请对比细纹理和硬边缘。

![柔和树叶的特写](images/shader-cas-717x224.webp)

柔和树叶的特写。选择 **On** （开启）时边缘更清晰。此处 **强度 (STR)** 为 1。

| 设置 | 作用 |
| --- | --- |
| <a id="shaders-amd-cas-strength-str"></a>**强度 (STR)** | 强度越高，边缘和纹理越清晰。过强会突出噪点并产生光晕。 |

<a id="shaders-amd-cas-chain-position"></a>

[链顺序](#shaders-chain-controls-automatic-order)决定已启用的着色器在其处理阶段中的位置。

<a id="shaders-anime4k-cnn-2x-m"></a>

## Anime4K CNN 2x M

<a id="shaders-anime4k-cnn-2x-m-enabled"></a>

面向手绘或动画内容的神经网络放大。

![放大两倍的动画特写](images/anime4k-721x358.webp)

放大两倍的动画特写。选择 **On** （开启）时，线条更锐利、更干净。

<a id="shaders-anime4k-cnn-2x-m-chain-position"></a>

[链顺序](#shaders-chain-controls-automatic-order)决定已启用的着色器在其处理阶段中的位置。

<a id="shaders-anti-ringing"></a>

## 抗振铃

<a id="shaders-anti-ringing-enabled"></a>

减少缩放留下的明亮或暗色轮廓。

![使用 lanczos 缩放的文字特写](images/shader-anti-ringing-721x204.webp)

使用 **lanczos** 缩放的文字特写。选择 **On** （开启）时暗边消失。

| 设置 | 作用 |
| --- | --- |
| <a id="shaders-anti-ringing-sample-taps-tap"></a>**采样抽头 (TAP)** | 改变估算局部画面上下限时的采样范围。范围越大，可接受的边缘数值会改变，采样开销也会增加。 |
| <a id="shaders-anti-ringing-strength-str"></a>**强度 (STR)** | 将抗振铃校正混入画面。数值越高，对过冲的限制越强，也可能降低缩放器带来的清晰度。 |

<a id="shaders-anti-ringing-chain-position"></a>

[链顺序](#shaders-chain-controls-automatic-order)决定已启用的着色器在其处理阶段中的位置。

<a id="shaders-artcnn-c4f16"></a>

## ArtCNN C4F16

<a id="shaders-artcnn-c4f16-enabled"></a>

神经网络放大。请检查线条、颜色边缘和 GPU 时间。

![放大两倍的文字和屋檐特写](images/artcnn-719x388.webp)

放大两倍的文字和屋檐特写。选择 **On** （开启）时，两者都比仅用 ewa_lanczos 锐利得多。

<a id="shaders-artcnn-c4f16-chain-position"></a>

[链顺序](#shaders-chain-controls-automatic-order)决定已启用的着色器在其处理阶段中的位置。

<a id="shaders-bilateral-denoise"></a>

## 双边降噪

<a id="shaders-bilateral-denoise-enabled"></a>

在降噪的同时考虑边缘处的亮度或颜色差异。

![带有细微噪点的画面特写](images/shader-bilateral-719x184.webp)

带有细微噪点的画面特写。选择 **On** （开启）时画面更干净。

![SR 为 0.05 和 0.3：越高，去除的噪点越多，但边缘越柔和](images/bilateral-strength-719x204.webp)

**SR** 为 0.05 和 0.3：越高，去除的噪点越多，但边缘越柔和。

| 设置 | 作用 |
| --- | --- |
| <a id="shaders-bilateral-denoise-sample-taps-tap"></a>**采样抽头 (TAP)** | 控制采样范围。着色器围绕中心在两个方向上循环；数值 5 并不表示总共只有五个采样。 |
| <a id="shaders-bilateral-denoise-ss-ss"></a>**空间 sigma (SS)** | 空间相似性的宽度。数值越高，较远的采样保留越多权重；数值越低，效果越集中在中心附近。 |
| <a id="shaders-bilateral-denoise-sr-sr"></a>**范围 sigma (SR)** | 亮度相似性的宽度。数值越高，亮度差异较大的采样也会混合在一起。 |

<a id="shaders-bilateral-denoise-chain-position"></a>

[链顺序](#shaders-chain-controls-automatic-order)决定已启用的着色器在其处理阶段中的位置。

<a id="shaders-cfl-prediction"></a>

## CfL Prediction

<a id="shaders-cfl-prediction-enabled"></a>

重建边缘处的颜色分辨率时，以亮度作为参考。

![红色文字，与大多数视频一样以较低的颜色分辨率保存](images/shader-cfl-719x192.webp)

红色文字，与大多数视频一样以较低的颜色分辨率保存。选择 **On** （开启）时边缘干净。

| 设置 | 作用 |
| --- | --- |
| <a id="shaders-cfl-prediction-chroma-offset-x-chroma-offset-x"></a>**色度 X 偏移 (chroma_offset_x)** | 预测色度时，在水平方向上偏移亮度参考。它可以补偿真实的错位；如果片源本来正确，则会造成错位。 |
| <a id="shaders-cfl-prediction-chroma-offset-y-chroma-offset-y"></a>**色度 Y 偏移 (chroma_offset_y)** | 预测色度时，在垂直方向上偏移亮度参考。它可以补偿真实的错位；如果片源本来正确，则会造成错位。 |
| <a id="shaders-cfl-prediction-distance-coeff-distance-coeff"></a>**距离系数 (distance_coeff)** | 控制参考权重随空间距离衰减的速度。数值越高，越偏重附近的采样；数值越低，较远的采样也会参与。 |
| <a id="shaders-cfl-prediction-intensity-coeff-intensity-coeff"></a>**强度系数 (intensity_coeff)** | 控制亮度差异降低参考权重的程度。数值越高，预测对亮度相似性的要求越严格，有助于保护边界，但参与平均的采样会减少。 |

<a id="shaders-cfl-prediction-chain-position"></a>

[链顺序](#shaders-chain-controls-automatic-order)决定已启用的着色器在其处理阶段中的位置。

<a id="shaders-chroma-denoise"></a>

## 色度降噪

<a id="shaders-chroma-denoise-enabled"></a>

减少颜色噪声。请检查细微的颜色过渡。

![带有彩色噪点的画面特写](images/shader-chroma-denoise-717x224.webp)

带有彩色噪点的画面特写。选择 **On** （开启）时色斑消失。此处 **阈值 (THR)** 为 25。

| 设置 | 作用 |
| --- | --- |
| <a id="shaders-chroma-denoise-threshold-thr"></a>**阈值 (THR)** | 控制色度噪声的阈值，采用着色器的 0–255 刻度。它针对不想要的彩色斑点或颜色波动，而不是主要用于去除单色颗粒。 |

<a id="shaders-chroma-denoise-chain-position"></a>

[链顺序](#shaders-chain-controls-automatic-order)决定已启用的着色器在其处理阶段中的位置。

<a id="shaders-clarity"></a>

## 清晰度

<a id="shaders-clarity-enabled"></a>

增强局部对比度。阴影和高光有各自的强度控制。

![灰蒙蒙的画面](images/shader-clarity-719x224.webp)

灰蒙蒙的画面。选择 **On** （开启）时树叶和砖块更突出。此处 **强度 (STR)** 和 **阴影强度 (STRD)** 为 1。

| 设置 | 作用 |
| --- | --- |
| <a id="shaders-clarity-radius-rad"></a>**半径 (RAD)** | 选择用于分离局部对比度细节的模糊范围预设。此整数是着色器预设，不直接等于像素半径。 |
| <a id="shaders-clarity-shift-shift"></a>**位移 (SHIFT)** | 在模糊计算中放大采样偏移，改变局部对比度效果的空间尺度。偏移越大，离每个像素越远。 |
| <a id="shaders-clarity-strength-str"></a>**强度 (STR)** | 局部对比度增强的总体强度。它可以突出形状和纹理，但过强会改变原本柔和的观感，并突出压缩痕迹。 |
| <a id="shaders-clarity-shadow-strength-strd"></a>**阴影强度 (STRD)** | 控制较暗区域的效果强度。校正越多，越可能暴露噪点并破坏平滑的暗部渐变。 |
| <a id="shaders-clarity-highlight-strength-strl"></a>**高光强度 (STRL)** | 控制明亮区域的效果强度。局部对比度过强时，高光可能出现光晕或过多纹理。 |
| <a id="shaders-clarity-bm-bm"></a>**BM (BM)** | 选择混合公式：1 柔光、2 叠加、3 强光、4 正片叠底、5 亮光、6 线性光、7 相加。数字表示模式，不代表质量或强度等级。 |
| <a id="shaders-clarity-cd-cd"></a>**CD (CD)** | 暗部的色调保护边界，采用着色器的 0–255 刻度。遮罩以此边界为准，使暗部的效果逐渐减弱。 |
| <a id="shaders-clarity-cl-cl"></a>**CL (CL)** | 亮部的色调保护边界。接近亮端的数值以此边界为准，效果逐渐减弱。 |
| <a id="shaders-clarity-debug-view-debug"></a>**调试视图 (DEBUG)** | 0 为正常画面，1 为提取的清晰度细节中间结果，2 为保护遮罩。在这些模式下出现灰色或异常画面属于正常现象。 |
| <a id="shaders-clarity-halo-guard-halo-guard"></a>**光晕抑制 (HALO_GUARD)** | 限制硬边缘旁边的效果，避免旁边的平坦区域出现亮或暗的光晕。1 为完全抑制，也是默认值；0 为关闭。 |

<a id="shaders-clarity-chain-position"></a>

[链顺序](#shaders-chain-controls-automatic-order)决定已启用的着色器在其处理阶段中的位置。

<a id="shaders-cunny-2x12-ds"></a>

## CuNNy 2x12 DS

<a id="shaders-cunny-2x12-ds-enabled"></a>

神经网络放大。请检查细线和 GPU 时间。

![放大两倍的文字特写](images/shader-cunny-719x204.webp)

放大两倍的文字特写。选择 **On** （开启）时边缘更锐利且干净。

<a id="shaders-cunny-2x12-ds-chain-position"></a>

[链顺序](#shaders-chain-controls-automatic-order)决定已启用的着色器在其处理阶段中的位置。

<a id="shaders-dpid"></a>

## DPID

<a id="shaders-dpid-enabled"></a>

缩小画面时保留细节。请检查运动中的图案。

![缩小后的文字特写](images/shader-dpid-719x192.webp)

缩小后的文字特写。选择 **On** （开启）时边缘更硬朗清晰。

![LBD 为 0 和 2.5：越高，边缘越硬朗](images/dpid-detail-721x220.webp)

**LBD** 为 0 和 2.5：越高，边缘越硬朗。

| 设置 | 作用 |
| --- | --- |
| <a id="shaders-dpid-lbd-lbd"></a>**LBD (LBD)** | 控制采样差异对保细节权重影响程度的指数。0 表示这部分计算使用均匀权重；数值越大，越突出与局部参考差异较大的采样。 |

<a id="shaders-dpid-chain-position"></a>

[链顺序](#shaders-chain-controls-automatic-order)决定已启用的着色器在其处理阶段中的位置。

<a id="shaders-finedehalo"></a>

## FineDehalo

<a id="shaders-finedehalo-enabled"></a>

减少边缘处的光晕。请检查暗色物体周围的亮轮廓。

![带有亮光晕的手绘眼睛特写](images/shader-finedehalo-717x224.webp)

带有亮光晕的手绘眼睛特写。选择 **On** （开启）时光晕几乎消失。此处 **亮光晕强度 (STR_B)** 为 2，两个半径为 3。

| 设置 | 作用 |
| --- | --- |
| <a id="shaders-finedehalo-horizontal-radius-rx"></a>**水平半径 (RX)** | 设定用于识别和减少边缘光晕的水平范围。数值越大，可处理越宽的光晕，但也可能影响更大范围的真实细节。 |
| <a id="shaders-finedehalo-vertical-radius-ry"></a>**垂直半径 (RY)** | 设定用于识别和减少边缘光晕的垂直范围。数值越大，可处理越宽的光晕，但也可能影响更大范围的真实细节。 |
| <a id="shaders-finedehalo-strong-edge-low-thmi"></a>**强边缘低 (THMI)** | 强边缘遮罩的下限阈值。低于此值的部分视为较弱的边缘；上限阈值决定过渡的终点。 |
| <a id="shaders-finedehalo-strong-edge-high-thma"></a>**强边缘高 (THMA)** | 强边缘遮罩的上限阈值。它与“强边缘低”共同决定哪些边缘按强边缘处理。 |
| <a id="shaders-finedehalo-light-edge-low-thlimi"></a>**弱边缘低 (THLIMI)** | 较弱边缘遮罩的下限阈值，用于在去除光晕时区分和保护边缘结构。它改变遮罩的选择，不会提高整体亮度。 |
| <a id="shaders-finedehalo-light-edge-high-thlima"></a>**弱边缘高 (THLIMA)** | 较弱边缘遮罩的上限阈值。请与“弱边缘低”配合使用；上下限颠倒或相等都不是正常的设置。 |
| <a id="shaders-finedehalo-dark-halo-strength-str-d"></a>**暗光晕强度 (STR_D)** | 边缘旁暗光晕的校正量。暗光晕是原始边界之外不自然的暗色轮廓。 |
| <a id="shaders-finedehalo-bright-halo-strength-str-b"></a>**亮光晕强度 (STR_B)** | 亮光晕的校正量。过度锐化或已处理过的片源可能出现这种明亮轮廓。 |
| <a id="shaders-finedehalo-low-sensitivity-sens-l"></a>**低灵敏度 (SENS_L)** | 调整边缘和遮罩处理中低端的灵敏度。它用于塑造遮罩，不是一般的锐化强度。 |
| <a id="shaders-finedehalo-high-sensitivity-sens-h"></a>**高灵敏度 (SENS_H)** | 调整边缘和遮罩处理中高端的灵敏度。它与遮罩阈值相互影响，因此无法用固定的光晕去除百分比来描述。 |
| <a id="shaders-finedehalo-debug-view-debug"></a>**调试视图 (DEBUG)** | 用中间结果代替正常输出：0 为正常画面；1 显示外部遮罩；2 显示收缩与平滑的中间结果；3 显示边缘检测；4 显示强边缘遮罩。这些是诊断画面，不是观看模式。 |

<a id="shaders-finedehalo-chain-position"></a>

[链顺序](#shaders-chain-controls-automatic-order)决定已启用的着色器在其处理阶段中的位置。

<a id="shaders-fsrcnnx-2x"></a>

## FSRCNNX 2x

<a id="shaders-fsrcnnx-2x-enabled"></a>

用于 2 倍放大的神经网络放大。

![放大两倍的文字特写](images/shader-fsrcnnx-719x204.webp)

放大两倍的文字特写。选择 **On** （开启）时边缘更锐利。

<a id="shaders-fsrcnnx-2x-chain-position"></a>

[链顺序](#shaders-chain-controls-automatic-order)决定已启用的着色器在其处理阶段中的位置。

<a id="shaders-guided-detail-enhance"></a>

## 引导细节增强

<a id="shaders-guided-detail-enhance-enabled"></a>

突出局部细节。请留意纹理和轮廓的变化。

![柔和树叶的特写](images/shader-guided-detail-717x224.webp)

柔和树叶的特写。选择 **On** （开启）时叶脉和边缘更突出。此处 **强度 (STR)** 为 2。

| 设置 | 作用 |
| --- | --- |
| <a id="shaders-guided-detail-enhance-radius-rad"></a>**半径 (RAD)** | 设定引导滤波基础层的范围。范围越大，分离出的细节尺度会改变，参与计算的区域也越大。 |
| <a id="shaders-guided-detail-enhance-regularization-eps"></a>**正则化 (EPS)** | 控制基础层跟随局部边缘的程度。正则化越大，基础层越平滑，对微小变化越不敏感，提取的细节也随之改变。 |
| <a id="shaders-guided-detail-enhance-subsampling-subsam"></a>**子采样 (SUBSAM)** | 改变引导滤波计算中的子采样。数值越高，部分计算的工作量越小，但空间精度也越低。 |
| <a id="shaders-guided-detail-enhance-strength-str"></a>**强度 (STR)** | 控制将多少提取的细节加回画面。数值越高，纹理、噪点和光晕可能一起被突出。 |
| <a id="shaders-guided-detail-enhance-halo-guard-halo-guard"></a>**光晕抑制 (HALO_GUARD)** | 限制硬边缘旁边的效果，避免旁边的平坦区域出现亮或暗的光晕。1 为完全抑制，也是默认值；0 为关闭。 |

<a id="shaders-guided-detail-enhance-chain-position"></a>

[链顺序](#shaders-chain-controls-automatic-order)决定已启用的着色器在其处理阶段中的位置。

<a id="shaders-hdeband"></a>

## hdeband

<a id="shaders-hdeband-enabled"></a>

平滑渐变中的阶梯。请检查暗部过渡和胶片颗粒。

![昏暗的夜空，此处已提亮](images/shader-hdeband-719x194.webp)

昏暗的夜空，此处已提亮。选择 **On** （开启）时色阶消失。

![半径 为 4 和 32：较大的半径可消除宽色阶](images/hdeband-radius-719x194.webp)

**半径** 为 4 和 32：较大的半径可消除宽色阶。此处已提亮。

| 设置 | 作用 |
| --- | --- |
| <a id="shaders-hdeband-s-s"></a>**S (S)** | 设定参考权重的空间衰减。数值越大，远处采样的作用减弱得越多。 |
| <a id="shaders-hdeband-si-si"></a>**SI (SI)** | 设定亮度差异的衰减。数值越高，对亮度相似性的要求越严格，不同采样之间的混合越少。 |
| <a id="shaders-hdeband-sr-sr"></a>**范围 sigma (SR)** | 设定方向搜索继续进行的下限。数值越高，搜索越容易越过未通过平坦段测试的采样继续进行。 |
| <a id="shaders-hdeband-sw-sw"></a>**SW (SW)** | 设定中心采样自身的权重。数值越高，结果越接近原始像素，周围采样能带来的变化通常越小。 |
| <a id="shaders-hdeband-radius-radius"></a>**半径 (RADIUS)** | 控制着色器向外搜索的步数。稀疏性会改变步距，因此此数值本身并不等于以像素计的最大距离。 |
| <a id="shaders-hdeband-sparsity-sparsity"></a>**稀疏性 (SPARSITY)** | 控制相邻参考位置之间的间隔。数值越大，相同步数覆盖的范围越广，而不是增加更密集的采样。 |
| <a id="shaders-hdeband-directions-directions"></a>**方向 (DIRECTIONS)** | 选择使用多少个搜索方向。着色器最多支持八个水平、垂直和对角方向。 |
| <a id="shaders-hdeband-run-start-run-start"></a>**运行起始 (RUN_START)** | **开启**时，搜索开始即假定处于平坦段。**关闭**时，由着色器根据最初的采样来判断。 |
| <a id="shaders-hdeband-tolerance-tolerance"></a>**容差 (TOLERANCE)** | 设定相邻采样的变化在多大范围内仍算作平坦段。容差越大，可接受的微小变化越多，纹理或噪点也可能被当作色带的一部分。 |

<a id="shaders-hdeband-chain-position"></a>

[链顺序](#shaders-chain-controls-automatic-order)决定已启用的着色器在其处理阶段中的位置。

<a id="shaders-krigbilateral"></a>

## KrigBilateral

<a id="shaders-krigbilateral-enabled"></a>

以边缘为参考重建颜色分辨率。

![红色文字，与大多数视频一样以较低的颜色分辨率保存](images/shader-krigbilateral-719x192.webp)

红色文字，与大多数视频一样以较低的颜色分辨率保存。选择 **On** （开启）时边缘干净。

<a id="shaders-krigbilateral-chain-position"></a>

[链顺序](#shaders-chain-controls-automatic-order)决定已启用的着色器在其处理阶段中的位置。

<a id="shaders-neo-f3kdb"></a>

## neo-f3kdb

<a id="shaders-neo-f3kdb-enabled"></a>

减少色带的另一种方法，可选择添加颗粒。

![昏暗的夜空，此处已提亮](images/shader-neo-f3kdb-719x194.webp)

昏暗的夜空，此处已提亮。选择 **On** （开启）时色阶消失。此处三个阈值均为 0.05。

![颗粒 为 0 和 0.04：越高，加入的可见噪点越多](images/f3kdb-grain-719x194.webp)

**颗粒** 为 0 和 0.04：越高，加入的可见噪点越多。此处已提亮。

| 设置 | 作用 |
| --- | --- |
| <a id="shaders-neo-f3kdb-range-range"></a>**范围 (RANGE)** | 设定随机参考采样的空间范围。范围越大，可处理越宽的色带，但可能越过真实的图像边界。 |
| <a id="shaders-neo-f3kdb-grain-grain"></a>**颗粒 (GRAIN)** | 由此着色器添加合成颗粒。它可以掩盖残留的阶梯，但也会改变干净的画面，并不是恢复原有的胶片纹理。 |
| <a id="shaders-neo-f3kdb-grad-grad"></a>**梯度 (GRAD)** | **开启**时根据局部梯度调整阈值。**关闭**时直接使用设定的阈值。 |
| <a id="shaders-neo-f3kdb-average-threshold-thr-avg"></a>**平均阈值 (THR_AVG)** | 中心像素与参考采样平均值之差的阈值。阈值越大，允许的差异越多，校正越强，纹理被抹平的风险也越高。 |
| <a id="shaders-neo-f3kdb-maximum-threshold-thr-max"></a>**最大阈值 (THR_MAX)** | 针对差异最大的参考采样的阈值。它有助于防止差别很大的相邻像素参与校正。 |
| <a id="shaders-neo-f3kdb-middle-threshold-thr-mid"></a>**中间阈值 (THR_MID)** | 用于成对参考或二阶差分测试的阈值。它有助于区分平滑的局部关系和应当保留的结构。 |
| <a id="shaders-neo-f3kdb-combined-threshold-thr-all"></a>**组合阈值 (THR_ALL)** | **开启**时，最大值和成对测试也使用平均阈值。**关闭**时，每项测试使用各自的阈值。 |
| <a id="shaders-neo-f3kdb-ab-ab"></a>**AB (AB)** | 梯度自适应时阈值提升的倍数。启用梯度自适应后，它决定在梯度通过一致性测试的位置阈值放宽多少。 |
| <a id="shaders-neo-f3kdb-am-am"></a>**AM (AM)** | 为自适应提升比较梯度方向时的容差。它是内部的归一化比较值，不是以度为单位的角度。 |

<a id="shaders-neo-f3kdb-chain-position"></a>

[链顺序](#shaders-chain-controls-automatic-order)决定已启用的着色器在其处理阶段中的位置。

<a id="shaders-nlmeans"></a>

## NLMeans

<a id="shaders-nlmeans-enabled"></a>

利用相似的图像区域降噪。请检查颗粒和细纹理是否保留。

![带有细微噪点的画面特写](images/nlmeans-719x204.webp)

带有细微噪点的画面特写。选择 **On** （开启）时，天空和路牌变得平滑，文字仍然锐利。

| 设置 | 作用 |
| --- | --- |
| <a id="shaders-nlmeans-reference-mode-ref"></a>**参考模式 (REF)** | **关闭**时使用基本的 NLMeans 方法。**开启**时增加内部参考计算来引导降噪。 |

<a id="shaders-nlmeans-chain-position"></a>

[链顺序](#shaders-chain-controls-automatic-order)决定已启用的着色器在其处理阶段中的位置。

<a id="shaders-pixelclipper"></a>

## PixelClipper

<a id="shaders-pixelclipper-enabled"></a>

限制局部像素过冲。请检查细边缘和高光。

![使用 lanczos 放大的文字特写](images/shader-pixelclipper-717x214.webp)

使用 **lanczos** 放大的文字特写。选择 **On** （开启）时暗边消失。

| 设置 | 作用 |
| --- | --- |
| <a id="shaders-pixelclipper-image-sampling-mode-taps-scale"></a>**图像采样模式 (TAPS_scale)** | **关闭**时用四个采样估算图像边缘的上下限。**开启**时用十二个采样覆盖更大的范围，GPU 开销更高。 |
| <a id="shaders-pixelclipper-chroma-sampling-mode-taps-cscale"></a>**色度采样模式 (TAPS_cscale)** | **关闭**时用四个采样估算颜色边缘的上下限。**开启**时用十二个采样，GPU 开销更高。 |
| <a id="shaders-pixelclipper-upscaling-limit-clip-scale"></a>**放大限制 (CLIP_scale)** | 控制图像放大时的截断校正。它根据局部采样范围限制缩放过冲。 |
| <a id="shaders-pixelclipper-chroma-limit-clip-cscale"></a>**色度限制 (CLIP_cscale)** | 控制色度放大时的截断校正。它根据局部采样范围限制缩放过冲。 |
| <a id="shaders-pixelclipper-downscaling-limit-clip-dscale"></a>**缩小限制 (CLIP_dscale)** | 控制图像缩小时的截断校正。它根据局部采样范围限制缩放过冲。 |

<a id="shaders-pixelclipper-chain-position"></a>

[链顺序](#shaders-chain-controls-automatic-order)决定已启用的着色器在其处理阶段中的位置。

<a id="shaders-ravu-zoom-ar-r2"></a>

## RAVU Zoom AR R2

![放大两倍的细树枝](images/shader-ravu-zoom-ar-r2-721x222.webp)

放大两倍的细树枝。选择 **Off** （关闭）时由 **ewa_lanczos** 放大。选择 **On** （开启）时树枝更清晰。

<a id="shaders-ravu-zoom-enabled"></a>

<a id="shaders-ravu-zoom"></a>

带边缘保护的放大。请检查细轮廓是否有光晕。

<a id="shaders-ravu-zoom-ar-r2-chain-position"></a>

<a id="shaders-ravu-zoom-chain-position"></a>

[链顺序](#shaders-chain-controls-automatic-order)决定已启用的着色器在其处理阶段中的位置。

<a id="shaders-ravu-zoom-ar-r3"></a>

## RAVU Zoom AR R3

半径为 3 并带抗振铃的 RAVU 放大。

![放大两倍的细树枝](images/shader-ravu-zoom-ar-r3-721x222.webp)

放大两倍的细树枝。选择 **Off** （关闭）时由 **ewa_lanczos** 放大。选择 **On** （开启）时树枝更清晰。

<a id="shaders-ravu-zoom-ar-r3-chain-position"></a>

[链顺序](#shaders-chain-controls-automatic-order)决定已启用的着色器在其处理阶段中的位置。

<a id="shaders-ravu-zoom-r3"></a>

## RAVU Zoom R3

半径为 3 的 RAVU 放大。

![放大两倍的细树枝，无抗振铃](images/shader-ravu-zoom-r3-721x222.webp)

放大两倍的细树枝，无抗振铃。选择 **On** （开启）时树枝对比最强，但也会出现亮边。

<a id="shaders-ravu-zoom-r3-chain-position"></a>

[链顺序](#shaders-chain-controls-automatic-order)决定已启用的着色器在其处理阶段中的位置。

<a id="shaders-ssimdownscaler"></a>

## SSimDownscaler

<a id="shaders-ssimdownscaler-enabled"></a>

缩小画面时利用局部图像细节。可从 Mitchell 开始。“过度锐化 (THR)”会额外增加锐化。

![缩小后的文字特写](images/shader-ssimdownscaler-719x192.webp)

缩小后的文字特写。选择 **On** （开启）时边缘对比更强。

| 设置 | 作用 |
| --- | --- |
| <a id="shaders-ssimdownscaler-oversharp-thr"></a><a id="shaders-ssimdownscaler-threshold-thr"></a>**过度锐化 (THR)** | 调整结构校正中与过度锐化相关的部分，以及调试视图所用的阈值。它不是一般的噪声阈值。 |
| <a id="shaders-ssimdownscaler-anti-ringing-ar"></a><a id="shaders-ssimdownscaler-ar"></a>**抗振铃 (AR)** | **关闭（默认）。** 开启时限制硬边缘处的光晕，但会占用更多 GPU。强度跟随[全局抗振铃](ZH-Scaling.md#scaling-filters-global-anti-ringing)。 |
| <a id="shaders-ssimdownscaler-debug-view-debug"></a>**调试视图 (DEBUG)** | **开启**时用红色和蓝色显示校正，供诊断使用。**关闭**时显示正常缩放的视频。 |

<a id="shaders-ssimdownscaler-chain-position"></a>

[链顺序](#shaders-chain-controls-automatic-order)决定已启用的着色器在其处理阶段中的位置。

<a id="shaders-shader-list-and-custom-files"></a>

## 着色器列表与自定义文件

<a id="eigene-shader"></a>

在列表中开启或关闭着色器。**全关**便于对比。**重置着色器**恢复所选着色器的设置。**Ctrl+J** 会显示仍在准备中的着色器。

## 添加自己的着色器

将兼容 mpv 的 **.glsl** 或 **.hook** 文件放入 FrankyRenderer.ax 旁边的 **shaders\Custom** 文件夹。带有 **input.conf** 的着色器包请完整解压，并保留文件夹结构。渲染器会显示可用的参数。着色器必须支持当前视频和处理阶段。

内置着色器位于 **shaders\PlayKit**。从该文件夹删除文件后，它也会从列表中消失。更新安装包可能会恢复内置文件。

---

[← HDR 与色彩映射](ZH-HDR-and-Color-Mapping.md) · [配置文件 →](ZH-Profiles.md)
