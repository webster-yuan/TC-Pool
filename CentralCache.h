#pragma once

#include "Common.h"
class CentralCache
{
public:
    static CentralCache *getInstance()
    {
        return &_sInst;
    }
    // 从中心缓存获取一定数量的对象给thread cache
    int FetchRangeObj(void *&start, void *&end, int batchNum, int size);
    // 获取一个非空的span
    Span *GetOneSpan(SpanList &list, int size);
    
	// 将一定数量的对象释放到span跨度
	void ReleaseListToSpans(void* start, int byte_size);
private:
    CentralCache()
    {
    }
    CentralCache(const CentralCache &c) = delete;
    static CentralCache _sInst;

private:
    SpanList _spanLists[NFREELIST];
};