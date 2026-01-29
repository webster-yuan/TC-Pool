#pragma once

#include "Common.h"
using std::cin;
using std::cout;
using std::endl;

// 定长内存池
// 使用非类型模板参数
// template<int N>

template <class T>
class ObjectPool
{
public:
    T *New()
    {
        T *obj = nullptr;

        // 优先使用还回来的内存块,头删
        if (_freeList != nullptr)
        {
            void *next = *(void **)_freeList;
            obj = (T *)_freeList;
            _freeList = (char *)next;
        }

        else
        {
            // if(_memory==nullptr)
            if (_remainBytes < sizeof(T))
            {
                // 当剩余内存块不足以满足新的开辟申请时,重新开一块空间
                _remainBytes = 128 * 1024;
                // _memory = (char *)malloc(_remainBytes);
                _memory = (char *)SystemAlloc(_remainBytes >> 13);
                if (_memory == nullptr)
                {
                    throw std::bad_alloc();
                }
            }
            obj = (T *)_memory;
            // 切割空间的时候如果小于1字节大小,就开一字节
            int sizeOfT = sizeof(T) < sizeof(void *) ? sizeof(void *) : sizeof(T);
            _memory += sizeOfT;
            // 当大块空间用完之后,需要重新从系统中获取.所以需要添加属性,剩余空间的大小
            _remainBytes -= sizeOfT;
        }

        // 使用定位new显示调用T的构造函数初始化
        new (obj) T;

        return obj;
    }
    // 将还回来的内存块按照自由链表的方式管理
    void Delete(T *obj)
    {
        // 显示调用析构函数进行清理
        obj->~T();

        // if(_freeList == nullptr)
        // {
        //     _freeList=obj;
        //     // *(int*)obj = nullptr; // 类型强转为int*,得到的是前4个字节,然后*进行赋值
        //     *(void**)obj=nullptr; // 为了适应32位/64位系统,使用指针在不同平台的特性自由转换大小.
        // }

        // 使用头插的方式,可以实现O(1),还可以适应上述特殊情况

        *(void **)obj = _freeList;
        _freeList = (char *)obj;
    }

private:
    char *_memory = nullptr;   // 指向从系统开辟来的大块内存的头位置,通过 _memory+N的方式获取固定长度的内存
    char *_freeList = nullptr; // 内存块还回来的自由链表
    int _remainBytes = 0;      // 剩余空间的大小
};