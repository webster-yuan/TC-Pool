#include<iostream>
#include <unistd.h>
#include <sys/mman.h>

inline static void SystemFree(void* ptr, size_t size)
{
#ifdef _WIN32
    VirtualFree(ptr, 0, MEM_RELEASE);
#else
    munmap(ptr, size);
#endif
}

int main() {
    size_t size = sizeof(int);
    int* ptr = (int*)malloc(size);
    *ptr = 10;
    printf("Before freeing: %d\n", *ptr);

    SystemFree(ptr, size);

    printf("After freeing: %d\n", *ptr);  // This should print garbage or crash

    return 0;
}
