#include "race.h"

#include "input.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <barrier>
#include <chrono>
#include <condition_variable>
#include <iomanip>
#include <iostream>
#include <latch>
#include <mutex>
#include <random>
#include <semaphore>
#include <string>
#include <thread>
#include <vector>

namespace {
class SemaphoreLock {
public:
    void lock() { semaphore.acquire(); }
    void unlock() { semaphore.release(); }

private:
    std::binary_semaphore semaphore{1};
};

class SpinLock {
public:
    void lock()
    {
        while (busy.test_and_set(std::memory_order_acquire)) {}
    }

    void unlock() { busy.clear(std::memory_order_release); }

private:
    std::atomic_flag busy = ATOMIC_FLAG_INIT;
};

class SpinWaitLock {
public:
    void lock()
    {
        unsigned attempts = 0;
        while (busy.test_and_set(std::memory_order_acquire)) {
            if (++attempts >= 16) {
                std::this_thread::yield();
            }
        }
    }

    void unlock() { busy.clear(std::memory_order_release); }

private:
    std::atomic_flag busy = ATOMIC_FLAG_INIT;
};

class Monitor {
public:
    void lock()
    {
        std::unique_lock lock(mutex);
        ready.wait(lock, [this] { return !occupied; });
        occupied = true;
    }

    void unlock()
    {
        {
            std::lock_guard lock(mutex);
            occupied = false;
        }
        ready.notify_one();
    }

private:
    std::mutex mutex;
    std::condition_variable ready;
    bool occupied = false;
};

struct RaceResult {
    std::string track;
    int winner = 0;
    double milliseconds = 0;
};

template<class WriteSymbol, class EndRound>
RaceResult runRace(int threadCount, int symbolCount, unsigned int seed,
                   WriteSymbol writeSymbol, EndRound endRound)
{
    RaceResult result;
    result.track.resize(static_cast<std::size_t>(threadCount) * symbolCount);
    std::atomic<int> winner{0};
    std::latch start(1);
    bool cancelled = false;
    std::vector<std::jthread> threads;
    threads.reserve(threadCount);

    const auto begin = std::chrono::steady_clock::now();
    try {
        for (int id = 1; id <= threadCount; ++id) {
            threads.emplace_back([&, id] {
                start.wait();
                if (cancelled) {
                    return;
                }

                std::mt19937 generator(seed + id);
                std::uniform_int_distribution<int> ascii(33, 126);
                for (int i = 0; i < symbolCount; ++i) {
                    const char symbol = static_cast<char>(ascii(generator));
                    writeSymbol(result.track, symbol);

                    if (i == symbolCount - 1) {
                        int noWinner = 0;
                        winner.compare_exchange_strong(noWinner, id, std::memory_order_relaxed);
                    }
                    endRound();
                }
            });
        }
    } catch (...) {
        // Уже созданные потоки должны выйти без входа в барьер.
        cancelled = true;
        start.count_down();
        throw;
    }

    start.count_down();
    for (auto& thread : threads) {
        thread.join();
    }
    const auto elapsed = std::chrono::steady_clock::now() - begin;
    result.milliseconds = std::chrono::duration<double, std::milli>(elapsed).count();
    result.winner = winner.load(std::memory_order_relaxed);
    return result;
}

template<class Lock>
RaceResult runLockedRace(int threadCount, int symbolCount, unsigned int seed)
{
    Lock lock;
    std::size_t next = 0;
    return runRace(threadCount, symbolCount, seed, [&](std::string& track, char symbol) {
        std::lock_guard guard(lock);
        track[next++] = symbol;
    }, [] {});
}

RaceResult runBarrierRace(int threadCount, int symbolCount, unsigned int seed)
{
    std::barrier round(threadCount);
    std::atomic<std::size_t> next{0};
    return runRace(threadCount, symbolCount, seed, [&](std::string& track, char symbol) {
        // Атомарный индекс даёт каждому потоку свою ячейку в этом раунде.
        const std::size_t position = next.fetch_add(1, std::memory_order_relaxed);
        track[position] = symbol;
    }, [&] { round.arrive_and_wait(); });
}
}

void runRaceTask()
{
    const int threadCount = readInt("Количество потоков: ", 1, 64);
    const int symbolCount = readInt("Количество символов на поток: ", 1, 10000);

    struct Method {
        const char* name;
        RaceResult (*run)(int, int, unsigned int);
    };
    const Method methods[] = {
        {"Mutex", runLockedRace<std::mutex>},
        {"Semaphore", runLockedRace<SemaphoreLock>},
        {"Barrier", runBarrierRace},
        {"SpinLock", runLockedRace<SpinLock>},
        {"SpinWait", runLockedRace<SpinWaitLock>},
        {"Monitor", runLockedRace<Monitor>}
    };

    constexpr int repetitions = 5;
    const unsigned int seed = std::random_device{}();
    std::cout << "\nДля каждого способа: 1 разогревочный запуск, затем " << repetitions << " замеров.\n"
              << "Время включает создание и завершение потоков.\n"
              << "Barrier синхронизирует раунды, запись использует атомарный индекс.\n"
              << std::left << std::setw(13) << "Примитив" << "  Мин., мс   Медиана, мс\n";

    for (const auto& method : methods) {
        method.run(threadCount, symbolCount, seed);
        RaceResult result;
        std::array<double, repetitions> times{};
        for (int i = 0; i < repetitions; ++i) {
            result = method.run(threadCount, symbolCount, seed + i);
            times[i] = result.milliseconds;
        }
        std::sort(times.begin(), times.end());

        std::cout << std::left << std::setw(13) << method.name
                  << std::right << std::fixed << std::setprecision(3)
                  << std::setw(11) << times.front() << std::setw(14) << times[repetitions / 2] << '\n'
                  << "  Последний забег: победил поток " << result.winner
                  << ", символов: " << result.track.size() << "\n  "
                  << result.track.substr(0, 80) << (result.track.size() > 80 ? "..." : "") << '\n';
    }
}
