#include <benchmark/benchmark.h>
#define LOGGER_NO_DEMO_MAIN
#include "../src/logger.cpp"

static void SizeSnapshot(benchmark::State& state) {
    ThreadSafeList<int> items;
    items.push_back(1);
    for (auto _ : state) benchmark::DoNotOptimize(items.size());
}

static void PushPop(benchmark::State& state) {
    ThreadSafeList<int> items;
    for (auto _ : state) {
        items.push_back(1);
        items.pop_front();
    }
}

static void RepeatedLog(benchmark::State& state) {
#ifdef _WIN32
    Logger logger("NUL");
#else
    Logger logger("/dev/null");
#endif
    for (auto _ : state) logger.log(LOG_LEVEL_INFO, "Session", "Heartbeat");
}

BENCHMARK(SizeSnapshot);
BENCHMARK(PushPop);
BENCHMARK(RepeatedLog);
BENCHMARK_MAIN();
