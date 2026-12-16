# msptiPmSamplingStart<a name="ZH-CN_TOPIC_0000002100000103"></a>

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

Starts the PM sampling window.

This API can be called in the Configured or Stopped state. Samples of all Start/Stop windows accumulate in the same session.

## Function Prototype<a name="section1121883194711"></a>

```cpp
msptiResult msptiPmSamplingStart(msptiPmSamplingStartParams *params)
```

## Parameter Description<a name="section11506138144714"></a>

**Table 1** Parameter Description

|Parameter|Input/Output|Description|
|--|--|--|
|params|Input|Pointer of the msptiPmSamplingStartParams type.|
|params.structSize|Input|Struct size, set to sizeof(msptiPmSamplingStartParams).|
|params.pPriv|Input|Private pointer passed through as is. Set it to NULL.|
|params.pPmSamplingObject|Input|PM sampling object.|

## Returns<a name="section16621124213476"></a>

- Returns `MSPTI_SUCCESS` if the operation succeeds.
- Returns `MSPTI_ERROR_INVALID_PARAMETER` if `params` is `NULL` or a field is invalid.
- Returns `MSPTI_ERROR_PARAMETER_SIZE_NOT_SUFFICIENT` if `params.structSize` does not cover all fields of the current version.
- Returns `MSPTI_ERROR_PM_SAMPLING_NOT_ENABLED` if `pPmSamplingObject` is invalid.
- Returns `MSPTI_ERROR_INVALID_OPERATION` if the session is in the **Running** or **Created** state, or has no valid configuration yet.
- Returns `MSPTI_ERROR_DEVICE_OFFLINE` if the DCMI data source is unavailable.
- Returns `MSPTI_ERROR_INNER` if an internal error occurs.
