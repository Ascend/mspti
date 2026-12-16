# Activity API Usage Guide

## 1. Overview

The Activity API is the core data collection interface of msPTI. It uses an asynchronous buffer mechanism to collect records of various activities generated while a CANN application runs, including Kernel execution, API calls, memory operations, communication data, user-defined markers, and so on.

### 1.1 Core Concepts

- **Activity Record**: A performance record of an NPU activity. Each activity type corresponds to a C structure.
- **Activity Buffer**: A memory buffer that caches Activity Records. You provide the buffer, and msPTI fills it.
- **Activity Kind**: An activity type enumeration, identified by `msptiActivityKind`.
- **Buffer Callback**: The buffer request and completion callbacks that you register. msPTI interacts with you through these callbacks.

### 1.2 Workflow

```text
You register callbacks → msPTI requests an empty buffer through RequestFunc → data collection fills the buffer
    → msPTI returns the deliverable buffer through CompleteFunc → you iterate through and parse the records
```

---

## 2. Activity API Mechanism

The Activity API collects the activities generated on the host (CPU) and the device (NPU) through an asynchronous buffer mechanism. The related declarations are in `mspti_activity.h`, which is referenced by `mspti.h`. Before you start, read the following terms and learn about the buffering and flush mechanisms.

### 2.1 Terms

1. **Activity Record**

   Activities on the host and the device are reported as C structures, and each activity type corresponds to one structure, such as `msptiActivityKernel` and `msptiActivityApi`. All records use `msptiActivity` as the common type, and the `kind` field identifies the specific type. When you iterate through a buffer, read `record->kind` first, and then cast the `msptiActivity*` pointer to the pointer of the corresponding structure. For example, see the `PrintActivity` function in Chapter 6 and the `samples/mspti_activity` sample.

2. **Activity Buffer**

   An Activity Buffer transfers one or more Activity Records from msPTI to the client. msPTI writes records to the buffer when activities occur. Because records of different Activity Kinds can be written asynchronously by host threads or by device-side parse threads, msPTI **does not guarantee** the global ordering between records of different Kinds in the same buffer. The client must provide empty buffers in time, or records can be dropped. You can query the number of dropped records through `msptiActivityGetNumDroppedRecords`.

3. **Activity Kind**

   The `msptiActivityKind` enumeration identifies the activity type. All Kinds are disabled by default, and you must explicitly call `msptiActivityEnable` to enable them.

### 2.2 Asynchronous Buffering Mechanism

Asynchronous buffering relies on the callbacks registered through `msptiActivityRegisterCallbacks`, and you can trigger delivery on demand through `msptiActivityFlushAll`:

1. Call `msptiActivityRegisterCallbacks` to register two callbacks:
   - **RequestFunc**: Called when msPTI needs an empty buffer. The client returns the buffer pointer, the size, and the maximum number of records. Set `*buffer` to `NULL` to reject the request, in which case records can be dropped.
   - **CompleteFunc**: Called when a buffer can be delivered. The client iterates through the records within `validSize` bytes through `msptiActivityGetNextRecord`.
2. Return from the callbacks as soon as possible. Do not perform time-consuming operations such as file writes or network transmission in the callbacks, or service execution can be affected. Copy or queue the records first, and then process them asynchronously in a background thread.
3. You can preallocate a buffer pool and reuse consumed buffers in RequestFunc to reduce frequent `malloc`/`free` calls.
4. Do not call management interfaces such as `msptiSubscribe`, `msptiUnsubscribe`, and `msptiActivityFlushAll` in RequestFunc or CompleteFunc. Otherwise, deadlocks or process exceptions can occur.

Buffer size involves a trade-off. A buffer that is too small makes msPTI request and deliver buffers frequently, and a buffer that is too large delays data delivery and increases memory usage. Keep the Activity Buffer at least 2 MB. The samples use 8 MB by default, and you can increase the size to 10 MB to 16 MB for large-scale communication collection. When the valid data in the current buffer reaches about 80% of its capacity, msPTI puts the buffer into the pending delivery queue. Therefore, a buffer does not need to be full before delivery.

> [!NOTE]
>
> msPTI currently uses a single current buffer for all application threads and protects it with an internal mutex. This solution uses less memory, but lock contention can occur during multithreaded high-concurrency collection.

The Activity API does not require CANN initialization to complete first. Only activities that occur after you enable collection are recorded. After you call `msptiActivityEnable` to enable one or more Kinds, collection takes effect immediately. Therefore, call it after `msptiSubscribe` and before service execution. Some Kinds rely on `LD_PRELOAD` injection, such as the deprecated `MSPTI_ACTIVITY_KIND_HCCL` and `MEMORY`/`MEMSET`/`MEMCPY` when the runtime does not support memory reporting. If `libmspti.so` is not preloaded correctly, `msptiActivityEnable` returns `MSPTI_ERROR_WITHOUT_LD_PRELOAD`. If a Kind is not supported, the function returns `MSPTI_ERROR_INVALID_PARAMETER`.

### 2.3 Buffer Flush and Data Delivery

When a buffer reaches the delivery threshold, msPTI adds it to the pending delivery queue, and an internal thread returns it to the client through the CompleteFunc callback. The client can also request delivery on demand:

- **Flush on demand (`msptiActivityFlushAll`)**: Immediately delivers all queued buffers and the buffer that is being written, even if the buffer is not full. Call this function at the end of collection and before `msptiFinalize` or `msptiUnsubscribe` to ensure that all remaining data is returned.
- **Periodic flush (`msptiActivityFlushPeriod`)**: Sets the interval of the periodic check in milliseconds. msPTI periodically checks and delivers the buffers that have reached the delivery threshold. Set the interval to 0 to disable the periodic check. Periodic flushing is disabled by default. Even after you enable it, you can still call `msptiActivityFlushAll` at any time to deliver data on demand.

> [!NOTE]
>
> - The `flag` parameter of `msptiActivityFlushAll` is reserved. Passing 0 or any other value produces the same behavior. The interface does not distinguish between "delivering completed records" and "forcefully delivering incomplete records".
> - The thread that calls CompleteFunc is not fixed. Automatic delivery is performed in an internal thread of msPTI, while delivery triggered by `msptiActivityFlushAll` is performed in the thread that calls the interface. Therefore, CompleteFunc must be thread-safe and must not block for a long time.
> - msPTI writes a record to the buffer only after all record information, including the timestamp, is complete. Device-side records also require parsing and NPU-to-CPU timestamp conversion. Therefore, delivery can be delayed. For device-side Kinds such as `KERNEL` and `COMMUNICATION`, `msptiActivityDisable` proactively flushes the device collection data and waits for the parse queue to drain, with up to 5 retries at an interval of 20 ms. For this reason, when you end collection, disable the related Kinds first, and then call `msptiActivityFlushAll`.

### 2.4 Attribute Configuration

`msptiActivityGetAttribute` and `msptiActivitySetAttribute` read and write attributes related to Activity collection behavior. The following attributes are supported:

| Attribute | Value Type | Description |
| --- | --- | --- |
| `MSPTI_ACTIVITY_ATTR_CHANNEL_BUFFER_SIZE` | `uint32_t` | Size of the device-side channel buffer. Default value is 2 MB. Value range is [2 MB, 10 MB]. This attribute takes effect only for channel buffers created after the attribute is set. Therefore, set it before you enable Activity Kinds. |
| `MSPTI_ACTIVITY_ATTR_TIMESTAMP_CALLBACK` | `msptiTimestampCallbackFunc` | Custom timestamp callback. You can also register it through `msptiActivityRegisterTimestampCallback`. Set it before you enable any Activity Kind. |

If the attribute value buffer is too small, the interface returns `MSPTI_ERROR_PARAMETER_SIZE_NOT_SUFFICIENT`. If the attribute or value is invalid, the interface returns `MSPTI_ERROR_INVALID_PARAMETER`.

### 2.5 Internal Thread Model of msPTI

To reduce interference with service threads, msPTI performs buffer delivery, device data collection, and parsing in internal threads:

- **ActivityManager thread**: Created when you call `msptiActivityRegisterCallbacks`. This thread waits for events such as a buffer reaching the delivery threshold, a periodic flush timeout, or collection stopping, and then schedules the CompleteFunc callback to deliver data.
- **Device collection and consumption threads**: msPTI creates a collection thread (`DevProfTask`) and a data consumption thread (`ChConsumer`) for each device and channel. These threads read data from the driver, parse Activity Records, and convert NPU timestamps to CPU timestamps.
- **Parse task threads**: msPTI starts analysis tasks for each Activity Kind to process records that require correlation computing, such as Kernel and Communication records.

When you call `msptiFinalize`, or run the cleanup process after `msptiUnsubscribe`, msPTI stops and reclaims the preceding threads. This process does not deliver buffer data automatically. Therefore, the caller still needs to call `msptiActivityFlushAll` in advance.

### 2.6 Thread Safety and Concurrent Call Constraints

The Buffer callbacks of msPTI can run concurrently in multiple service threads, and the management interfaces of the Activity API modify the global collection state. **Try not to call** `msptiSubscribe`, `msptiUnsubscribe`, `msptiFinalize`, `msptiActivityRegisterCallbacks`, `msptiActivityEnable`/`msptiActivityDisable`, `msptiActivityFlushAll`, `msptiActivityFlushPeriod`, and `msptiActivitySetAttribute` concurrently from multiple threads. Otherwise, the internal state of msPTI can become abnormal, for example:

- Callback handles are replaced during subscription or unsubscription, which causes callback loss and even access to a released subscriber.
- A buffer is flushed again by another thread while it is being delivered, which causes the same buffer to be delivered repeatedly or the data order to be abnormal.
- The collection switch is inconsistent with the subscription state, which causes Activity data loss or incomplete records.
- Internal threads and resources are accessed concurrently during cleanup, which can cause a process crash in severe cases.

Follow these constraints:

- A single management thread handles subscription, enabling, flushing, and unsubscription. Service threads run service code only.
- Before you call `msptiActivityFlushAll`, ensure that service threads no longer generate new activities, or stop collection of the related Activity Kinds first.
- Do not call the preceding management interfaces in Buffer callbacks, to avoid reentrancy. For details, see 2.3.
- If you must call these interfaces in a multithreaded environment, serialize the calls with a mutex, and ensure that no concurrent subscription, unsubscription, enabling, or flush operation occurs during the calls.
- Query interfaces such as `msptiActivityIsEnabled` can be called concurrently. The iteration state of `msptiActivityGetNextRecord` is derived from the buffer. Therefore, different buffers can be iterated in an interleaved manner in different threads, but do not share the same record pointer across threads.

---

## 3. Activity Kinds

| Enumerated Value | Kind Constant | Description | Corresponding Data Structure |
| --- | --- | --- | --- |
| 1 | MSPTI_ACTIVITY_KIND_MARKER | User-defined marker | msptiActivityMarker |
| 2 | MSPTI_ACTIVITY_KIND_KERNEL | NPU Kernel execution | msptiActivityKernel |
| 3 | MSPTI_ACTIVITY_KIND_API | CANN API call | msptiActivityApi |
| 4 | MSPTI_ACTIVITY_KIND_HCCL | HCCL communication operation (**deprecated**, use `MSPTI_ACTIVITY_KIND_COMMUNICATION` instead) | msptiActivityHccl |
| 5 | MSPTI_ACTIVITY_KIND_MEMORY | Memory allocation/free | msptiActivityMemory |
| 6 | MSPTI_ACTIVITY_KIND_MEMSET | Memory set operation | msptiActivityMemset |
| 7 | MSPTI_ACTIVITY_KIND_MEMCPY | Memory copy operation | msptiActivityMemcpy |
| 8 | MSPTI_ACTIVITY_KIND_EXTERNAL_CORRELATION | External correlation ID | msptiActivityExternalCorrelation |
| 9 | MSPTI_ACTIVITY_KIND_COMMUNICATION | Communication operator data | msptiActivityCommunication |
| 10 | MSPTI_ACTIVITY_KIND_ACL_API | ACL-level API call | — |
| 11 | MSPTI_ACTIVITY_KIND_NODE_API | Node-level API call | — |
| 12 | MSPTI_ACTIVITY_KIND_RUNTIME_API | Runtime-level API call | — |
| 13 | MSPTI_ACTIVITY_KIND_OVERHEAD | Overhead of msPTI itself (resource creation, buffer request and flush, and so on) | msptiActivityOverhead |

---

## 4. Core Data Structures

### 4.1 Activity Kernel (Kernel Execution Record)

```c
typedef struct {
    msptiActivityKind kind;              // Fixed to MSPTI_ACTIVITY_KIND_KERNEL
    uint64_t start;                      // Start timestamp (ns)
    uint64_t end;                        // End timestamp (ns)
    struct { uint32_t deviceId; uint32_t streamId; } ds; // Device and stream IDs
    uint64_t correlationId;              // Correlation ID
    const char *type;                    // Kernel type
    const char *name;                    // Kernel name
} msptiActivityKernel;
```

### 4.2 Activity API (API Call Record)

```c
typedef struct {
    msptiActivityKind kind;              // Fixed to MSPTI_ACTIVITY_KIND_API
    uint64_t start;                      // Start timestamp (ns)
    uint64_t end;                        // End timestamp (ns)
    struct { uint32_t processId; uint32_t threadId; } pt; // Process and thread IDs
    uint64_t correlationId;              // Correlation ID
    const char *name;                    // API name
} msptiActivityApi;
```

### 4.3 Activity Memory (Memory Operation Record)

Records memory allocation and release operations. These operations correspond to the memory management APIs of the CANN Runtime layer, such as `aclrtMalloc` and `aclrtFree`.

```c
typedef struct {
    msptiActivityKind kind;              // Fixed to MSPTI_ACTIVITY_KIND_MEMORY
    msptiActivityMemoryOperationType memoryOperationType; // Operation type (ALLOCATION allocates, RELEASE releases)
    msptiActivityMemoryKind memoryKind;   // Memory type (DEVICE device memory, HOST host memory, MANAGED unified management)
    uint64_t correlationId;              // Correlation ID
    uint64_t start;                      // Start timestamp (ns)
    uint64_t end;                        // End timestamp (ns)
    uint64_t address;                    // Memory address
    uint64_t bytes;                      // Number of bytes allocated or released
    uint32_t processId;                  // Process ID
    uint32_t deviceId;                   // Device ID
    uint32_t streamId;                   // Stream ID, set to MSPTI_INVALID_STREAM_ID when no stream is associated
} msptiActivityMemory;
```

### 4.4 Activity Memcpy (Memory Copy Record)

Records memory copy operations between the host and the device. These operations correspond to the memory copy APIs of the CANN Runtime layer, such as `aclrtMemcpy` and `aclrtMemcpyAsync`.

```c
typedef struct {
    msptiActivityKind kind;              // Fixed to MSPTI_ACTIVITY_KIND_MEMCPY
    msptiActivityMemcpyKind copyKind;    // Copy direction (HTOH/HTOD/DTOH/DTOD/DEFAULT, and so on)
    uint64_t bytes;                      // Number of bytes copied
    uint64_t start;                      // Start timestamp (ns)
    uint64_t end;                        // End timestamp (ns)
    uint32_t deviceId;                   // Device ID
    uint32_t streamId;                   // Stream ID
    uint64_t correlationId;              // Correlation ID
    uint8_t isAsync;                     // Whether the operation is asynchronous (invoked through asynchronous APIs such as aclrtMemcpyAsync)
} msptiActivityMemcpy;
```

### 4.5 Activity Memset (Memory Set Record)

Records memory set operations. These operations correspond to the memory set APIs of the CANN Runtime layer, such as `aclrtMemset` and `aclrtMemsetAsync`.

```c
typedef struct {
    msptiActivityKind kind;              // Fixed to MSPTI_ACTIVITY_KIND_MEMSET
    uint32_t value;                      // Target value to set
    uint64_t bytes;                      // Number of bytes to set
    uint64_t start;                      // Start timestamp (ns)
    uint64_t end;                        // End timestamp (ns)
    uint32_t deviceId;                   // Device ID
    uint32_t streamId;                   // Stream ID
    uint64_t correlationId;              // Correlation ID
    uint8_t isAsync;                     // Whether the operation is asynchronous (invoked through asynchronous APIs such as aclrtMemsetAsync)
} msptiActivityMemset;
```

### 4.6 Activity HCCL (Communication Operation Record, Deprecated)

> [!WARNING]
>
> `MSPTI_ACTIVITY_KIND_HCCL` is deprecated and retained only for compatibility with earlier versions. In new code, use `MSPTI_ACTIVITY_KIND_COMMUNICATION`, which corresponds to the `msptiActivityCommunication` structure and provides more complete communication operator information.

```c
typedef struct {
    msptiActivityKind kind;              // Fixed to MSPTI_ACTIVITY_KIND_HCCL
    uint64_t start;                      // Start timestamp (ns)
    uint64_t end;                        // End timestamp (ns)
    struct { uint32_t deviceId; uint32_t streamId; } ds; // Device and stream IDs
    double bandWidth;                    // Bandwidth (GB/s)
    const char *name;                    // Communication operator name
    const char *commName;                // Communication group name
} msptiActivityHccl;
```

### 4.7 Activity Communication (Communication Operator Record)

```c
typedef struct {
    msptiActivityKind kind;              // Fixed to MSPTI_ACTIVITY_KIND_COMMUNICATION
    msptiCommunicationDataType dataType; // Data type
    uint64_t count;                      // Data count
    struct { uint32_t deviceId; uint32_t streamId; } ds; // Device and stream IDs
    uint64_t start;                      // Start timestamp (ns)
    uint64_t end;                        // End timestamp (ns)
    const char *algType;                 // Algorithm type
    const char *name;                    // Operator name
    const char *commName;                // Communication group name
    uint64_t correlationId;              // Correlation ID
} msptiActivityCommunication;
```

### 4.8 Activity Marker (User Marker Record)

```c
typedef struct {
    msptiActivityKind kind;              // Fixed to MSPTI_ACTIVITY_KIND_MARKER
    msptiActivityFlag flag;              // Marker flag (instant/start/end)
    msptiActivitySourceKind sourceKind;  // Data source (Host/Device)
    uint64_t timestamp;                  // Timestamp (ns)
    uint64_t id;                         // Marker ID
    msptiObjectId objectId;              // Object ID
    const char *name;                    // Marker name
    const char *domain;                  // Name of the domain to which the marker belongs
} msptiActivityMarker;
```

### 4.9 Activity External Correlation (External Correlation Record)

```c
typedef struct {
    msptiActivityKind kind;              // Fixed to MSPTI_ACTIVITY_KIND_EXTERNAL_CORRELATION
    msptiExternalCorrelationKind externalKind; // External API type
    uint64_t externalId;                 // External ID
    uint64_t correlationId;              // Correlation ID
} msptiActivityExternalCorrelation;
```

### 4.10 Activity Overhead (msPTI Overhead Record)

Records the additional overhead that msPTI itself generates while collecting data. Use it to evaluate the performance impact of profiling on services. It currently covers the following phases:

- `MSPTI_ACTIVITY_OVERHEAD_MSPTI_RESOURCE`: Creation and destruction of msPTI internal resources (enabling or disabling collection tasks).
- `MSPTI_ACTIVITY_OVERHEAD_ACTIVITY_BUFFER_REQUEST`: Activity Buffer requests (the time taken to invoke the Request callback).
- `MSPTI_ACTIVITY_OVERHEAD_ACTIVITY_BUFFER_FLUSH`: Activity Buffer flushes (the time taken to invoke the Complete callback).

```c
typedef struct {
    msptiActivityKind kind;              // Fixed to MSPTI_ACTIVITY_KIND_OVERHEAD
    msptiActivityOverheadKind overheadKind; // Type of overhead generated
    msptiObjectId objectId;              // Object ID, whose valid fields are determined by objectKind
    uint64_t start;                      // Start timestamp (ns)
    uint64_t end;                        // End timestamp (ns)
    uint64_t correlationId;              // Correlation ID (reserved)
    void *overheadData;                  // Pointer to additional information (reserved)
    msptiActivityObjectKind objectKind;  // Type of object associated with the overhead (PROCESS/THREAD/DEVICE)
} msptiActivityOverhead;
```

After you enable `MSPTI_ACTIVITY_KIND_OVERHEAD`, each time you request or flush an Activity Buffer, or enable or disable a profiling task,
msPTI automatically records an overhead record and returns it to you through the CompleteFunc callback.

---

## 5. API Function Reference

### 5.1 Lifecycle Functions

#### 5.1.1 `msptiActivityRegisterCallbacks`

Registers the Activity Buffer callbacks. You must call this function before enabling any Activity Kind.

```c
msptiResult msptiActivityRegisterCallbacks(
    msptiBuffersCallbackRequestFunc funcBufferRequested,
    msptiBuffersCallbackCompleteFunc funcBufferCompleted);
```

- `funcBufferRequested`: Callback invoked when msPTI requests an empty buffer. In this callback, you can allocate memory or return a buffer that has been fully consumed.
- `funcBufferCompleted`: Callback invoked when msPTI delivers a buffer that can be read, and the buffer is not necessarily full. Parse the data in this callback.
- If either parameter is NULL, the function returns `MSPTI_ERROR_INVALID_PARAMETER`.
- Registering the callbacks starts the internal ActivityManager thread. RequestFunc usually runs in the service thread that performs the first write or requests a new buffer, and CompleteFunc can run in an internal thread of msPTI or in the thread that calls `msptiActivityFlushAll`. Both callbacks must be thread-safe.

**Callback Function Signatures:**

```c
// Buffer request callback
typedef void(*msptiBuffersCallbackRequestFunc)(
    uint8_t **buffer,    // [out] Buffer pointer to return, or NULL to reject the request
    size_t *size,        // [out] Buffer size
    size_t *maxNumRecords); // [out] Maximum number of records (0 means fill as much as possible)

// Buffer completion callback
typedef void(*msptiBuffersCallbackCompleteFunc)(
    uint8_t *buffer,     // [in] Buffer containing Activity records
    size_t size,         // [in] Total buffer size
    size_t validSize);   // [in] Number of valid data bytes
```

#### 5.1.2 `msptiActivityEnable`/`msptiActivityDisable`

Enables or disables Activity data collection for a specified type. You can call these functions multiple times to enable multiple types. By default, all types are disabled.

```c
msptiResult msptiActivityEnable(msptiActivityKind kind);
msptiResult msptiActivityDisable(msptiActivityKind kind);
```

#### 5.1.3 `msptiActivityIsEnabled`

Queries whether Activity collection is enabled for a specified type.

```c
bool msptiActivityIsEnabled(msptiActivityKind kind);
```

### 5.2 Data Read Functions

#### 5.2.1 `msptiActivityGetNextRecord`

Iterates through the Activity Records in a buffer. The function keeps no internal iteration state: for each buffer, pass NULL for `*record` on the first call, and then pass the pointer returned by the previous call. The position of the next record is derived from `*record`. Therefore, iterations over different buffers or in different threads can be interleaved.

```c
msptiResult msptiActivityGetNextRecord(
    uint8_t *buffer,                // [in] Buffer
    size_t validBufferSizeBytes,    // [in] Number of valid bytes
    msptiActivity **record);        // [in/out] Record pointer
```

- A return value of `MSPTI_SUCCESS` indicates that a record was successfully obtained.
- A return value of `MSPTI_ERROR_MAX_LIMIT_REACHED` indicates that the buffer contains no more records.
- A return value of `MSPTI_ERROR_INVALID_PARAMETER` indicates that `buffer`/`record` is NULL, or that `*record` is outside the range `[buffer, buffer + validBufferSizeBytes)`.
- A return value of `MSPTI_ERROR_INVALID_KIND` indicates that the activity type of the record is invalid.
- Check `record->kind` to determine the activity type, and then cast the record to the corresponding structure type.

### 5.3 Buffer Flush Functions

#### 5.3.1 `msptiActivityFlushAll`

Delivers all Activity buffers on demand: the buffers that have reached the delivery threshold and are waiting for delivery, as well as the buffer that is being written. Even an incomplete buffer is returned through CompleteFunc. Call this function at the end of collection and before `msptiFinalize`/`msptiUnsubscribe`.

```c
msptiResult msptiActivityFlushAll(uint32_t flag);  // flag reserved parameter, any value has the same behavior
```

> [!NOTE]
>
> Do not call this interface concurrently from multiple threads, and do not run it concurrently with management interfaces such as `msptiSubscribe`/`msptiUnsubscribe`. Otherwise, buffers can be delivered repeatedly, or the internal state of msPTI can become abnormal. For details, see 2.6.

#### 5.3.2 `msptiActivityFlushPeriod`

Sets the interval of periodic flushing in milliseconds. msPTI delivers the buffers that have reached the delivery threshold at this interval. Set the interval to 0 to disable periodic flushing, which is disabled by default. After you enable periodic flushing, you can still call `msptiActivityFlushAll` to deliver data on demand.

```c
msptiResult msptiActivityFlushPeriod(uint32_t time);  // time unit: ms
```

### 5.4 Domain Marker Control Functions

#### 5.4.1 `msptiActivityEnableMarkerDomain`/`msptiActivityDisableMarkerDomain`

Dynamically enables or disables Marker collection for a specified domain by name. By default, all domains are enabled.

```c
msptiResult msptiActivityEnableMarkerDomain(const char* name);
msptiResult msptiActivityDisableMarkerDomain(const char* name);
```

### 5.5 External Correlation Functions

#### 5.5.1 `msptiActivityPushExternalCorrelationId`

Pushes an external correlation ID for the calling thread to mark entry into an external API region. An API Activity Record generated in this region is preceded by an `EXTERNAL_CORRELATION` record.

```c
msptiResult msptiActivityPushExternalCorrelationId(
    msptiExternalCorrelationKind kind,  // External API type
    uint64_t id);                       // External correlation ID
```

#### 5.5.2 `msptiActivityPopExternalCorrelationId`

Pops the external correlation ID for the calling thread to mark exit from an external API region.

```c
msptiResult msptiActivityPopExternalCorrelationId(
    msptiExternalCorrelationKind kind,  // External API type
    uint64_t *lastId);                  // [out] Returns the last ID
```

---

## 6. Complete Usage Examples

### 6.1 Basic Data Collection

The following example shows how to use the Activity API to collect activity data such as Kernel, API, Memcpy, and Memory:

```cpp
#include <cstdio>
#include <cstdlib>
#include "mspti.h"

// Buffer request callback
void UserBufferRequest(uint8_t **buffer, size_t *size, size_t *maxNumRecords) {
    *size = 8 * 1024 * 1024;  // 8 MB
    *buffer = (uint8_t*)malloc(*size);
    *maxNumRecords = 0;  // Fill as much as possible
}

// Print Activity records
void PrintActivity(msptiActivity *record) {
    switch (record->kind) {
        case MSPTI_ACTIVITY_KIND_KERNEL: {
            auto *kernel = (msptiActivityKernel*)record;
            printf("Kernel: %s (%s), start=%llu, end=%llu, device=%u, stream=%u\n",
                   kernel->name, kernel->type, kernel->start, kernel->end,
                   kernel->ds.deviceId, kernel->ds.streamId);
            break;
        }
        case MSPTI_ACTIVITY_KIND_API: {
            auto *api = (msptiActivityApi*)record;
            printf("API: %s, start=%llu, end=%llu, correlationId=%llu\n",
                   api->name, api->start, api->end, api->correlationId);
            break;
        }
        case MSPTI_ACTIVITY_KIND_MEMCPY: {
            auto *memcpy = (msptiActivityMemcpy*)record;
            printf("Memcpy: bytes=%llu, start=%llu, end=%llu\n",
                   memcpy->bytes, memcpy->start, memcpy->end);
            break;
        }
        case MSPTI_ACTIVITY_KIND_MEMORY: {
            auto *mem = (msptiActivityMemory*)record;
            printf("Memory: op=%d, bytes=%llu, start=%llu, end=%llu\n",
                   mem->memoryOperationType, mem->bytes, mem->start, mem->end);
            break;
        }
        default:
            break;
    }
}

// Buffer completion callback
void UserBufferComplete(uint8_t *buffer, size_t size, size_t validSize) {
    msptiActivity *record = nullptr;
    while (msptiActivityGetNextRecord(buffer, validSize, &record) == MSPTI_SUCCESS) {
        PrintActivity(record);
    }
    free(buffer);  // Buffer consumed, release it
}

int main() {
    // 1. Register buffer callbacks
    msptiActivityRegisterCallbacks(UserBufferRequest, UserBufferComplete);

    // 2. Enable the activity types to collect
    msptiActivityEnable(MSPTI_ACTIVITY_KIND_KERNEL);
    msptiActivityEnable(MSPTI_ACTIVITY_KIND_API);
    msptiActivityEnable(MSPTI_ACTIVITY_KIND_MEMCPY);
    msptiActivityEnable(MSPTI_ACTIVITY_KIND_MEMORY);

    // 3. Run the service code (perform ACL computation and other operations here)
    // DoYourWork();

    // 4. Deliver all buffers on demand (including the current buffer that is not full)
    msptiActivityFlushAll(0);

    return 0;
}
```

### 6.2 Correlation Analysis: Using `correlationId`

The following example uses `correlationId` to establish associations between API calls and Kernel execution:

```cpp
#include <unordered_map>
#include <cstring>
#include "mspti.h"

std::unordered_map<uint64_t, msptiActivityApi*> g_apiMap;
std::unordered_map<uint64_t, msptiActivityKernel*> g_kernelMap;

void MsptiTrace(uint8_t *buffer, size_t size, size_t validSize) {
    msptiActivity *record = nullptr;
    while (msptiActivityGetNextRecord(buffer, validSize, &record) == MSPTI_SUCCESS) {
        if (record->kind == MSPTI_ACTIVITY_KIND_API) {
            auto *api = (msptiActivityApi*)record;
            auto *copy = (msptiActivityApi*)malloc(sizeof(msptiActivityApi));
            memcpy(copy, api, sizeof(msptiActivityApi));
            g_apiMap[copy->correlationId] = copy;
        } else if (record->kind == MSPTI_ACTIVITY_KIND_KERNEL) {
            auto *kernel = (msptiActivityKernel*)record;
            auto *copy = (msptiActivityKernel*)malloc(sizeof(msptiActivityKernel));
            memcpy(copy, kernel, sizeof(msptiActivityKernel));
            g_kernelMap[copy->correlationId] = copy;
        }
    }
}

void PrintCorrelationTrace() {
    for (auto &entry : g_apiMap) {
        uint64_t corrId = entry.first;
        auto *api = entry.second;
        printf("API: %s (corrId=%lu)\n", api->name, corrId);
        auto it = g_kernelMap.find(corrId);
        if (it != g_kernelMap.end()) {
            auto *kernel = it->second;
            printf("  -> Kernel: %s (%s), duration=%lu ns\n",
                   kernel->name, kernel->type, kernel->end - kernel->start);
        }
    }
}
```

### 6.3 External Correlation IDs: Cross-Layer Call Chain Tracing

The following example uses the Push/Pop mechanism to associate calls at different layers:

```cpp
#include "mspti.h"

// Define external correlation stages
enum class ExternalStage {
    INIT = 0,
    EXEC = 1,
    CLEANUP = 2
};

void DoWork() {
    // Initialization stage
    msptiActivityPushExternalCorrelationId(
        MSPTI_EXTERNAL_CORRELATION_KIND_CUSTOM0,
        (uint64_t)ExternalStage::INIT);
    // ... Initialization code ...
    msptiActivityPopExternalCorrelationId(
        MSPTI_EXTERNAL_CORRELATION_KIND_CUSTOM0, nullptr);

    // Execution stage
    msptiActivityPushExternalCorrelationId(
        MSPTI_EXTERNAL_CORRELATION_KIND_CUSTOM0,
        (uint64_t)ExternalStage::EXEC);
    // ... Run the computation ...
    msptiActivityPopExternalCorrelationId(
        MSPTI_EXTERNAL_CORRELATION_KIND_CUSTOM0, nullptr);
}
```

You must enable `MSPTI_ACTIVITY_KIND_EXTERNAL_CORRELATION` to collect external correlation records.

### 6.4 Domain-Level Marker Control

The following example dynamically enables or disables Marker collection for a specified domain:

```cpp
#include "acl/acl.h"
#include "mspti.h"
#include "mstx/ms_tools_ext.h"

aclrtStream stream;

void DemoDomainControl() {
    // Create a domain
    mstxDomainHandle_t domain = mstxDomainCreateA("myDomain");

    // The domain is enabled by default. Therefore, marker data is collected
    uint64_t id1 = mstxDomainRangeStartA(domain, "range1", stream);
    mstxDomainRangeEnd(domain, id1);

    // Disable domain collection
    msptiActivityDisableMarkerDomain("myDomain");
    // The following markers are not collected
    uint64_t id2 = mstxDomainRangeStartA(domain, "range2", stream);
    mstxDomainRangeEnd(domain, id2);

    // Re-enable domain collection
    msptiActivityEnableMarkerDomain("myDomain");
    uint64_t id3 = mstxDomainRangeStartA(domain, "range3", stream);
    mstxDomainRangeEnd(domain, id3);

    mstxDomainDestroy(domain);
}
```

### 6.5 Communication Data Collection (COMMUNICATION Recommended)

The following example collects activity data in multi-device communication scenarios. Use `MSPTI_ACTIVITY_KIND_COMMUNICATION`, which is recommended. `MSPTI_ACTIVITY_KIND_HCCL` is deprecated. Therefore, do not use it in new code.

```cpp
#include "mspti.h"

void SetUpCommunicationCollection() {
    msptiActivityRegisterCallbacks(UserBufferRequest, UserBufferComplete);
    msptiActivityEnable(MSPTI_ACTIVITY_KIND_COMMUNICATION);
}

// Print communication records through ShowCommunicationInfo in CompleteFunc
void ShowCommunicationInfo(msptiActivityCommunication *comm) {
    printf("COMMUNICATION: %s, comm=%s, alg=%s, start=%lu, end=%lu\n",
           comm->name, comm->commName, comm->algType,
           comm->start, comm->end);
}
```

To be compatible with code of earlier versions, you can still use `MSPTI_ACTIVITY_KIND_HCCL` and `msptiActivityHccl` in a similar way. However, this Kind is deprecated. Therefore, do not use it in new code.

---

## 7. Complete Sample References

See the following samples in the `samples/` directory:

| Sample | Description |
| --- | --- |
| `samples/mspti_activity/` | Basic Activity API usage: collecting Kernel, Memory, API, and Memcpy data |
| `samples/mspti_correlation/` | Associating APIs with Kernels through `correlationId` |
| `samples/mspti_external_correlation/` | Push/Pop usage of external correlation IDs |
| `samples/mspti_hccl_activity/` | Deprecated `MSPTI_ACTIVITY_KIND_HCCL` usage for compatibility reference only, with `MSPTI_ACTIVITY_KIND_COMMUNICATION` recommended for new code |
| `samples/mspti_mstx_activity_domain/` | Domain-level Marker collection control |

For details, see [msPTI Sample Descriptions](../../../samples/README.md).
