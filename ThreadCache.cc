#include "ThreadCache.h"
#include "ConcurrentAlloc.h"
#include "CentralCache.h"

void *ThreadCache::FetchFromCentralCache(int index, int size)
{
    // cout<<"ThreadCache::FetchFromCentralCache,index:"<<index<<" size:"<<size<<endl;

    // 1. thread cache向central cache要内存
    // 慢启动的调节逻辑
    // 最开始不会一次向central cache一次批量要太多，因为要太多了可能用不完
    // SizeClass::NumMoveSize(size) 控制上下限,给定内存大小:[2倍对象大小,512倍对象大小]
    // _freeList[index].MaxSize() 最开始是1,控制慢启动的效果,
    // 如果一直有申请的需求,那么batchNum就会不断增长，直到上限
    // size越大，一次向central cache要的batchNum就越小
    // size越小，一次向central cache要的batchNum就越大
    // 1.1 计算得到central cache一次给thread cache batchNum个对象大小
    int batchNum = std::min(SizeClass::NumMoveSize(size), _freeList[index].MaxSize());
    if (batchNum == _freeList[index].MaxSize())
    {
        _freeList[index].MaxSize() += 1;
    }
    // 1.2 调用CentralCache函数,返回对象
    void *start = nullptr;
    void *end = nullptr;
    // 得到的内存空间,使用start end两个指针标记
    // 想申请batchNum个,但是可能central cache的span中没有那么多个,但是至少得多返回一个吧
    int actualNum = CentralCache::getInstance()->FetchRangeObj(start, end, batchNum, size);
    assert(actualNum > 0);

    // 2. 返回得到的对象,并将多分配来的内存对象,挂接到thread cache对应的哈希桶的自由链表上
    if (actualNum == 1)
    {
        assert(start == end);
        return start;
    }
    else
    {
        _freeList[index].PushRange(NextObj(start), end, actualNum - 1); // 一个返回,剩下的挂接上
        return start;
    }
}
void *ThreadCache::Allocate(int size)
{
    // cout<<"ThreadCache::Allocate,size: "<<size<<endl;

    assert(size <= MAX_BYTES);
    // 1. 获取内存对齐之后需要开辟的空间大小
    int alignSize = SizeClass::RoundUp(size);
    // 2. 计算应该是哪个桶中
    int index = SizeClass::Index(size);

    if (!_freeList[index].empty())
    {
        return _freeList[index].Pop();
    }
    else
    {
        return FetchFromCentralCache(index, alignSize);
    }
}
// 释放对象时，链表过长时，回收内存回到中心缓存
void ThreadCache::ListTooLong(FreeList &list, int size)
{
    void *start = nullptr;
    void *end = nullptr;
    list.PopRange(start, end, list.MaxSize());                    // 把16个8byte内存块还给central cache
    CentralCache::getInstance()->ReleaseListToSpans(start, size); 
}

// 函数: 想把size这么大小的内存块,按照约定对齐规则找到index号桶还回来,比如是size = 7,
//       那么规则下就是index = 8
void ThreadCache::Deallocate(void *_ptr, int size)
{
    assert(_ptr);
    assert(size <= MAX_BYTES);

    // 计算出应该在thread cache哈希桶结构中的下标
    int index = SizeClass ::Index(size);
    _freeList[index].Push(_ptr);

    // threadCache中还回来的内存如果一直累计在这里就会造成浪费,自己不用,别的线程想用用不到
    // 需要回给central cache

    // 如果还回来之后,累计的内存块个数已经超过了正常批量向central cache申请的大小,也就是按照约定的最大个数时,需要向下交付
    // 比如index=8的桶,规则下最大个数就是16个.
    if (_freeList[index].Size() >= _freeList[index].MaxSize())
    {
        ListTooLong(_freeList[index], size);
    }
}