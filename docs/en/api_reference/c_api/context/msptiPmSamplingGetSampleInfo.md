# msptiPmSamplingGetSampleInfo<a name="ZH-CN_TOPIC_0000002100000111"></a>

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

Obtains the time window (start and end timestamps, in host nanoseconds) of a sample by index.

If `pCounterDataImage` is set to **NULL**, the internal sample queue is queried. Use this API together with [msptiPmSamplingGetSampleEntries](msptiPmSamplingGetSampleEntries.md): this API obtains timestamps, and the latter obtains value entries.

## Function Prototype<a name="section1121883194711"></a>

```cpp
msptiResult msptiPmSamplingGetSampleInfo(msptiPmSamplingGetSampleInfoParams *params)
```

## Parameter Description<a name="section11506138144714"></a>

**Table 1** Parameter Description

|Parameter|Input/Output|Description|
|--|--|--|
|params|Input|Pointer of the **msptiPmSamplingGetSampleInfoParams** type.|
|params.structSize|Input|Structure size, set to **sizeof(msptiPmSamplingGetSampleInfoParams)**.|
|params.pPriv|Input|Private pointer, which is passed through by msPTI as is. Set it to **NULL**.|
|params.pPmSamplingObject|Input|PM Sampling object.|
|params.pCounterDataImage|Input|Optional. If it is **NULL**, the internal sample queue is queried.|
|params.sampleIndex|Input|Sample index.|
|params.pStartTimestamp|Output|Start timestamp of the sample, in host nanoseconds.|
|params.pEndTimestamp|Output|End timestamp of the sample, in host nanoseconds.|

## Returns<a name="section16621124213476"></a>

- `MSPTI_SUCCESS` indicates that the operation is successful.
- `MSPTI_ERROR_INVALID_PARAMETER` is returned when `params` is a null pointer or a field is invalid.
- `MSPTI_ERROR_PARAMETER_SIZE_NOT_SUFFICIENT` is returned when `params.structSize` does not cover all fields of the current version.
- `MSPTI_ERROR_PM_SAMPLING_NOT_ENABLED` is returned when `pPmSamplingObject` is invalid.
- `MSPTI_ERROR_INNER` is returned when an internal error occurs.
