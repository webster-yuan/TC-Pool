# # TC-Pool (Thread-Caching Memory Pool)

## 1. Introduction
This project is a high-concurrency memory pool implementation inspired by the core ideas of Google's **TCMalloc (Thread-Caching Malloc)**. It aims to provide a more efficient memory allocation scheme with less lock contention than the standard library `malloc` and `free` in multi-threaded environments.

### Key Features
- **Reduced Lock Contention**: A three-tier caching architecture ensures most allocations happen in thread-local storage.
- **Reduced Fragmentation**: Uses page-based allocation and alignment strategies to control internal fragmentation, and merges Spans to reduce external fragmentation.
- **Efficient Address Mapping**: Utilizes a Radix Tree to optimize the lookup speed from memory addresses to management structures (Spans).

## 2. Software Architecture
The project employs a three-tier caching system:

### Layer 1: Thread Cache
- **Implementation**: Each thread has its own `ThreadCache` instance (via TLS).
- **Function**: Handles allocations < 256KB without locking by using thread-local `FreeLists`.
- **Mechanism**: Implements a "slow start" algorithm to dynamically adjust the number of objects fetched from the Central Cache.

### Layer 2: Central Cache
- **Implementation**: A global singleton managing multiple `SpanLists`.
- **Function**: Supplies memory blocks to `ThreadCache` and reclaims surplus memory.
- **Mechanism**: Bucket-level locking minimizes contention, as threads only compete when accessing the same size bucket.

### Layer 3: Page Cache
- **Implementation**: A global singleton managing memory in pages (8KB per page).
- **Function**: Provides `Spans` to the `Central Cache`. Supports splitting and merging of Spans (coalescing adjacent free pages) to mitigate external fragmentation.
- **Large Objects**: Allocations > 256KB are handled directly by the Page Cache.

---

## 3. Technical Details
- **TLS (Thread Local Storage)**: Uses `__thread` (or `thread_local`) to ensure lock-free access to thread caches.
- **Radix Tree**: Implements single, double, and triple-level radix trees for $O(1)$ address-to-Span mapping, eliminating the need for global locks during deallocation.
- **Custom Object Pool**: To avoid recursion and dependency on `malloc`, internal structures like `Span` objects are managed by a custom fixed-size memory pool.
- **Cross-Platform**: Abstracts system-level calls using `VirtualAlloc` (Windows) and `mmap` (Linux).

---

## 4. API Reference
The project provides easy-to-use interfaces:

```cpp
// Allocate memory
void* ConcurrentAlloc(size_t size);

// Free memory
void ConcurrentFree(void* ptr);
```

---

## 5. Performance Benchmarking
The `Benchmark.cc` script compares `ConcurrentAlloc` with the standard `malloc`.

### Test Setup
- Threads: Configurable (1~16)
- Rounds: 10
- Allocations per round: 10,000

### Running the Benchmark
1. Compile using `make`.
2. Execute `./Benchmark` to see the results.

---

## 6. Build and Run
### Prerequisites
- C++11 compatible compiler (GCC/Clang/MSVC)
- Pthread support (Linux)

### Commands
#### Linux Environment
```bash
make
./UnitTest    # Run unit tests
./Benchmark   # Run benchmark
```

#### Windows 10 Environment (MinGW)
Ensure MinGW-w64 is installed and `g++` and `mingw32-make` are in your PATH.
```powershell
mingw32-make
.\UnitTest.exe    # Run unit tests
.\Benchmark.exe   # Run benchmark
```

---

## 7. File Structure
- `Common.h`: Definitions for `Span`, `FreeList`, and alignment logic.
- `ConcurrentAlloc.h`: Public API.
- `ThreadCache.cc/h`: Thread-local cache implementation.
- `CentralCache.cc/h`: Centralized cache management.
- `PageCache.cc/h`: Page-level memory management.
- `PageMap.h`: Radix tree implementation.
- `ObjectPool.h`: Fixed-size memory pool for internal objects.
- `Benchmark.cc`: Performance testing suite.

## 8. Interview Guide (QA)
This project covers extensive low-level knowledge in operating systems, concurrent programming, and memory management. To assist with learning and review, I have prepared a detailed QA document:
- **[Interview Guide (INTERVIEW_QA.md)](mds/INTERVIEW_QA.md)**: Covers lock optimization, fragmentation strategies, Radix Tree applications, and more.
