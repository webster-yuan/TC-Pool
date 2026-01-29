#include <iostream>
#include <pthread.h>
#include <unistd.h>
using namespace std;

// __thread int iVar = 100;
int iVar = 100;

void *Thread1(void *arg)
{
    iVar += 200;
    cout << "Thead1 Val : " << iVar << endl;
    return nullptr;
}
void *Thread2(void *arg)
{
    iVar += 400;
    sleep(1);
    cout << "Thead2 Val : " << iVar << endl;
    return nullptr;
}
int main()
{
    pthread_t pid1, pid2;
    pthread_create(&pid1, nullptr, Thread1, nullptr);
    pthread_create(&pid2, nullptr, Thread2, nullptr);

    pthread_join(pid1, nullptr);
    pthread_join(pid2, nullptr);

    return 0;
}