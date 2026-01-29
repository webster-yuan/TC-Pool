#pragma once

#include "Common.h"

class ThreadCache
{
public:
    void *Allocate(int size);
    void Deallocate(void* _ptr,int size);
    // 从中心缓存中获取对象
	void* FetchFromCentralCache(int index, int size);

    // 释放对象时，链表过长时，回收内存回到中心缓存
	void ListTooLong(FreeList& list, int size);
    
private:
    FreeList _freeList[NFREELIST];
};

// static修饰,表示只在当前文件有效
// 避免在链接的时候,每个obj文件都有一份pTLSThreadCache导致重名而链接错误
// 针对全局变量考虑避免出现同名的重复定义的情况出现,在编译器尝试将多个.cc文件连接起来时
// 发现两个同名的全局变量出现,导致重定义,导致连接错误.
static __thread ThreadCache* pTLSThreadCache = nullptr;