# msptiActivityHccl<a name="ZH-CN_TOPIC_0000002086158432"></a>

msptiActivityHccl is the structure corresponding to the Activity Record type [MSPTI\_ACTIVITY\_KIND\_HCCL](msptiActivityKind.md). The definition is as follows:

> [!WARNING]
>
> `MSPTI_ACTIVITY_KIND_HCCL` is deprecated and retained only for compatibility with earlier versions. For new code, use `MSPTI_ACTIVITY_KIND_COMMUNICATION` and the corresponding structure [msptiActivityCommunication](msptiActivityCommunication.md).

```cpp
typedef struct PACKED_ALIGNMENT {
    msptiActivityKind kind; // Activity Record type MSPTI_ACTIVITY_KIND_HCCL
    uint64_t start; // Start timestamp of the communication operator execution on the NPU, in ns. If both the start and end timestamps are 0, you cannot collect the timestamp information of the communication operator
    uint64_t end; // End timestamp of the communication operator execution, in ns. If both the start and end timestamps are 0, you cannot collect the timestamp information of the communication operator
    struct {
        uint32_t deviceId; // Device ID of the device where the communication operator runs
        uint32_t streamId; // Stream ID of the stream where the communication operator runs
    } ds;
    uint64_t bandWidth; // Bandwidth of the communication operator at runtime, in GB/s
    const char *name; // Name of the communication operator
    const char *commName; // Name of the communication domain
} msptiActivityHccl;
```
