# msptiPmSamplingSetConfig<a name="ZH-CN_TOPIC_0000002100000102"></a>

## Supported Products<a name="section8178181118225"></a>

> [!NOTE]
>
> For details about specific Ascend product models, see [Ascend Product Models](https://www.hiascend.com/document/detail/en/AscendFAQ/ProduTech/productform/hardwaredesc_0001.html).

<!-- npu="950" id1 -->
- Ascend 950PR/Ascend 950DT products: supported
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

## Description<a name="section20806203412478"></a>

Configures the metric set, sampling interval, and hardware buffer of a PM sampling session.

This API can be called in the Created, Configured, or Stopped state. Calling it in the Running state returns `MSPTI_ERROR_INVALID_OPERATION`. Reconfiguring a Stopped session clears its pending sample queue, since the metric set may change and old samples do not match the new entry layout.

## Function Prototype<a name="section1121883194711"></a>

```cpp
msptiResult msptiPmSamplingSetConfig(msptiPmSamplingSetConfigParams *params)
```

## Parameter Description<a name="section11506138144714"></a>

**Table 1** Parameter Description

|Parameter|Input/Output|Description|
|--|--|--|
|params|Input|Pointer of the msptiPmSamplingSetConfigParams type.|
|params.structSize|Input|Struct size, set to sizeof(msptiPmSamplingSetConfigParams).|
|params.pPriv|Input|Private pointer passed through as is. Set it to NULL.|
|params.pPmSamplingObject|Input|PM sampling object.|
|params.numMetrics|Input|Number of metrics to collect.|
|params.pMetricIds|Input|Array of metric IDs. Set the elements to the enumerated values of msptiPmSamplingMetricId.|
|params.samplingInterval|Input|Sampling interval in ns, in the range [1ms, 1s].|
|params.triggerMode|Input|Trigger mode. Set it to the enumerated value of msptiPmSamplingTriggerMode.|
|params.hardwareBufferSize|Input|Internal sample queue capacity in bytes. Set it to **0** for the default value (10000 samples). A non-zero value must hold at least one sample and at most 512 MB; otherwise, **MSPTI_ERROR_INVALID_PARAMETER** is returned. The per-sample overhead in the queue depends on the metric set; size the queue from the per-sample size and the expected number of in-queue samples.|
|params.hwBufferAppendMode|Input|Append mode when the buffer is full. Set it to the enumerated value of msptiPmSamplingBufferAppendMode.|

## Returns<a name="section16621124213476"></a>

- `MSPTI_SUCCESS` indicates success.
- `MSPTI_ERROR_INVALID_PARAMETER` is returned when `params` is null or a field is invalid, including a metric count exceeding the upper limit `MSPTI_PM_SAMPLING_METRIC_ID_COUNT`, a sampling interval outside the range [1ms, 1s], or an invalid trigger mode or queue-full append mode.
- `MSPTI_ERROR_PARAMETER_SIZE_NOT_SUFFICIENT` is returned when `params.structSize` does not cover all fields of the current version.
- `MSPTI_ERROR_PM_SAMPLING_NOT_ENABLED` is returned when `pPmSamplingObject` is invalid.
- `MSPTI_ERROR_INVALID_OPERATION` is returned when the session is in the Running state.
- `MSPTI_ERROR_PM_SAMPLING_INVALID_METRIC` is returned when a metric ID is out of range, is duplicated, or cannot be collected on the current chip model.
- `MSPTI_ERROR_INNER` is returned when an internal error occurs.
