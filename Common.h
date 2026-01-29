#pragma once
#include <iostream>
#include <assert.h>
#include <pthread.h>
#include <mutex>
#include <algorithm>
#include <unordered_map>
#include <stdexcept>
#include <vector>
#include <thread>
#include <atomic>

#ifdef _WIN32
#include <Windows.h>
#else
#include <unistd.h>
#include <sys/mman.h>
#endif

using std::cout;
using std::endl;

// threadCache的最大允许内存是256KB
static const int MAX_BYTES = 256 * 1024;
// thread cache 和 central cache自由链表哈希桶的表,也就是说有多少个桶(根据范围映射规则得到)
static const int NFREELIST = 208;
// pageCache的哈希桶结构,设置页的个数为128,因为下标是从0开始,为了方便访问往后挪一位
static const int NPAGES = 129;

static const int PAGE_SHIFT = 13;

// Linux环境下对于64位和32位的条件编译
#ifdef __x86_64__
typedef unsigned long long PAGE_ID;
#elif __i386__
typedef int PAGE_ID;
#else
#error "Unsupported architecture"
#endif

inline static void SystemFree(void *ptr, size_t objSize)
{
#ifdef _WIN32
    VirtualFree(ptr, 0, MEM_RELEASE);
#else
    // 获取系统页面大小
    long page_size = sysconf(_SC_PAGESIZE);
    // 根据页面大小调整大小
    size_t adjustedSize = ((objSize + page_size - 1) / page_size) * page_size;
    // 释放内存
    munmap(ptr, adjustedSize);
#endif
}


inline static void *SystemAlloc(int kpage)
{
    void *ptr = nullptr;

#ifdef _WIN32
    ptr = VirtualAlloc(0, kpage << 13, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
#else
    // Linux环境下使用mmap分配内存
    ptr = mmap(0, kpage << 13, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (ptr == MAP_FAILED)
    {
        throw std::bad_alloc();
    }
#endif
    return ptr;
}

// 针对全局变量考虑避免出现同名的重复定义的情况出现,导致连接错误
static void* &NextObj(void *obj)
{
    return *(void **)obj;
}

// 管理切分好的小对象的链表
class FreeList
{
public:
    void Push(void *obj)
    {
        assert(obj);
        // 头插
        NextObj(obj) = _freeList;
        _freeList = obj;

        ++_size;
    }
    void PushRange(void *start, void *end, int n)
    {
        NextObj(end) = _freeList;
        _freeList = start;
        _size += n;
    }
    void PopRange(void *&start, void *&end, int n)
    {
        assert(n <= _size);
        start = _freeList;
        end = start;
        // 自由链表end往后走n-1步[start,end]正好是n个
        for (int i = 0; i < n - 1; i++)
        {
            end = NextObj(end);
        }
        _freeList = NextObj(end);
        NextObj(end) = nullptr;
        _size -= n;
    }
    void *Pop()
    {
        assert(_freeList);
        // 头删
        void *obj = _freeList;
        _freeList = NextObj(obj);
        --_size;
        return obj;
    }
    bool empty()
    {
        return _freeList == nullptr;
    }
    // 传引用返回,才能在外面更改值
    int &MaxSize()
    {
        return _maxSize;
    }
    int Size()
    {
        return _size;
    }

private:
    int _maxSize = 1;

    void *_freeList = nullptr; // 给定缺省值,默认初始化,避免后续因为随机分配的随机值导致判空逻辑错误

    int _size = 0; // 不显示初始化,会调用默认构造函数,初始化为一个随机值导致size大小出错
};

// 计算对象大小的对齐映射规则
//	// 整体控制在最多10%左右的内碎片浪费
// [1,128]					8byte对齐	    freelist[0,16)
// [128+1,1024]				16byte对齐	    freelist[16,72)
// [1024+1,8*1024]			128byte对齐	    freelist[72,128)
// [8*1024+1,64*1024]		1024byte对齐     freelist[128,184)
// [64*1024+1,256*1024]		8*1024byte对齐   freelist[184,208)
class SizeClass
{
public:
    // <需要开辟大小，对齐数字>
    // static inline int _RoundUp(int size, int alignNum)
    // {
    //     int alignSize = 0;
    //     if (size % alignNum != 0)
    //     {
    //         alignSize = (size / alignNum + 1) * alignNum;
    //         // 当size<8时，就开辟8字节，向上对齐的规则
    //     }
    //     else
    //     {
    //         alignSize = size;
    //     }
    //     return alignSize;
    // }
    static inline int _RoundUp(int bytes, int alignNum)
    {
        return ((bytes + alignNum - 1) & ~(alignNum - 1));
    }
    static inline int RoundUp(int size)
    {
        if (size <= 128)
        {
            return _RoundUp(size, 8);
        }
        else if (size <= 1024)
        {
            return _RoundUp(size, 16);
        }
        else if (size <= 8 * 1024)
        {
            return _RoundUp(size, 1028);
        }
        else if (size <= 64 * 1024)
        {
            return _RoundUp(size, 1024);
        }
        else if (size <= 256 * 1024)
        {
            return _RoundUp(size, 8 * 1024);
        }
        else
        {
            // assert(false);
            // return -1;
            // 当申请内存超过256KB,就直接以页为单位对齐,也就是8KB
            return _RoundUp(size, 1 << PAGE_SHIFT);
        }
    }

public:
    // 1~8字节分配的都是下标为0的桶（链表）
    // 9~16字节分配的都是下标为1的桶（链表）
    // ...
    // static inline int _Index(int bytes, int alignNum)
    // {
    //     if (bytes % alignNum == 0)
    //     {
    //         return bytes / alignNum - 1;
    //     }
    //     else
    //     {
    //         return bytes / alignNum;
    //     }
    // }
    static inline int _Index(int bytes, int align_shift)
    {
        return ((bytes + (1 << align_shift) - 1) >> align_shift) - 1;
    }
    // 计算映射的哪一个自由链表桶
    static inline int Index(int bytes)
    {
        assert(bytes <= MAX_BYTES);
        // 每个区间有多少个链
        static int group_array[4] = {16, 56, 56, 56};
        if (bytes <= 128)
        {
            return _Index(bytes, 3);
        }
        else if (bytes <= 1024)
        {
            return _Index(bytes - 128, 4) + group_array[0];
        }
        else if (bytes <= 8 * 1024)
        {
            return _Index(bytes - 1024, 7) + group_array[1] + group_array[0];
        }
        else if (bytes <= 64 * 1024)
        {
            return _Index(bytes - 8 * 1024, 10) + group_array[2] + group_array[1] + group_array[0];
        }
        else if (bytes <= 256 * 1024)
        {
            return _Index(bytes - 64 * 1024, 13) + group_array[3] + group_array[2] + group_array[1] + group_array[0];
        }
        else
        {
            assert(false);
        }
        return -1;
    }

    // 一次thread cache从中心缓存获取多少个
    static int NumMoveSize(int size)
    {
        assert(size > 0);

        // [2, 512]，一次批量移动多少个对象的(慢启动)上限值
        // 小对象一次批量上限高
        // 小对象一次批量上限低
        // MAX_BYTES = 256KB
        // if size=8B  then num=3W >2    上限最多是512倍
        // if size =256 KB then num = 1 < 2 下限至少是2倍
        int num = MAX_BYTES / size;
        if (num < 2)
            num = 2;

        if (num > 512)
            num = 512;

        return num;
    }

    // 计算一次向系统获取几个页
    // 单个对象 8byte
    // ...
    // 单个对象 256KB
    static int NumMovePage(int size)
    {
        int num = NumMoveSize(size);
        int npage = num * size;
        // 右移13的作用就相当于/=8K
        npage >>= PAGE_SHIFT;
        if (npage == 0)
            npage = 1;
        return npage;
    }
};

// 管理多个连续页的大块内存跨度结构
struct Span
{
    PAGE_ID _pageId=0; // 大块内存的起始页号
    int _n=0;       // 页的数量

    Span *_next=nullptr; // 双向链表结构
    Span *_prev=nullptr;

    bool _isUsed=false; // 标识是否正在被使用,没有被使用的就可以合并到pagecache中

    int _objSize = 0; // 在span中切出来的小对象的大小,因为都是按照一般大去切的

    int _useCount=0; // 每个span中的切割好的,被分配给threadCache的对象个数
    void *_freeList=nullptr;  // 切好的小块内存的自由链表结构,方便管理
};

// 带头双向循环链表
class SpanList
{
public:
    SpanList()
    {
        _head = new Span;
        _head->_next = _head;
        _head->_prev = _head;
    }
    Span *Begin()
    {
        return _head->_next;
    }
    Span *End()
    {
        return _head;
    }
    bool Empty()
    {
        return _head->_next == _head;
    }
    Span *PopFront()
    {
        Span *front = _head->_next;
        Erase(front);
        return front;
    }
    void PushFront(Span *span)
    {
        Insert(Begin(), span);
    }
    void Insert(Span *pos, Span *newSpan)
    {
        assert(pos);
        assert(newSpan);

        Span *prev = pos->_prev;
        // prev newspan pos
        prev->_next = newSpan;
        newSpan->_prev = prev;
        newSpan->_next = pos;
        pos->_prev = newSpan;
    }
    void Erase(Span *pos)
    {
        assert(pos);
        assert(pos != _head);

        Span *prev = pos->_prev;
        Span *next = pos->_next;

        prev->_next = next;
        next->_prev = prev;
    }
    void Lock()
    {
        _mtx.lock();
    }
    void UnLock()
    {
        _mtx.unlock();
    }

private:
    Span *_head;
    std::mutex _mtx; // 桶锁
};