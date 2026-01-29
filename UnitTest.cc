#include "ObjectPool.h"
#include <vector>
#include <ctime>
#include "ConcurrentAlloc.h"
#include"CentralCache.h"
#include"PageCache.h"
#include"ThreadCache.h"

struct TreeNode
{
    int _val;
    TreeNode *_left;
    TreeNode *_right;
    TreeNode()
        : _val(0), _left(nullptr), _right(nullptr)
    {
    }
};

void TestObjectPool()
{
    // 申请释放的轮次
    const int Rounds = 5;
    // 每轮申请释放多少次
    const int N = 100000;

    int begin1 = clock();
    std::vector<TreeNode *> v1;
    v1.reserve(N);
    for (int j = 0; j < Rounds; ++j)
    {
        for (int i = 0; i < N; ++i)
        {
            v1.push_back(new TreeNode);
        }
        for (int i = 0; i < N; ++i)
        {
            delete v1[i];
        }
        v1.clear();
    }
    int end1 = clock();
    std::cout << "new cost time:" << end1 - begin1 << std::endl;

    ObjectPool<TreeNode> TNPool;
    int begin2 = clock();
    std::vector<TreeNode *> v2;
    v2.reserve(N);
    for (int j = 0; j < Rounds; ++j)
    {
        for (int i = 0; i < N; ++i)
        {
            v2.push_back(TNPool.New());
        }
        for (int i = 0; i < 100000; ++i)
        {
            TNPool.Delete(v2[i]);
        }
        v2.clear();
    }
    int end2 = clock();

    std::cout << "object pool cost time:" << end2 - begin2 << std::endl;
}

// for test
void *Alloc1(void *args)
{
    for (int i = 0; i < 5; ++i)
    {
        void *ptr = ConcurrentAlloc(6);
    }
    return nullptr;
}

void *Alloc2(void *args)
{
    for (int i = 0; i < 5; ++i)
    {
        void *ptr = ConcurrentAlloc(7);
    }
    return nullptr;
}

void TLSTest()
{
    pthread_t pid1, pid2;
    pthread_create(&pid1, NULL, Alloc1, NULL);
    pthread_join(pid1, NULL);

    pthread_create(&pid2, NULL, Alloc2, NULL);
    pthread_join(pid2, NULL);
}
void TestConcurrentAlloc1()
{
	void* p1 = ConcurrentAlloc(6);
	void* p2 = ConcurrentAlloc(8);
	void* p3 = ConcurrentAlloc(1);
	void* p4 = ConcurrentAlloc(7);
	void* p5 = ConcurrentAlloc(8);
	void* p6 = ConcurrentAlloc(8);
	void* p7 = ConcurrentAlloc(8);


	cout << p1 << endl;
	cout << p2 << endl;
	cout << p3 << endl;
	cout << p4 << endl;
	cout << p5 << endl;

	ConcurrentFree(p1);
	ConcurrentFree(p2);
	ConcurrentFree(p3);
	ConcurrentFree(p4);
	ConcurrentFree(p5);
	ConcurrentFree(p6);
	ConcurrentFree(p7);
}

void TestConcurrentAlloc2()
{
	for (int i = 0; i < 1024; ++i)
	{
		void* p1 = ConcurrentAlloc(6);
		cout << p1 << endl;
	}

	void* p2 = ConcurrentAlloc(8);
	cout << p2 << endl;
}


void MultiThreadAlloc1()
{
	std::vector<void*> v;
	for (int i = 0; i < 7; ++i)
	{
		void* ptr = ConcurrentAlloc(16);
		v.push_back(ptr);
	}

	for (auto e : v)
	{
		ConcurrentFree(e);
	}
}
int main()
{
    // std::cout << "hello world" << std::endl;
    // TestObjectPool();
    // TLSTest();
    TestConcurrentAlloc1();
    // MultiThreadAlloc1();
    return 0;
}