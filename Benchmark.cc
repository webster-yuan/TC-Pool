#include "ConcurrentAlloc.h"

// ntimes 一轮申请和释放内存的次数
// rounds 轮次
void BenchmarkMalloc(int ntimes, int nworks, int rounds)
{
    std::vector<std::thread> vthread(nworks);
    std::atomic<int> malloc_costtime (0);
    std::atomic<int> free_costtime(0);

    for (int k = 0; k < nworks; ++k)
    {
        vthread[k] = std::thread([&, k]()
                                 {
			std::vector<void*> v;
			v.reserve(ntimes);

			for (int j = 0; j < rounds; ++j)
			{
				int begin1 = clock();
				for (int i = 0; i < ntimes; i++)
				{
					//v.push_back(malloc(16));
					v.push_back(malloc((16 + i) % 8192 + 1));
				}
				int end1 = clock();

				int begin2 = clock();
				for (int i = 0; i < ntimes; i++)
				{
					free(v[i]);
				}
				int end2 = clock();
				v.clear();

				malloc_costtime += (end1 - begin1);
				free_costtime += (end2 - begin2);
			} });
    }

    for (auto &t : vthread)
    {
        t.join();
    }

    printf("%u个线程并发执行%u轮次，每轮次malloc %u次: 花费：%u ms\n",
           nworks, rounds, ntimes, malloc_costtime.load());

    printf("%u个线程并发执行%u轮次，每轮次free %u次: 花费：%u ms\n",
           nworks, rounds, ntimes, free_costtime.load());

    printf("%u个线程并发malloc&free %u次，总计花费：%u ms\n",
           nworks, nworks * rounds * ntimes, (int)(malloc_costtime + free_costtime));
}

// 单轮次申请释放次数 线程数 轮次
void BenchmarkConcurrentMalloc(int ntimes, int nworks, int rounds)
{
    std::vector<std::thread> vthread(nworks);
    std::atomic<int> malloc_costtime(0);
    std::atomic<int> free_costtime(0);

    for (int k = 0; k < nworks; ++k)
    {
        vthread[k] = std::thread([&]()
                                 {
			std::vector<void*> v;
			v.reserve(ntimes);

			for (int j = 0; j < rounds; ++j)
			{
				int begin1 = clock();
				for (int i = 0; i < ntimes; i++)
				{
					//v.push_back(ConcurrentAlloc(16));
					v.push_back(ConcurrentAlloc((16 + i) % 8192 + 1));
				}
				int end1 = clock();

				int begin2 = clock();
				for (int i = 0; i < ntimes; i++)
				{
					ConcurrentFree(v[i]);
				}
				int end2 = clock();
				v.clear();

				malloc_costtime += (end1 - begin1);
				free_costtime += (end2 - begin2);
			} });
    }

    for (auto &t : vthread)
    {
        t.join();
    }

    printf("%u个线程并发执行%u轮次，每轮次concurrent alloc %u次: 花费：%u ms\n",
           nworks, rounds, ntimes, malloc_costtime.load());

    printf("%u个线程并发执行%u轮次，每轮次concurrent dealloc %u次: 花费：%u ms\n",
           nworks, rounds, ntimes, free_costtime.load());

    printf("%u个线程并发concurrent alloc&dealloc %u次，总计花费：%u ms\n",
           nworks, nworks * rounds * ntimes, (int)(malloc_costtime + free_costtime));
}

int main()
{
    int n = 10000;
    cout << "==========================================================" << endl;
    BenchmarkConcurrentMalloc(n, 4, 10);
    cout << endl
         << endl;

    BenchmarkMalloc(n, 4, 10);
    cout << "==========================================================" << endl;

    return 0;
}