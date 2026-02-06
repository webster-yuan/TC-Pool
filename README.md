# # TC-Pool (Thread-Caching Memory Pool)

## 1. 项目介绍
本项目是一个基于 Google 开源项目 **TCMalloc (Thread-Caching Malloc)** 核心思想模拟实现的高并发内存池。其目标是在多线程环境下，提供比标准库 `malloc` 和 `free` 更高效、锁竞争更少的内存分配方案。

### 核心改进点
- **减少锁竞争**：通过三级缓存架构，大部分内存申请在线程局部缓存完成。
- **减少内存碎片**：采用按页申请、按比例对齐的策略，有效控制内碎片，并通过 Span 合并减少外碎片。
- **高效地址映射**：使用基数树（Radix Tree）优化从内存地址到管理结构（Span）的查找速度。

## 2. 软件架构
项目采用三级缓存架构，逻辑分层如下：

### 第一层：Thread Cache (线程缓存)
- **实现原理**：每个线程独享一个 `ThreadCache` 对象（通过 TLS 实现）。
- **作用**：线程申请小于 256KB 的内存时，直接从自己的 `FreeList` 中获取，无需加锁。
- **慢启动算法**：根据申请频率动态调整从 Central Cache 获取的对象数量。

### 第二层：Central Cache (中心缓存)
- **实现原理**：全局单例，管理多个 `SpanList`（带头双向循环链表）。
- **作用**：为 `ThreadCache` 提供内存块，并回收 `ThreadCache` 中过剩的内存。
- **桶锁机制**：只有当多个线程同时访问同一个大小对应的桶时才会发生锁竞争，大大降低了锁的粒度。

### 第三层：Page Cache (页缓存)
- **实现原理**：全局单例，按页（8KB）管理大块内存。
- **作用**：为 `Central Cache` 提供 `Span`（跨度对象）。支持 Span 的切分与合并（相邻空闲页合并为大页），减少内存外部碎片。
- **大对象处理**：超过 256KB 的大内存申请直接在 Page Cache 中进行分配。

---

## 3. 核心技术细节
- **TLS (Thread Local Storage)**：通过 `__thread` 关键字实现线程局部变量，保证每个线程访问自己的缓存时无需加锁。
- **基数树 (Radix Tree)**：在释放内存时，需要根据地址找到对应的 `Span`。项目实现了单层、双层、三层基数树，将查找复杂度降低到 $O(1)$，且避免了加锁查找。
- **定长内存池 (ObjectPool)**：为了彻底脱离 `malloc`，内部管理组件（如 `Span` 对象）的创建使用了自定义的定长内存池。
- **多平台支持**：封装了 Windows 的 `VirtualAlloc` 和 Linux 的 `mmap`，支持跨平台运行。

---

## 4. 接口说明
项目提供了类似标准库的接口：

```cpp
// 申请内存
void* ConcurrentAlloc(size_t size);

// 释放内存
void ConcurrentFree(void* ptr);
```

---

## 5. 性能测试
项目包含 `Benchmark.cc` 脚本，可对比 `ConcurrentAlloc` 与原生 `malloc` 在多线程环境下的表现。

### 测试环境
- 线程数：1~16 可选
- 轮次：10 轮
- 单轮申请次数：10,000 次

### 运行方法
1. 使用 `make` 编译项目。
2. 运行 `./Benchmark` 查看耗时对比。

---

## 6. 安装与运行
### 依赖
- 支持 C++11 及以上标准的编译器 (GCC/Clang/MSVC)
- Linux 环境需支持 `pthread`

### 编译运行
#### Linux 环境
```bash
make
./UnitTest    # 运行单元测试
./Benchmark   # 运行性能测试
```

#### Windows 10 环境 (MinGW)
确保已安装 MinGW-w64 并且 `g++` 与 `mingw32-make` 已加入环境变量。
```powershell
mingw32-make
.\UnitTest.exe    # 运行单元测试
.\Benchmark.exe   # 运行性能测试
```

---

## 7. 项目文件说明
- `Common.h`：公共头文件，包含 `Span`、`FreeList`、对齐规则等定义。
- `ConcurrentAlloc.h`：顶层对外的 API 接口。
- `ThreadCache.cc/h`：线程缓存实现。
- `CentralCache.cc/h`：中心缓存实现。
- `PageCache.cc/h`：页缓存实现。
- `PageMap.h`：基于基数树的映射表。
- `ObjectPool.h`：定长对象池，用于内部管理结构的内存分配。
- `Benchmark.cc`：性能基准测试。

## 8. 面试指南 (QA)
本项目涵盖了大量操作系统、并发编程及内存管理的底层知识点。为了方便学习与复习，我整理了一份详尽的面试常见问题及解答：
- **[面试指南 (INTERVIEW_QA.md)](mds/INTERVIEW_QA.md)**：包含锁优化、内存碎片解决、基数树应用等核心面试点。
