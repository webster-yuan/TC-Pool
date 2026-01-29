#include "CentralCache.h"
#include "PageCache.h"

CentralCache CentralCache::_sInst;

// 获取一个非空的span
Span *CentralCache::GetOneSpan(SpanList &list, int size)
{
    // cout<<"CentralCache::GetOneSpan,size: "<<size<<endl;

    // 遍历带头双向循环链表,找到不空的span
    Span *it = list.Begin();
    while (it != list.End())
    {
        if (it->_freeList != nullptr)
        {
            return it;
        }
        else
        {
            it = it->_next;
        }
    }
    // 此处解锁是为了不影响其他线程释放内存回到central cache
    list.UnLock();

    // cout<<"开始向PageCache申请"<<endl;

    PageCache::getInstance()->Lock();
    // 到这里,说明没有空闲的span,只能找pageCache要.
    // size是单个对象的大小,需要根据多少页来申请.
    // 越大要的页数就越多
    Span *span = PageCache::getInstance()->NewSpan(SizeClass::NumMovePage(size));
    span->_isUsed = true;
    span->_objSize=size;
    PageCache::getInstance()->UnLock();
    // 对获取到的span进行切分,是不需要给pagecache加锁的,因为别的线程访问不到,还没挂到pagecache上呢

    // span在central cache上需要按照桶结构切好了,再挂接上
    // 通过页号计算页的起始地址,起始地址=页号*8*1024Byte=页号*2^13=页号<<13位
    char *start = (char *)(span->_pageId << PAGE_SHIFT);
    // 计算span的内存大小
    int bytes = span->_n << PAGE_SHIFT;
    // 把大块内存切成自由链表并挂起,使用尾插的方式可以保证之间的地址是从小到大的,避免让链表节点地址倒过来
    char *end = start + bytes;
    // 1. 先切下来一块做头
    // 把大块内存切成自由链表链接起来
	// 1、先切一块下来去做头，方便尾插
    span->_freeList = start;
	start += size;
	void* tail = span->_freeList;
	while (start < end)
	{
		NextObj(tail) = start;
		tail = start;
		start += size;
	}

    // 最后一个节点的下一个位置要置空,否则就会带有偶然性,有的时候会崩,有的时候又没事wc
    NextObj(tail)=nullptr;

    // 2. 将span插入到list哈希桶的头位置
    //  此时是需要加锁的,在你挂回centralcache上时
    list.Lock();
    list.PushFront(span);
    return span;
}

// 从中心缓存获取一定数量的对象给thread cache
int CentralCache::FetchRangeObj(void *&start, void *&end, int batchNum, int size)
{
    // cout<<"CentralCache::FetchRangeObj,size: "<<size <<"batchNum: "<<batchNum<<endl;

    // 1. 计算是central cache哪个桶的
    int index = SizeClass::Index(size);
    // 桶位置可能有,可能没有
    // 桶先加锁
    _spanLists[index].Lock();
    // 获取得到的span是一个已经切割每一块为size大小对象的自由链表
    Span *span = GetOneSpan(_spanLists[index], size);
    assert(span);
    assert(span->_freeList);

    // 从span中拿出batchNum个节点
    start = span->_freeList;
    end = start;
    int i = 0;
    int actualNum = 1;
    // 可能会有不够的情况,所以为了避免崩溃
    while (i < batchNum - 1 && NextObj(end) != nullptr)
    {
        end = NextObj(end);
        ++i;
        ++actualNum;
    }
    span->_freeList = NextObj(end);
    NextObj(end) = nullptr;
    span->_useCount += actualNum;

    // 桶再解锁
    _spanLists[index].UnLock();
    return actualNum;
}
// 将一定数量的对象释放到span跨度
// central cache的哈希桶结构是 spanLists,元素是span可切割为n个index大小对象
// 需要byte_size就是为了方便计算应该给到几号桶,所以需要计算
void CentralCache::ReleaseListToSpans(void *start, int byte_size)
{
    // 1. 先计算属于哪个桶
    // (byte_size虽然不是这次还回来的内存的大小,但是根据Index约定好的映射规则,是能找到自由链表桶的)
    int index = SizeClass::Index(byte_size);
    _spanLists[index].Lock();
    // 将这个由内存节点组成的桶的每个节点,分别找到他们应该在的span,放到里面
    while (start)
    {
        void *next = NextObj(start);
        // 1. 找到start这个内存节点属于哪个span
        Span *span = PageCache::getInstance()->MapObjectToSpan(start);
        // 2. 头插到span上(CentralCache的span是切割好的链表)
        NextObj(start) = span->_freeList;
        span->_freeList = start;
        span->_useCount--;
        if (span->_useCount == 0)
        {
            // 说明span的切分出去的所有内存都回来了,就可以把这个span回收给pagecache
            _spanLists[index].Erase(span);
            span->_freeList = nullptr;
            span->_next = nullptr;
            span->_prev = nullptr;

            // 释放span给page cache时，使用page cache的锁就可以了
            // 这时把桶锁解掉
            _spanLists[index].UnLock();

            // 把span归还给page cache,来进行前后页的合并
            PageCache::getInstance()->Lock();
            PageCache::getInstance()->ReleaseSpanToPageCache(span);
            PageCache::getInstance()->UnLock();

            _spanLists[index].Lock();
        }
        start = next;
    }
    _spanLists[index].UnLock();
}
