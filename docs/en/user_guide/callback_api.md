# Callback API Usage Guide

## 1. Overview

The Callback API allows you to register callback functions before and after Runtime API or HCCL API calls, implementing custom logic such as interception, instrumentation, and data collection.

### 1.1 Core Concepts

- **Domain**: Callback domain that identifies a group of related API functions. Currently, `MSPTI_CB_DOMAIN_RUNTIME` and `MSPTI_CB_DOMAIN_HCCL` are supported.
- **Callback ID**: Callback identifier that identifies a specific API function in a Domain (for example, `MSPTI_CBID_RUNTIME_LAUNCH`).
- **Callback Site**: Callback point that indicates whether the callback occurs at the API call entry (`MSPTI_API_ENTER`) or exit (`MSPTI_API_EXIT`).
- **Subscriber**: Subscriber handle created through `msptiSubscribe`. It is globally unique, with only one subscriber supported at a time.
- **Userdata**: User-defined data that you can pass in at subscription time and that msPTI passes through in every callback.

### 1.2 Working Process

```text
msptiSubscribe → msptiEnableCallback / msptiEnableDomain → Run the service code
    → Callbacks are triggered (ENTER / EXIT) → msptiUnsubscribe
```

---

## 2. Working Mechanism of the Callback API

The Callback API allows you to insert custom callbacks when the instrumented application calls Runtime or HCCL interfaces. msPTI triggers callbacks synchronously at the entry and exit of each interface call, and you can perform interception, instrumentation, and data collection in the callbacks.

### 2.1 Terminology

1. **Callback Domain**

    Callbacks are grouped by domain, and each domain corresponds to a group of related interfaces. The following domains are supported:

    | Callback Domain | Description |
    | --- | --- |
    | `MSPTI_CB_DOMAIN_RUNTIME` | Callback domain of Runtime (ACL Runtime) interfaces, covering interfaces for devices, contexts, streams, Kernel launch, and memory operations. |
    | `MSPTI_CB_DOMAIN_HCCL` | Callback domain of HCCL communication interfaces, covering communication operations such as AllReduce, Broadcast, and Send/Recv. |

    Only interfaces that are defined in `mspti_cbid.h` and injected by msPTI generate callbacks. Interfaces that are not injected do not trigger callbacks.

2. **Callback ID**

    Each callback has a unique ID within its domain, which you can use to distinguish specific interfaces in the callback function. The IDs in the Runtime Domain are defined by `msptiCallbackIdRuntime`, and the IDs in the HCCL Domain are defined by `msptiCallbackIdHccl`. For the complete list, see `mspti_cbid.h`. You can also use `msptiGetCallbackName` to obtain the interface name that corresponds to an ID.

3. **Callback Function**

    The callback function type is `msptiCallbackFunc`, which has the following parameters:

    - `userdata`: User data passed in at subscription time. msPTI passes it through unchanged.
    - `domain`: Callback domain, used to distinguish Runtime from HCCL.
    - `cbid`: Callback ID, used to distinguish specific interfaces.
    - `cbdata`: Data of the current callback, including the callback site and the interface name. For the structure definition, see section 3.3.

    `cbdata` and the content that it points to are valid only during the execution of the current callback. If you need them after the callback returns, copy them yourself.

4. **Callback Site**

    The callback site identifies the stage of the interface call at which the callback occurs:

    - `MSPTI_API_ENTER`: triggered before the real interface call.
    - `MSPTI_API_EXIT`: triggered after the real interface call returns.

    After you enable a Callback ID, both the ENTER and EXIT callbacks of that interface are triggered. In a normal call, they appear in pairs. If you enable or disable callbacks dynamically during an interface call, only one of the callback sites may be observed.

5. **Subscriber**

    A subscriber associates your callback function with one or more interfaces. Only one subscriber is supported at a time. A repeated call to `msptiSubscribe` returns `MSPTI_ERROR_MULTIPLE_SUBSCRIBERS_NOT_SUPPORTED`. To initialize a new subscriber, call `msptiUnsubscribe` first to unsubscribe the existing one.

### 2.2 Callback Triggering Process

msPTI takes over supported Runtime and HCCL interfaces through `LD_PRELOAD` injection. When an application calls these interfaces, the process is as follows:

1. Enter the interface wrapper and prepare the callback context.
2. If the corresponding Callback ID is enabled, call your callback synchronously at the ENTER site.
3. Call the real Runtime or HCCL interface.
4. After the interface returns, call your callback synchronously again at the EXIT site. The EXIT callback is triggered even if the interface call fails.
5. Return the interface return value to the application.

Callbacks run synchronously in the application thread that calls the interface and do not go through an internal msPTI thread. A multi-threaded application may trigger callbacks in several threads at the same time. Therefore, callback functions must be thread-safe. In addition, the callback duration counts toward the duration of the instrumented interface.

### 2.3 Subscription and Enablement Rules

- `msptiSubscribe` only creates a subscriber and does not enable any callback.
- Use `msptiEnableCallback` to enable or disable the callback of a specific Callback ID in a specific Domain.
- Use `msptiEnableDomain` to enable or disable all callbacks in an entire Domain at once. Use `msptiEnableAllDomains` to operate on all Domains.
- You can enable or disable callbacks at any time during collection, which suits segmented collection. Serialize the enable and query operations on the same subscriber, and avoid concurrent calls to `msptiEnableCallback`, `msptiEnableDomain`, `msptiEnableAllDomains`, and `msptiGetCallbackState`.
- Use `msptiGetCallbackState` to query the enable state of a single callback, `msptiGetEnabledCallbacks` to obtain the list of enabled callbacks in a Domain, and `msptiSupportedDomains` to obtain the supported Domains and the Callback ID ranges.
- Callback enablement depends on a valid `libmspti.so` loaded through `LD_PRELOAD`. Otherwise, the API returns `MSPTI_ERROR_WITHOUT_LD_PRELOAD`. If the subscriber is not initialized, the API returns `MSPTI_ERROR_NOT_INITIALIZED`. If the subscriber, Domain, or Callback ID is invalid, the API returns `MSPTI_ERROR_INVALID_PARAMETER`.

### 2.4 Constraints on Callback Functions

- **Keep it lightweight**: Callbacks run synchronously in service threads. Therefore, time-consuming operations such as file writes, network transfers, and large memory allocations directly increase the interface duration. Record data in the callback only, and hand the subsequent processing to a background thread.
- **Avoid recursive calls**: Do not call intercepted Runtime or HCCL interfaces (such as Kernel launch and memory copy) again in a callback. Otherwise, the callback may be triggered recursively, which causes an infinite loop or a stack overflow.
- **Avoid changing the subscription state**: Do not call `msptiSubscribe`, `msptiUnsubscribe`, `msptiFinalize`, or enable or disable a callback in a callback function. These operations change the subscription state and may cause reentrancy or a deadlock.
- **Do not retain pointers**: `cbdata` and its content are valid only during callback execution. msPTI does not guarantee their validity after the callback returns.
- **Do not throw exceptions**: A callback function must handle errors itself and prevent exceptions from propagating to the call stack of the intercepted interface.

### 2.5 Collaboration with Other APIs and Cleanup

- You can use the Callback API and the Activity API together. Instrument with `mstxMarkA` in the callback, and enable kinds such as `MSPTI_ACTIVITY_KIND_MARKER` and `MSPTI_ACTIVITY_KIND_KERNEL`. Then you can correlate the API call context with Kernel execution data.
- When collection ends, you are advised to call `msptiActivityFlushAll` first to deliver the remaining Activity data, and then call `msptiUnsubscribe`. Note that neither `msptiUnsubscribe` nor `msptiFinalize` flushes the Activity buffer automatically.
- `msptiFinalize` stops the Activity collection pipeline first and then unsubscribes the subscriber. Use it to clean up before the process exits. You can call this API repeatedly.

---

## 3. Enumerations and Data Structures

### 3.1 Callback Domain

```c
typedef enum {
    MSPTI_CB_DOMAIN_INVALID = 0,     // Invalid domain
    MSPTI_CB_DOMAIN_RUNTIME = 1,     // Runtime API callback domain
    MSPTI_CB_DOMAIN_HCCL = 2,        // HCCL communication callback domain
} msptiCallbackDomain;
```

### 3.2 Callback Site

```c
typedef enum {
    MSPTI_API_ENTER = 0,   // API entry callback
    MSPTI_API_EXIT = 1,    // API exit callback
} msptiApiCallbackSite;
```

### 3.3 Callback Data (Data Structure)

The callback function receives data that contains context information about the call:

```c
typedef struct {
    msptiApiCallbackSite callbackSite;   // Callback site (ENTER / EXIT)
    const char *functionName;            // API function name
    const void *functionParams;          // API function parameters
    const void *functionReturnValue;     // API return value (valid only on EXIT)
    const char *symbolName;              // Kernel symbol name (valid only for Launch-type callbacks)
    uint64_t correlationId;              // Correlation ID, corresponding to the Activity API records
    uint64_t reserved1;                  // Reserved
    uint64_t reserved2;                  // Reserved
    uint64_t *correlationData;           // Shared data between the entry and exit
} msptiCallbackData;
```

### 3.4 Runtime Callback ID

The `msptiCallbackIdRuntime` enumeration defines the callback IDs that can be subscribed in the Runtime Domain, covering functions such as device management, context, stream, Kernel launch, and memory operations:

| Callback ID | Value | Description |
| --- | --- | --- |
| `MSPTI_CBID_RUNTIME_DEVICE_SET` | 1 | Set the device. |
| `MSPTI_CBID_RUNTIME_DEVICE_RESET` | 2 | Reset the device. |
| `MSPTI_CBID_RUNTIME_LAUNCH` | 10 | Launch the Kernel. |
| `MSPTI_CBID_RUNTIME_CPU_LAUNCH` | 11 | CPU Kernel launch |
| `MSPTI_CBID_RUNTIME_AICPU_LAUNCH` | 12 | AICPU Kernel launch |
| `MSPTI_CBID_RUNTIME_MALLOC` | 15 | Device memory allocation |
| `MSPTI_CBID_RUNTIME_FREE` | 16 | Device memory release |
| `MSPTI_CBID_RUNTIME_MALLOC_HOST` | 17 | Host memory allocation |
| `MSPTI_CBID_RUNTIME_MEMCPY` | 22 | Memory copy |
| `MSPTI_CBID_RUNTIME_MEMCPY_ASYNC` | 24 | Asynchronous memory copy |
| `MSPTI_CBID_RUNTIME_MEM_SET` | 27 | Memory set |
| ... | ... | For the complete list, see `mspti_cbid.h`. |

### 3.5 HCCL Callback ID

The `msptiCallbackIdHccl` enumeration defines the callback IDs that can be subscribed in the HCCL Domain:

| Callback ID | Value | Description |
| --- | --- | --- |
| `MSPTI_CBID_HCCL_ALLREDUCE` | 1 | AllReduce operation |
| `MSPTI_CBID_HCCL_BROADCAST` | 2 | Broadcast operation |
| `MSPTI_CBID_HCCL_ALLGATHER` | 3 | AllGather operation |
| `MSPTI_CBID_HCCL_REDUCE_SCATTER` | 4 | ReduceScatter operation |
| `MSPTI_CBID_HCCL_REDUCE` | 5 | Reduce operation |
| `MSPTI_CBID_HCCL_ALL_TO_ALL` | 6 | AllToAll operation |
| `MSPTI_CBID_HCCL_SEND` | 10 | Send operation |
| `MSPTI_CBID_HCCL_RECV` | 11 | Recv operation |
| `MSPTI_CBID_HCCL_BARRIER` | 8 | Barrier operation |

---

## 4. API Function Reference

### 4.1 Subscription and Unsubscription

#### 4.1.1 `msptiSubscribe`

Registers a callback subscriber. Only one subscriber is supported at a time.

```c
msptiResult msptiSubscribe(
    msptiSubscriberHandle *subscriber,  // [out] Subscriber handle
    msptiCallbackFunc callback,          // [in]  Callback function
    void *userdata);                     // [in]  User-defined data (passed through)
```

- Callback function signature:

```c
typedef void (*msptiCallbackFunc)(
    void *userdata,                    // User data passed in at subscription time
    msptiCallbackDomain domain,        // Callback domain
    msptiCallbackId cbid,              // Callback ID
    const msptiCallbackData *cbdata);  // Callback data
```

- This API only creates a subscriber and does not enable any callback. You must also call `msptiEnableDomain` or `msptiEnableCallback`.
- Only one subscriber is supported at a time. If a subscriber already exists, another call returns `MSPTI_ERROR_MULTIPLE_SUBSCRIBERS_NOT_SUPPORTED`, and you must call `msptiUnsubscribe` first.
- If `subscriber` is NULL, the API returns `MSPTI_ERROR_INVALID_PARAMETER`. If internal initialization fails, the API returns `MSPTI_ERROR_INNER`.
- After a successful subscription, msPTI starts internal resources for Activity collection and time synchronization. You are advised to complete the subscription before the service code starts.

#### 4.1.2 `msptiUnsubscribe`

Unsubscribes the subscriber and stops all callbacks.

```c
msptiResult msptiUnsubscribe(msptiSubscriberHandle subscriber);
```

- Unsubscription stops the internal msPTI collection thread at the same time. This API does **not** flush the Activity buffer automatically. If you also use the Activity API, call `msptiActivityFlushAll` first.
- If the subscriber handle does not match the current subscription, the API returns `MSPTI_ERROR_INVALID_PARAMETER`. A repeated unsubscription is safely ignored.

### 4.2 Callback Enablement

#### 4.2.1 `msptiEnableDomain`

Enables or disables the callbacks of an entire Domain. A non-zero `enable` value enables the callbacks, and 0 disables them. On enablement, the API traverses all valid Callback IDs in the Domain.

```c
msptiResult msptiEnableDomain(
    uint32_t enable,                  // 1 to enable, 0 to disable
    msptiSubscriberHandle subscriber,  // Subscriber handle
    msptiCallbackDomain domain);       // Callback domain
```

- If the subscriber is not initialized, the API returns `MSPTI_ERROR_NOT_INITIALIZED`. If `LD_PRELOAD` is not set correctly, the API returns `MSPTI_ERROR_WITHOUT_LD_PRELOAD`. If the Domain or the subscriber is invalid, the API returns `MSPTI_ERROR_INVALID_PARAMETER`.

#### 4.2.2 `msptiEnableCallback`

Enables or disables the callback of a specific Callback ID in a specific Domain.

```c
msptiResult msptiEnableCallback(
    uint32_t enable,                  // 1 to enable, 0 to disable
    msptiSubscriberHandle subscriber,  // Subscriber handle
    msptiCallbackDomain domain,        // Callback domain
    msptiCallbackId cbid);             // Callback ID
```

- After enablement, both the ENTER and EXIT callbacks of the interface are triggered.
- The error codes are the same as those of `msptiEnableDomain`. If the Callback ID is beyond the valid range of the current Domain, the API returns `MSPTI_ERROR_INVALID_PARAMETER`.

---

## 5. Use Scenarios and Examples

### 5.1 Scenario 1: Domain-Level Callback Interception

Subscribe to the entire Runtime Domain and print the function name before and after each Runtime API call. This is suitable for full API call tracking.

```cpp
#include <cstdio>
#include "mspti.h"

void MyCallback(void *userdata, msptiCallbackDomain domain,
                msptiCallbackId cbid, const msptiCallbackData *cbdata) {
    if (domain != MSPTI_CB_DOMAIN_RUNTIME) return;

    if (cbdata->callbackSite == MSPTI_API_ENTER) {
        printf("[ENTER] %s\n", cbdata->functionName);
    } else if (cbdata->callbackSite == MSPTI_API_EXIT) {
        printf("[EXIT]  %s\n", cbdata->functionName);
    }
}

int main() {
    msptiSubscriberHandle subscriber = nullptr;

    // 1. Subscribe to callbacks
    msptiSubscribe(&subscriber, MyCallback, nullptr);

    // 2. Enable the entire Runtime Domain
    msptiEnableDomain(1, subscriber, MSPTI_CB_DOMAIN_RUNTIME);

    // 3. Run the service code (triggers API calls)
    // DoYourWork();

    // 4. Unsubscribe
    msptiUnsubscribe(subscriber);
    return 0;
}
```

### 5.2 Scenario 2: Specific API Callback and Userdata Passing

Subscribe only to `MSPTI_CBID_RUNTIME_LAUNCH` and pass the context and stream through userdata in the callback, combined with MSTX for custom instrumentation.

```cpp
#include <cstdio>
#include <cstdlib>
#include "mspti.h"
#include "mstx/ms_tools_ext.h"

// User data passed through
struct UserData {
    aclrtContext *context;
    aclrtStream *stream;
};

void LaunchCallback(void *userdata, msptiCallbackDomain domain,
                    msptiCallbackId cbid, const msptiCallbackData *cbdata) {
    if (domain != MSPTI_CB_DOMAIN_RUNTIME || !userdata) return;
    if (cbid != MSPTI_CBID_RUNTIME_LAUNCH) return;

    auto *ud = (UserData*)userdata;

    if (cbdata->callbackSite == MSPTI_API_ENTER) {
        // Instrument the Kernel Launch entry
        mstxMarkA(cbdata->functionName, *(ud->stream));
    } else if (cbdata->callbackSite == MSPTI_API_EXIT) {
        // Instrument the Kernel Launch exit
        mstxMarkA(cbdata->functionName, *(ud->stream));
    }
}

int main() {
    msptiSubscriberHandle subscriber = nullptr;
    UserData ud;
    // Initialize ud.context and ud.stream ...

    // 1. Subscribe to callbacks and pass in userdata
    msptiSubscribe(&subscriber, LaunchCallback, &ud);

    // 2. Enable a specific callback ID
    msptiEnableCallback(1, subscriber, MSPTI_CB_DOMAIN_RUNTIME,
                        MSPTI_CBID_RUNTIME_LAUNCH);

    // 3. You can also enable the Activity API to collect Marker and Kernel data
    msptiActivityEnable(MSPTI_ACTIVITY_KIND_MARKER);
    msptiActivityEnable(MSPTI_ACTIVITY_KIND_KERNEL);

    // 4. Run the service code
    // DoYourWork();

    // 5. Clean up
    msptiUnsubscribe(subscriber);
    return 0;
}
```

### 5.3 Scenario 3: Entry/Exit Shared Data

Use `correlationData` to pass data between the entry and exit callbacks:

```cpp
void CallbackWithSharedData(void *userdata, msptiCallbackDomain domain,
                             msptiCallbackId cbid, const msptiCallbackData *cbdata) {
    if (domain != MSPTI_CB_DOMAIN_RUNTIME) return;

    if (cbdata->callbackSite == MSPTI_API_ENTER) {
        // Record the start time at the entry and store it in correlationData
        uint64_t startTime = GetCurrentTimestamp();
        if (cbdata->correlationData) {
            *cbdata->correlationData = startTime;
        }
        printf("[ENTER] %s\n", cbdata->functionName);
    } else if (cbdata->callbackSite == MSPTI_API_EXIT) {
        // Get the time recorded at the entry and calculate the duration
        uint64_t startTime = cbdata->correlationData ? *cbdata->correlationData : 0;
        uint64_t endTime = GetCurrentTimestamp();
        printf("[EXIT]  %s, duration=%lu ns\n",
               cbdata->functionName, endTime - startTime);
    }
}
```

### 5.4 Scenario 4: HCCL Communication Callback

Subscribe to the HCCL Domain to monitor communication operations:

```cpp
void HcclCallback(void *userdata, msptiCallbackDomain domain,
                  msptiCallbackId cbid, const msptiCallbackData *cbdata) {
    if (domain != MSPTI_CB_DOMAIN_HCCL) return;

    const char *opName = "";
    switch (cbid) {
        case MSPTI_CBID_HCCL_ALLREDUCE:  opName = "AllReduce";  break;
        case MSPTI_CBID_HCCL_BROADCAST:  opName = "Broadcast";  break;
        case MSPTI_CBID_HCCL_ALLGATHER:  opName = "AllGather";  break;
        case MSPTI_CBID_HCCL_REDUCE:     opName = "Reduce";     break;
        default:                          opName = "Unknown";    break;
    }

    printf("[HCCL] %s %s\n",
           cbdata->callbackSite == MSPTI_API_ENTER ? "ENTER" : "EXIT",
           opName);
}

// At subscription time:
msptiEnableDomain(1, subscriber, MSPTI_CB_DOMAIN_HCCL);
```

---

## 6. Collaboration with the Activity API

The Callback API and the Activity API can be used together for more comprehensive performance analysis:

| Capability | Callback API | Activity API |
| --- | --- | --- |
| Intercept API calls in real time. | ✓ | — |
| Collect Kernel execution durations. | — | ✓ |
| Share data between the entry and exit. | ✓ | — |
| Perform custom instrumentation (MSTX). | ✓ | ✓ |
| Correlate APIs with Kernels. | ✓ (through `correlationId`) | ✓ (through `correlationId`) |

A typical collaboration pattern: use the Callback API to subscribe to Runtime callbacks and call `mstxMarkA` in the callbacks for instrumentation, while using the Activity API to collect Marker and Kernel data. This enables context field collection at the API call level and correlation analysis with Kernel execution data.

---

## 7. Complete Sample Reference

| Sample | Description |
| --- | --- |
| `samples/callback_domain/` | Subscribe to the entire Runtime Domain and print the entry and exit of each API. |
| `samples/callback_mstx/` | Subscribe to a specific Launch callback, combined with MSTX instrumentation and userdata passing. |
