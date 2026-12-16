# msptiPmSamplingCounterDataImageInitialize<a name="ZH-CN_TOPIC_0000002100000108"></a>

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

Initializes a counter data image allocated by the user for subsequent decoding.

## Function Prototype<a name="section1121883194711"></a>

```cpp
msptiResult msptiPmSamplingCounterDataImageInitialize(msptiPmSamplingCounterDataImageInitializeParams *params)
```

## Parameter Description<a name="section11506138144714"></a>

**Table 1** Parameter Description

|Parameter|Input/Output|Description|
|--|--|--|
|params|Input|Pointer of the **msptiPmSamplingCounterDataImageInitializeParams** type.|
|params.structSize|Input|Structure size, set to **sizeof(msptiPmSamplingCounterDataImageInitializeParams)**.|
|params.pPriv|Input|Private pointer, which is passed through by msPTI as is. Set it to **NULL**.|
|params.pPmSamplingObject|Input|PM Sampling object.|
|params.counterDataImageSize|Input|Image size, in bytes. It must be consistent with the output of **msptiPmSamplingGetCounterDataSize**.|
|params.pCounterDataImage|Input|Image memory allocated by the user, 16-byte aligned.|

## Returns<a name="section16621124213476"></a>

- `MSPTI_SUCCESS` indicates that the operation is successful.
- `MSPTI_ERROR_INVALID_PARAMETER` is returned when `params` is null, a field is invalid, or the image size is inconsistent with the output of `msptiPmSamplingGetCounterDataSize`.
- `MSPTI_ERROR_PARAMETER_SIZE_NOT_SUFFICIENT` is returned when `params.structSize` does not cover all fields of the current version.
- `MSPTI_ERROR_PM_SAMPLING_NOT_ENABLED` is returned when `pPmSamplingObject` is invalid.
- `MSPTI_ERROR_PM_SAMPLING_INVALID_METRIC` is returned when the metric set of the image is inconsistent with the metric set configured for the current session through `SetConfig`.
- `MSPTI_ERROR_INNER` is returned when an internal error occurs.
