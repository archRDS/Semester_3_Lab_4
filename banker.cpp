#include "banker.h"

#include "input.h"

#include <iostream>
#include <string>
#include <utility>
#include <vector>

namespace {
using Resources = std::vector<int>;
using ResourceTable = std::vector<Resources>;

struct BankState {
    Resources available;
    ResourceTable allocation;
    ResourceTable need;
};

constexpr int maxUnits = 1000000;

bool fits(const Resources& required, const Resources& available)
{
    for (std::size_t i = 0; i < required.size(); ++i) {
        if (required[i] > available[i]) {
            return false;
        }
    }
    return true;
}

BankState makeState(Resources available, ResourceTable allocation, ResourceTable maximum)
{
    for (std::size_t process = 0; process < allocation.size(); ++process) {
        for (std::size_t resource = 0; resource < available.size(); ++resource) {
            maximum[process][resource] -= allocation[process][resource];
        }
    }
    return {std::move(available), std::move(allocation), std::move(maximum)};
}

BankState makeExample()
{
    return makeState({3, 3, 2},
                     {{0, 1, 0}, {2, 0, 0}, {3, 0, 2}, {2, 1, 1}, {0, 0, 2}},
                     {{7, 5, 3}, {3, 2, 2}, {9, 0, 2}, {2, 2, 2}, {4, 3, 3}});
}

BankState readState()
{
    const int processCount = readInt("Количество процессов: ", 1, 100);
    const int resourceCount = readInt("Количество типов ресурсов: ", 1, 20);
    auto available = readInts("Свободные ресурсы (Available): ", resourceCount, maxUnits);
    ResourceTable allocation(processCount);
    ResourceTable maximum(processCount);

    for (int i = 0; i < processCount; ++i) {
        std::cout << "\nПроцесс P" << i << '\n';
        allocation[i] = readInts("Выделено (Allocation): ", resourceCount, maxUnits);
        while (true) {
            maximum[i] = readInts("Максимум (Max): ", resourceCount, maxUnits);
            if (fits(allocation[i], maximum[i])) {
                break;
            }
            std::cout << "Максимум для каждого ресурса должен быть не меньше выделенного.\n";
        }
    }
    return makeState(std::move(available), std::move(allocation), std::move(maximum));
}

std::vector<std::size_t> findSafeSequence(const BankState& state)
{
    Resources work = state.available;
    std::vector<bool> finished(state.allocation.size(), false);
    std::vector<std::size_t> sequence;

    while (sequence.size() < finished.size()) {
        bool progress = false;
        for (std::size_t process = 0; process < finished.size(); ++process) {
            if (finished[process] || !fits(state.need[process], work)) {
                continue;
            }

            // При условном завершении процесс возвращает уже выделенные ресурсы.
            for (std::size_t resource = 0; resource < work.size(); ++resource) {
                work[resource] += state.allocation[process][resource];
            }
            finished[process] = true;
            sequence.push_back(process);
            progress = true;
        }
        if (!progress) {
            break;
        }
    }
    return sequence;
}

void printResources(const Resources& values)
{
    for (int value : values) {
        std::cout << ' ' << value;
    }
}

void printState(const BankState& state)
{
    std::cout << "\nAvailable:";
    printResources(state.available);
    std::cout << "\nПроцесс | Allocation | Need\n";
    for (std::size_t process = 0; process < state.allocation.size(); ++process) {
        std::cout << 'P' << process << " |";
        printResources(state.allocation[process]);
        std::cout << " |";
        printResources(state.need[process]);
        std::cout << '\n';
    }

    const auto sequence = findSafeSequence(state);
    if (sequence.size() != state.allocation.size()) {
        std::cout << "Состояние небезопасное. Безопасной последовательности нет.\n";
        return;
    }

    std::cout << "Безопасная последовательность: P" << sequence.front();
    for (std::size_t i = 1; i < sequence.size(); ++i) {
        std::cout << " -> P" << sequence[i];
    }
    std::cout << '\n';
}

void handleRequest(BankState& state, std::size_t process, const Resources& request)
{
    if (!fits(request, state.need[process])) {
        std::cout << "Запрос отклонён: превышена оставшаяся потребность процесса.\n";
        return;
    }
    if (!fits(request, state.available)) {
        std::cout << "Процесс должен ждать: свободных ресурсов недостаточно.\n";
        return;
    }

    // Пробуем выдать ресурсы на копии состояния.
    BankState trial = state;
    for (std::size_t resource = 0; resource < request.size(); ++resource) {
        trial.available[resource] -= request[resource];
        trial.allocation[process][resource] += request[resource];
        trial.need[process][resource] -= request[resource];
    }

    if (findSafeSequence(trial).size() != trial.allocation.size()) {
        std::cout << "Запрос отклонён: выдача приведёт к небезопасному состоянию.\n";
        return;
    }

    state = std::move(trial);
    std::cout << "Запрос удовлетворён.\n";
}
}

void runBankerTask()
{
    std::cout << "\nАлгоритм банкира\n"
              << "1. Готовый пример (5 процессов, 3 типа ресурсов)\n"
              << "2. Ввести данные вручную\n";
    const int mode = readInt("Режим: ", 1, 2);
    BankState state = mode == 1 ? makeExample() : readState();

    while (true) {
        printState(state);
        std::cout << "\n1. Запросить ресурсы\n"
                  << "0. Вернуться в главное меню\n";
        if (readInt("Действие: ", 0, 1) == 0) {
            return;
        }

        const int lastProcess = static_cast<int>(state.allocation.size()) - 1;
        const int process = readInt("Номер процесса (без P): ", 0, lastProcess);
        const auto request = readInts("Запрос (Request): ", state.available.size(), maxUnits);
        handleRequest(state, process, request);
    }
}
