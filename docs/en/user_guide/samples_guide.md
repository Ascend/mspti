# msPTI Tool Sample Guide

## 1. Overview

This document provides msPTI sample sets to help you understand and use the msPTI tool.

## 2. Supported Products

> [!NOTE]
>
> For details about Ascend product models, see [Ascend Product Models](https://www.hiascend.com/document/detail/en/AscendFAQ/ProduTech/productform/hardwaredesc_0001.html).

<!-- npu="950" id1 -->
- Ascend 950PR and 950DT products: supported
<!-- end id1 -->
<!-- npu="A3" id2 -->
- Atlas A3 products: supported
<!-- end id2 -->
<!-- npu="910b" id3 -->
- Atlas A2 products: supported
<!-- end id3 -->
<!-- npu="310b" id4 -->
- Atlas 200I/500 A2 inference products: supported
<!-- end id4 -->
<!-- npu="310p" id5 -->
- Atlas inference products: not supported
<!-- end id5 -->
<!-- npu="910" id6 -->
- Atlas training products: not supported
<!-- end id6 -->

## 3. Preparations

**Environment Preparation**

- For hardware environment requirements, see [Ascend Product Models](https://www.hiascend.com/document/detail/en/AscendFAQ/ProduTech/productform/hardwaredesc_0001.html).

- For details about the software environment, see [CANN Quick Installation](https://www.hiascend.com/en/cann/download) to install the CANN Toolkit and ops operator package of the corresponding version and configure the CANN environment variables.
- The msPTI Python API samples depend on the PyTorch framework and TorchNPU plugin. Ensure that they are installed. For details, see [TorchNPU Software Installation](https://www.hiascend.com/en-sg/en/developer/software/ai-frameworks/pytorch/download).

**Constraints**

- The msPTI tool cannot be used together with any other performance data collection tools. Otherwise, the collected data will be lost.

- Enabling the msPTI tool occupies device-side on-chip memory. Ensure that the target device to be profiled reserves at least 40 MB of memory.

## 4. msPTI Sample Set

This section provides examples of using msPTI APIs for users to understand how to use msPTI APIs.

**Building and Executing Samples<a name="zh-cn_topic_0000002257378834_section6122533557"></a>**

1. After installing the CANN software, log in to the environment as the CANN running user and run the `source ${install_path}/set_env.sh` command to set environment variables. In the preceding command, `${install_path}` indicates the path where the installed CANN software files are stored, for example, `/usr/local/Ascend/cann`.
   Example:

   ```bash
   source /usr/local/Ascend/cann/set_env.sh
   ```

2. Go to the sample directory.

   The msPTI sample code is integrated in the CANN Toolkit development kit, which is stored in `${install_path}/tools/mspti/samples`.

   Replace `${install_path}` with the path where the installed CANN software files are stored. For example, if you install as the `root` user, the path is `/usr/local/Ascend/cann`.

   Example:

   ```bash
   cd ${install_path}/tools/mspti/samples/callback_domain
   ```

3. Run the `sample_run.sh` script in the corresponding sample directory.

   ```bash
   bash sample_run.sh
   ```

The following table describes the samples provided currently.

| Sample Directory                                             | API Type            | Applicable Scenario                                          | Description                                                  |
| ------------------------------------------------------------ | ------------------- | ------------------------------------------------------------ | ------------------------------------------------------------ |
| [pm_sampling](../../../samples/pm_sampling)                  | PM Sampling API     | Sampling of all available metrics and image reading          | Demonstrates querying metrics, creating and configuring a session, decoding images, displaying results per instance, and draining data after stopping. |
| [callback_domain](../../../samples/callback_domain)          | Callback API        | Runtime API callback interception and pre-/post-processing   | Demonstrates subscribing to a specified domain using `msptiEnableDomain` and executing callback logic before and after API calls. |
| [callback_finalize](../../../samples/callback_finalize)      | Callback API        | Unloading a profiling session and starting a new session     | Demonstrates calling `msptiFinalize` to unload msPTI while the process continues running and callback dispatching stops, and resuming collection when a new session is started. |
| [callback_mstx](../../../samples/callback_mstx)              | Callback API + MSTX | Launch Kernel path instrumentation and context pass-through  | Demonstrates combined profiling with Callback and MSTX, as well as passing configuration or runtime parameters through `userdata`. |
| [mspti_activity](../../../samples/mspti_activity)            | Activity API        | Basic activity data profiling and buffer handling            | Demonstrates the profiling workflow for activity data such as kernels and memory, as well as the allocation, consumption, and management of activity buffers. |
| [mspti_correlation](../../../samples/mspti_correlation)      | Activity API        | Correlation analysis between API delivery and kernel execution | Demonstrates using `correlationId` to correlate Runtime API records with kernel execution records. |
| [mspti_external_correlation](../../../samples/mspti_external_correlation) | Activity API        | Cross-layer call chain correlation analysis                  | Demonstrates pushing and popping external correlation IDs to link call relationships across different layers. |
| [mspti_hccl_activity](../../../samples/mspti_hccl_activity)  | Activity API        | HCCL communication profiling and analysis                    | Demonstrates enabling HCCL-related activity profiling and obtaining communication operator data. |
| [mspti_mstx_activity_domain](../../../samples/mspti_mstx_activity_domain) | Activity API + MSTX | Domain-level instrumentation profiling control               | Demonstrates dynamically enabling and disabling instrumentation profiling by `mstxDomain` to control the profiling scope and performance overhead. |
| [python_monitor](../../../samples/python_monitor)            | Python API          | Compute and communication duration profiling in Python scenarios | Demonstrates using `KernelMonitor` and `CommunicationMonitor` to obtain duration data for compute and communication operators. |
| [python_mstx_monitor](../../../samples/python_mstx_monitor)  | Python API + MSTX   | Custom instrumentation analysis in Python scenarios          | Demonstrates using `MstxMonitor` to profile the instrumentation duration of specified operators or code segments. |

## Additional Notes

- [`common`](../../../samples/common) is the common header directory for samples and is not a standalone runnable sample.
- Python samples additionally depend on PyTorch and the `torch_npu` plugin.
