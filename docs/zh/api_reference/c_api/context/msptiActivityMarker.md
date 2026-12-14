# msptiActivityMarker<a name="ZH-CN_TOPIC_0000002009745268"></a>

msptiActivityMarker为Activity Record类型[MSPTI\_ACTIVITY\_KIND\_MARKER](msptiActivityKind.md)对应的结构体，定义如下：

> [!NOTE]
>
> Marker 打点会带来额外开销，开销大小和打点数量有关。因此，建议只在模型执行的关键位置打点，数量不要过多，以免引入过多开销、影响性能。

```cpp
typedef struct PACKED_ALIGNMENT {
    msptiActivityKind kind;   // Activity Record类型MSPTI_ACTIVITY_KIND_MARKER
    msptiActivityFlag flag;   // 打点的flag标记
    msptiActivitySourceKind sourceKind;   // 标记数据的来源类型
    uint64_t timestamp;   // 标记的时间戳，单位ns。值为0时表示无法为标记收集时间戳信息
    uint64_t id;   // 标记的ID
    msptiObjectId objectId;   // 识别Marker的进程ID、线程ID、Device ID、Stream ID
    const char *name;   // 标记的名称，结束标记时值为NULL
    const char *domain;   // 标记所属domain域的名称，默认域为NULL
} msptiActivityMarker;
```
