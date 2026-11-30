#include "banker.h"
#include "films.h"
#include "input.h"
#include "race.h"

#include <exception>
#include <iostream>

int main()
{
    while (true) {
        std::cout << "\nЛабораторная работа №4. Многопоточность\n"
                  << "1. Гонка потоков\n"
                  << "2. Поиск фильмов по режиссёру (вариант 24)\n"
                  << "3. Алгоритм банкира (вариант 1)\n"
                  << "0. Выход\n";

        try {
            switch (readInt("Выберите задание: ", 0, 3)) {
                case 1: runRaceTask(); break;
                case 2: runFilmsTask(); break;
                case 3: runBankerTask(); break;
                case 0: return 0;
            }
        } catch (const InputClosed&) {
            return 0;
        } catch (const std::exception& error) {
            std::cerr << "Ошибка выполнения: " << error.what() << '\n';
        }
    }
}
