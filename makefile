.PHONY: all clean

all: UnitTest.exe Benchmark.exe

UnitTest.exe: UnitTest.o ThreadCache.o CentralCache.o PageCache.o
	g++ -g -o $@ $^ -lpthread 

Benchmark.exe: Benchmark.o ThreadCache.o CentralCache.o PageCache.o
	g++ -g -o $@ $^ -lpthread

UnitTest.o: UnitTest.cc ThreadCache.h CentralCache.h PageCache.h
	g++ -g -c -o $@ $<

Benchmark.o: Benchmark.cc ThreadCache.h CentralCache.h PageCache.h
	g++ -g -c -o $@ $<

ThreadCache.o: ThreadCache.cc ThreadCache.h CentralCache.h
	g++ -g -c -o $@ $<

CentralCache.o: CentralCache.cc CentralCache.h PageCache.h
	g++ -g -c -o $@ $<

PageCache.o: PageCache.cc PageCache.h
	g++ -g -c -o $@ $<

clean:
	del /f /q *.o UnitTest.exe Benchmark.exe 2>nul || exit 0
