#pragma once

#include "Common.h"
#include "ThreadCache.h"
#include "PageCache.h"
#include"ObjectPool.h"

static void *ConcurrentAlloc(int size)
{
    // 如果申请的内存大小已经超过256KB,那么直接到pageCache中申请即可
    if (size > MAX_BYTES)
    {
        // 1. 首先要进行对齐,找到对齐数字,以页为单位对齐
        int alignSize = SizeClass::RoundUp(size);
        // 2. 向PageCache申请内存,需要页,先做下内存大小到需要页数的转化
        int kpage = alignSize >> PAGE_SHIFT;
        PageCache::getInstance()->Lock();
        Span *span = PageCache::getInstance()->NewSpan(kpage);
        span->_objSize = size;//在申请的时候就记录好,管你是多少,记录的都是对齐之后的大小
        PageCache::getInstance()->UnLock();
        void *ptr = (void *)(span->_pageId << PAGE_SHIFT);
        return ptr;
    }
    else
    {
        // 通过TLS 每个线程无锁的获取自己的专属的ThreadCache对象
        if (pTLSThreadCache == nullptr)
        {
            // pTLSThreadCache = new ThreadCache;
            static ObjectPool<ThreadCache> tcPool;
            pTLSThreadCache=tcPool.New();
        }
        // cout << pthread_self() << ":" << pTLSThreadCache << endl;
        return pTLSThreadCache->Allocate(size);
    }
}

static void ConcurrentFree(void *ptr)
{
    Span *span = PageCache::getInstance()->MapObjectToSpan(ptr);
    // 这个size是有必要的,需要判断是从三层缓存要的,还是从堆直接要的
    int size =span->_objSize;
    // cout<<"ConcurrentFree"<<endl;

    if (size > MAX_BYTES)
    {
        PageCache::getInstance()->Lock();
        PageCache::getInstance()->ReleaseSpanToPageCache(span);
        PageCache::getInstance()->UnLock();
    }
    else
    {
        assert(pTLSThreadCache);
        pTLSThreadCache->Deallocate(ptr, size);
    }
}
