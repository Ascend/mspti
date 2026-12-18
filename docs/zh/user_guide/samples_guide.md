# msPTI工具样例指南

## 1. 简介

本文通过提供msPTI样例集的方式，供用户理解使用msPTI工具。

## 2. 产品支持情况

> [!NOTE]
>
> 昇腾产品的具体型号，请参见《[昇腾产品形态说明](https://www.hiascend.com/document/detail/zh/Glossary/productform/hardwaredesc_0001.html)》。

<!-- npu="950" id1 -->
- Ascend 950PR&950DT系列产品：支持
<!-- end id1 -->
<!-- npu="A3" id2 -->
- Atlas A3系列产品：支持
<!-- end id2 -->
<!-- npu="910b" id3 -->
- Atlas A2系列产品：支持
<!-- end id3 -->
<!-- npu="310b" id4 -->
- Atlas 200I/500 A2推理产品：支持
<!-- end id4 -->
<!-- npu="310p" id5 -->
- Atlas推理系列产品：不支持
<!-- end id5 -->
<!-- npu="910" id6 -->
- Atlas训练系列产品：不支持
<!-- end id6 -->

## 3. 使用前准备

**环境准备**

- 硬件环境请参见《[昇腾产品形态说明](https://www.hiascend.com/document/detail/zh/Glossary/productform/hardwaredesc_0001.html)》。

- 软件环境请参见《[CANN快速安装](https://www.hiascend.com/zh/cann/download)》安装配套版本的CANN Toolkit开发套件包和ops算子包并配置CANN环境变量。
- msPTI Python API部分的样例依赖于PyTorch框架和TorchNPU插件，请确保安装，具体请参见《[TorchNPU软件安装](https://www.hiascend.com/zh/developer/software/ai-frameworks/pytorch/download)》。

**约束**

- msPTI工具不可与任何其他性能数据采集工具同时使用，否则会导致采集的数据丢失。

- 启用msPTI工具会占用Device侧HBM显存，请保证要采集的目标卡预留至少40M显存空间。

## 4. msPTI样例集

本节提供msPTI各种接口的使用样例，供用户理解使用msPTI接口。

**构建样例执行<a name="zh-cn_topic_0000002257378834_section6122533557"></a>**

1. 安装CANN软件后，需要以CANN运行用户登录环境，执行`source /${install_path}/set_env.sh`命令设置环境变量。其中`${install_path}`为CANN软件安装后文件存储路径，例如：/usr/local/Ascend/cann。
   示例如下：

   ```bash
   source /usr/local/Ascend/cann/set_env.sh
   ```

2. 进入样例目录。

   msPTI样例代码集成在CANN Toolkit开发套件包中，路径为`${install_path}/tools/mspti/samples`。

   $\{install\_path\}请替换为CANN软件安装后文件存储路径。以root安装举例，则安装后文件存储路径为：/usr/local/Ascend/cann。

   示例如下：

   ```bash
   cd ${install_path}/tools/mspti/samples/callback_domain
   ```

3. 执行对应样例目录下的`sample_run.sh`。

   ```bash
   bash sample_run.sh
   ```

下表为当前提供的样例介绍：

| 样例目录                                                     | 接口类型            | 适用场景                           | 说明                                                         |
| ------------------------------------------------------------ | ------------------- | ---------------------------------- | ------------------------------------------------------------ |
| [pm_sampling](../../../samples/pm_sampling)                  | PM Sampling API     | 全部可用指标的采样及镜像读取       | 演示查询指标、创建和配置会话、镜像解码、逐实例展示及停止后排空。 |
| [callback_domain](../../../samples/callback_domain)          | Callback API        | Runtime API 回调拦截与前后处理     | 演示通过 `msptiEnableDomain` 订阅指定 domain，并在 API 调用前后执行回调逻辑。 |
| [callback_finalize](../../../samples/callback_finalize)      | Callback API        | 采集会话的卸载与新会话启动         | 演示调用 `msptiFinalize` 卸载 MSPTI 后进程继续运行、回调停止分发，以及再次开启会话时恢复采集。 |
| [callback_mstx](../../../samples/callback_mstx)              | Callback API + MSTX | Launch Kernel 路径打点与上下文透传 | 演示 Callback 与 MSTX 联合采集，以及通过 `userdata` 透传配置或运行参数。 |
| [mspti_activity](../../../samples/mspti_activity)            | Activity API        | 基础活动数据采集与缓冲区处理       | 演示 Kernel、Memory 等活动数据采集流程，以及 Activity Buffer 的申请、消费与管理。 |
| [mspti_correlation](../../../samples/mspti_correlation)      | Activity API        | API 下发与 Kernel 执行关联分析     | 演示利用 `correlationId` 建立 Runtime API 与 Kernel 执行记录之间的关联关系。 |
| [mspti_external_correlation](../../../samples/mspti_external_correlation) | Activity API        | 跨层调用链路关联分析               | 演示外部关联 ID 的压栈与出栈机制，用于串联不同层级的调用关系。 |
| [mspti_hccl_activity](../../../samples/mspti_hccl_activity)  | Activity API        | HCCL 通信行为采集与分析            | 演示开启 HCCL 相关活动采集并获取通信算子数据。               |
| [mspti_mstx_activity_domain](../../../samples/mspti_mstx_activity_domain) | Activity API + MSTX | 域级打点采集控制                   | 演示按 `mstxDomain` 动态启停打点采集，以控制采集范围和性能开销。 |
| [python_monitor](../../../samples/python_monitor)            | Python API          | Python 场景下的计算与通信耗时采集  | 演示使用 `KernelMonitor` 和 `CommunicationMonitor` 获取计算算子与通信算子的耗时数据。 |
| [python_mstx_monitor](../../../samples/python_mstx_monitor)  | Python API + MSTX   | Python 场景下的自定义打点分析      | 演示使用 `MstxMonitor` 采集指定算子或代码段的打点耗时。      |

## 补充说明

- [`common`](../../../samples/common) 为样例公共头文件目录，不是独立可运行样例。
- Python 样例额外依赖 PyTorch 和 `torch_npu` 插件。
