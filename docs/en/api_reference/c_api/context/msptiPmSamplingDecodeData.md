# msptiPmSamplingDecodeData<a name="ZH-CN_TOPIC_0000002100000110"></a>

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

Decodes samples from the internal sample queue and writes them into a counter data image.

This API can be called in the **Running** or **Stopped** state. Decoding is incremental and consumes the internal sample queue: each call moves the samples that have not been decoded yet from the queue into the image (the image is rewritten starting from its first sample slot), and the decoded samples are removed from the queue. Therefore, repeated calls never decode the same batch of samples twice. When the image is full, decoding stops and `pDecodeStopReason` is set to `MSPTI_PM_SAMPLING_DECODE_STOP_REASON_COUNTER_DATA_FULL`; when all samples in the queue have been decoded, `pDecodeStopReason` is set to `MSPTI_PM_SAMPLING_DECODE_STOP_REASON_END_OF_RECORDS`.

The `pOverflow` output parameter reports whether the internal sample queue dropped samples due to overflow since the last call (the flag is cleared upon reading).

Decoding validates before writing: issues detected before queue consumption (such as invalid parameters, mismatched image size or header, or unsatisfied session state) do not consume samples and leave the queue unchanged. Once a batch is consumed, any subsequent validation failure discards the batch without rollback, does not write the batch results to the image, and does not update `pOverflow` or `pDecodeStopReason`. Retrying cannot recover that batch.

## Function Prototype<a name="section1121883194711"></a>

```cpp
msptiResult msptiPmSamplingDecodeData(msptiPmSamplingDecodeDataParams *params)
```

## Parameter Description<a name="section11506138144714"></a>

**Table 1** Parameter Description

|Parameter|Input/Output|Description|
|--|--|--|
|params|Input|Pointer of the **msptiPmSamplingDecodeDataParams** type.|
|params.structSize|Input|Structure size, set to **sizeof(msptiPmSamplingDecodeDataParams)**.|
|params.pPriv|Input|Private pointer, which is passed through by msPTI as is. Set it to **NULL**.|
|params.pPmSamplingObject|Input|PM Sampling object.|
|params.pCounterDataImage|Input|Initialized counter data image.|
|params.counterDataImageSize|Input|Image size, in bytes.|
|params.pOverflow|Output|Whether samples were dropped due to buffer overflow.|
|params.pDecodeStopReason|Output|Reason why decoding stopped. Set it to an enumerated value of [msptiPmSamplingDecodeStopReason](msptiPmSamplingDecodeStopReason.md).|

## Returns<a name="section16621124213476"></a>

- Returns `MSPTI_SUCCESS` if the operation succeeds.
- Returns `MSPTI_ERROR_INVALID_PARAMETER` if `params` is `NULL`, a field is invalid, or the consumed batch contains invalid sample data (for example, the start timestamp is later than the end timestamp).
- Returns `MSPTI_ERROR_PARAMETER_SIZE_NOT_SUFFICIENT` if `params.structSize` does not cover all fields of the current version.
- Returns `MSPTI_ERROR_PM_SAMPLING_NOT_ENABLED` if `pPmSamplingObject` is invalid.
- Returns `MSPTI_ERROR_INVALID_OPERATION` if the session is not in the **Running** or **Stopped** state.
- Returns `MSPTI_ERROR_PM_SAMPLING_INVALID_METRIC` if the consumed batch contains an unconfigured metric ID.
- Returns `MSPTI_ERROR_PM_SAMPLING_BUFFER_OVERFLOW` if the consumed batch exceeds the single-sample entry capacity that the image can hold.
- Returns `MSPTI_ERROR_INNER` if an internal error occurs.
