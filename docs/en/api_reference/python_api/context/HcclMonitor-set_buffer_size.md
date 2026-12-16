# HcclMonitor.set\_buffer\_size<a name="ZH-CN_TOPIC_0000002267968082"></a>

> [!WARNING]
>
> `HcclMonitor` is deprecated and retained only for compatibility with earlier versions. For new code, use `CommunicationMonitor`.

## Product Support <a name="zh-cn_topic_0000002111094444_section5889102116569"></a>

> [!NOTE]
> 
> For details about Ascend product models, see [Ascend Product Models](https://www.hiascend.com/document/detail/en/AscendFAQ/ProduTech/productform/hardwaredesc_0001.html).

<a name="zh-cn_topic_0000002143882701_table38301303189"></a>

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

## Function Usage <a name="section463019538153"></a>

Sets the size of the activity buffer before profiling starts to store the collected profile data.

During profiling, dynamic changes to the activity buffer size do not take effect. The changes take effect only after the current profiling is complete and the next profiling starts.

## Function Prototype<a name="section759854510169"></a>

```python
def set_buffer_size(cls, size: int) -> MsptiResult:
```

## Parameters<a name="section354791521716"></a>

<a name="zh-cn_topic_0122830089_table438764393513"></a>
<table><thead align="left"><tr id="zh-cn_topic_0122830089_row53871743113510"><th class="cellrowborder" valign="top" width="14.000000000000002%" id="mcps1.1.4.1.1"><p id="zh-cn_topic_0122830089_p1438834363520"><a name="zh-cn_topic_0122830089_p1438834363520"></a><a name="zh-cn_topic_0122830089_p1438834363520"></a> Parameter Name</p>
</th>
<th class="cellrowborder" valign="top" width="14.000000000000002%" id="mcps1.1.4.1.2"><p id="p1769255516412"><a name="p1769255516412"></a><a name="p1769255516412"></a> Input/Output</p>
</th>
<th class="cellrowborder" valign="top" width="72%" id="mcps1.1.4.1.3"><p id="zh-cn_topic_0122830089_p173881843143514"><a name="zh-cn_topic_0122830089_p173881843143514"></a><a name="zh-cn_topic_0122830089_p173881843143514"></a> Description</p>
</th>
</tr>
</thead>
<tbody><tr id="row10379818172019"><td class="cellrowborder" valign="top" width="14.000000000000002%" headers="mcps1.1.4.1.1 "><p id="p10791153923311"><a name="p10791153923311"></a><a name="p10791153923311"></a>size: int</p>
</td>
<td class="cellrowborder" valign="top" width="14.000000000000002%" headers="mcps1.1.4.1.2 "><p id="p187904392335"><a name="p187904392335"></a><a name="p187904392335"></a>Input</p>
</td>
<td class="cellrowborder" valign="top" width="72%" headers="mcps1.1.4.1.3 "><p id="p1871112011815"><a name="p1871112011815"></a><a name="p1871112011815"></a>Size of the activity buffer, in MB. The default value is 8 MB.</p>
<p id="p95300307247"><a name="p95300307247"></a><a name="p95300307247"></a>Only positive integers are supported. If you set any other invalid value, the function returns a failure and profiling uses the default activity buffer size.</p>
</td>
</tr>
</tbody>
</table>

## Returns<a name="section776014535188"></a>

The function returns `MsptiResult.MSPTI_SUCCESS` to indicate success. If it returns `MsptiResult.MSPTI_ERROR_INVALID_PARAMETER`, the parameter is set incorrectly and the setting fails.
