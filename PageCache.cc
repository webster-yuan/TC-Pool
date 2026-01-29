
#include "PageCache.h"

PageCache PageCache::_sInst;

// 获取k页的span,组成span的页数作为桶号
Span *PageCache::NewSpan(int k)
{
    // cout<<"PageCache::NewSpan,k:"<<k<<endl;
    // assert(k > 0 && k < NPAGES);
    assert(k > 0);

    // 如果已经大于128页,那么直接向堆申请即可
    if (k > NPAGES - 1)
    {
        void *ptr = SystemAlloc(k);
        // Span *span = new Span;
        Span *span = _spanPool.New();
        // _pageId(页号)=地址/8*1024
        span->_pageId = (PAGE_ID)ptr >> PAGE_SHIFT;
        span->_n = k;
        _idSpanMap[span->_pageId] = span;
        // _idSpanMap.set(span->_pageId, span);
        return span;
    }

    // 1. 先查看对应桶位置有没有span
    if (!_spanLists[k].Empty())
    {
        Span *kSpan = _spanLists[k].PopFront();
        for (PAGE_ID i = 0; i < kSpan->_n; i++)
        {
            _idSpanMap[kSpan->_pageId + i] = kSpan;
            // _idSpanMap.set(kSpan->_pageId + i, kSpan);
        }
        // 返回之前记录一下
        return kSpan;
    }
    // 2. 检查一下后面的桶里面有没有Span
    for (int i = k + 1; i < NPAGES; i++)
    {
        if (!_spanLists[i].Empty())
        {
            // 拿到span,需要先切分为k页的span,挂接到central cache中和n-k页的span挂接到page cache n-k号桶
            Span *nSpan = _spanLists[i].PopFront();
            // Span *kSpan = new Span;
            Span *kSpan = _spanPool.New();

            // 使用指针的方式拿出前k个
            kSpan->_pageId = nSpan->_pageId;
            kSpan->_n = k;

            // nspan地址指针向后移动k,代表将前k个拿走了
            nSpan->_pageId += k;
            // nspan的内存描述个数减少了
            nSpan->_n -= k;

            // 将剩余的一段挂接到对应的位置
            _spanLists[nSpan->_n].PushFront(nSpan);

            // 存储nSpan的首尾页号和nSpan映射,方便pageCache回收内存时进行合并查找
            _idSpanMap[nSpan->_pageId] = nSpan;
            _idSpanMap[nSpan->_pageId + nSpan->_n - 1] = nSpan;

            // _idSpanMap.set(nSpan->_pageId, nSpan);
            // _idSpanMap.set(nSpan->_pageId + nSpan->_n - 1, nSpan);
            
            // 记录页号和起始span地址的映射关系,方便central cache回收小块内存时查找对应的span
            // pagecache中的span是由index页组成的
            for (PAGE_ID i = 0; i < kSpan->_n; i++)
            {
                _idSpanMap[kSpan->_pageId + i] = kSpan;
                // _idSpanMap.set(kSpan->_pageId + i, kSpan);
            }

            return kSpan;
        }
    }

    // cout << "PageCache::NewSpan::SystemAlloc" << endl;

    // 3. 到达此位置说明此页数没有span,就需要向堆去申请了
    //  申请的应该是最大的span即128页(一页约定是8K)组成的span
    //  起始状态就是去向堆一次申请这个最大的
    // Span *bigSpan = new Span;

    Span *bigSpan = _spanPool.New();
    void *ptr = SystemAlloc(NPAGES - 1);
    // 得到的是指针(地址),需要转化为页号.地址= 页号<<13 => 页号=地址>>13
    bigSpan->_pageId = (PAGE_ID)ptr >> PAGE_SHIFT;
    // 个数为129-1=128
    bigSpan->_n = NPAGES - 1;
    // 将新来的整到哈希桶位置
    _spanLists[bigSpan->_n].PushFront(bigSpan);

    // 递归调用自己,来处理
    return NewSpan(k);
}

Span *PageCache::MapObjectToSpan(void *obj)
{
    // 1. 计算页号
    PAGE_ID pageId = ((PAGE_ID)obj >> PAGE_SHIFT);
    // 使用RAII的锁,只在这个函数作用域有效,出了这个函数就解锁了
    std::unique_lock<std::mutex> lock(_pageMutex);

    auto ret = _idSpanMap.find(pageId);
    if (ret == _idSpanMap.end())
    {
        // 只要是申请过,肯定能找到
        assert(false);
        return nullptr;
    }
    else
    {
        return ret->second;
    }

    // auto ret = (Span *)_idSpanMap.get(pageId);
    // assert(ret != nullptr);
    // return ret;
}
// 释放空闲span回到Pagecache，并合并相邻的span
void PageCache::ReleaseSpanToPageCache(Span *span)
{
    // cout<<"PageCache::ReleaseSpanToPageCache"<<endl;
    // >128页说明不是找pageCache要的,直接找堆要的
    if (span->_n > NPAGES - 1)
    {
        void *ptr = (void *)(span->_pageId << PAGE_SHIFT);
        // 需要计算这个span空间的大小,自然是页的个数*页的基本大小
        int size = (span->_n << PAGE_SHIFT);
        SystemFree(ptr,size);
        // delete span;
        _spanPool.Delete(span);
        return;
    }
    // 对span前的页，尝试进行合并，缓解内存碎片问题
    while (1)
    {
        PAGE_ID prevId = span->_pageId - 1;
        auto ret = _idSpanMap.find(prevId);
        //前面已经没有页号了停止
        if (ret == _idSpanMap.end())
        {
            break;
        }

        // auto ret = (Span *)_idSpanMap.get(prevId);
        // if (ret == nullptr)
        // {
        //     break;
        // }

        // 前面的span正在被使用
        // Span *prevSpan = ret;
        Span *prevSpan = ret->second;
        if (prevSpan->_isUsed == true)
        {
            break;
        }
        // 合并之后的页数已经超过128没法管理了
        if (prevSpan->_n + span->_n > NPAGES - 1)
        {
            break;
        }
        span->_pageId = prevSpan->_pageId;
        span->_n += prevSpan->_n;

        _spanLists[prevSpan->_n].Erase(prevSpan);

        // delete prevSpan;
        _spanPool.Delete(prevSpan);
    }
    // 对span后的页，尝试进行合并，缓解内存碎片问题
    while (1)
    {
        PAGE_ID nextId = span->_pageId + span->_n;
        auto ret = _idSpanMap.find(nextId);
        // 后面已经没有页号了停止
        if (ret == _idSpanMap.end())
        {
            break;
        }
        // auto ret = (Span *)_idSpanMap.get(nextId);
        // 后面的span正在被使用
        // Span *nextSpan = ret;

        Span* nextSpan=ret->second;
        if (nextSpan->_isUsed == true)
        {
            break;
        }
        // 合并之后的页数已经超过128没法管理了
        if (nextSpan->_n + span->_n > NPAGES - 1)
        {
            break;
        }
        span->_n += nextSpan->_n;

        _spanLists[nextSpan->_n].Erase(nextSpan);
        // delete nextSpan;
        _spanPool.Delete(nextSpan);
    }
    _spanLists[span->_n].PushFront(span);
    span->_isUsed = false;
    // 注意更新首尾页号和span*的映射关系
    _idSpanMap[span->_pageId] = span;
    _idSpanMap[span->_pageId + span->_n - 1] = span;

    // _idSpanMap.set(span->_pageId, span);
    // _idSpanMap.set(span->_pageId + span->_n - 1, span);
}