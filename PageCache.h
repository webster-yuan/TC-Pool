#pragma once
#include "Common.h"
#include"ObjectPool.h"
#include"PageMap.h"

class PageCache
{
public:
    static PageCache *getInstance()
    {
        return &_sInst;
    }
    // 获取一个K页的span
    Span *NewSpan(int k);
    void Lock()
    {
        _pageMutex.lock();
    }
    void UnLock()
    {
        _pageMutex.unlock();
    }
    // 传来一个内存的起始地址,告诉你属于哪个span
    Span *MapObjectToSpan(void *obj);

    // 释放空闲span回到Pagecache，并合并相邻的span
    void ReleaseSpanToPageCache(Span *span);

private:
    SpanList _spanLists[NPAGES];
    std::mutex _pageMutex;
    std::unordered_map<PAGE_ID, Span *> _idSpanMap;
	// TCMalloc_PageMap1<32 - PAGE_SHIFT> _idSpanMap;//基数树优化

    ObjectPool<Span> _spanPool;
    
    PageCache()
    {
    }
    PageCache(const PageCache &) = delete;

    static PageCache _sInst;
};