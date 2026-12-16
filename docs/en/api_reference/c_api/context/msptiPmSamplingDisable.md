# msptiPmSamplingDisable<a name="ZH-CN_TOPIC_0000002100000113"></a>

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

Destroys a PM Sampling object and disables PM sampling on the device.

This API can be called in any state. If the session is in the **Running** state, sampling is stopped internally first (flushing the last sample window) before the object is destroyed.

## Function Prototype<a name="section1121883194711"></a>

```cpp
msptiResult msptiPmSamplingDisable(msptiPmSamplingDisableParams *params)
```

## Parameter Description<a name="section11506138144714"></a>

**Table 1** Parameter Description

|Parameter|Input/Output|Description|
|--|--|--|
|params|Input|Pointer of the **msptiPmSamplingDisableParams** type.|
|params.structSize|Input|Structure size, set to **sizeof(msptiPmSamplingDisableParams)**.|
|params.pPriv|Input|Private pointer, which is passed through by msPTI as is. Set it to **NULL**.|
|params.pPmSamplingObject|Input|PM Sampling object.|

## Returns<a name="section16621124213476"></a>

- Returns `MSPTI_SUCCESS` if the operation succeeds.
- Returns `MSPTI_ERROR_INVALID_PARAMETER` if `params` is `NULL` or a field is invalid.
- Returns `MSPTI_ERROR_PARAMETER_SIZE_NOT_SUFFICIENT` if `params.structSize` does not cover all fields of the current version.
- Returns `MSPTI_ERROR_PM_SAMPLING_NOT_ENABLED` if `pPmSamplingObject` is invalid (`NULL`, a dangling pointer, or a destroyed handle).
- Returns `MSPTI_ERROR_INNER` if an internal error occurs.
