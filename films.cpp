#include "films.h"

#include "input.h"

#include <algorithm>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace {
struct Film {
    std::string title;
    int year;
    std::string genre;
    std::vector<std::string> directors;
};

using FilmIndices = std::vector<std::size_t>;
using Clock = std::chrono::steady_clock;
using Milliseconds = std::chrono::duration<double, std::milli>;

std::vector<Film> readFilms(int count)
{
    std::vector<Film> films;
    films.reserve(count);

    for (int i = 0; i < count; ++i) {
        std::cout << "\nФильм " << i + 1 << '\n';
        Film film;
        film.title = readText("Название: ");
        film.year = readInt("Год выпуска: ", 1, 9999);
        film.genre = readText("Жанр: ");
        const int directors = readInt("Количество режиссёров: ", 1, 100);
        for (int j = 0; j < directors; ++j) {
            film.directors.push_back(readText("Имя режиссёра: "));
        }
        films.push_back(std::move(film));
    }
    return films;
}

std::vector<Film> makeExample(int count)
{
    const std::vector<Film> examples = {
        {"Интерстеллар", 2014, "фантастика", {"Кристофер Нолан"}},
        {"Игрушечная история 2", 1999, "мультфильм", {"Джон Лассетер", "Эш Брэннон", "Ли Анкрич"}},
        {"Унесённые призраками", 2001, "мультфильм", {"Хаяо Миядзаки"}},
        {"Оппенгеймер", 2023, "драма", {"Кристофер Нолан"}},
        {"Тайна Коко", 2017, "мультфильм", {"Ли Анкрич", "Эдриан Молина"}},
        {"Дюна", 2021, "фантастика", {"Дени Вильнёв"}}
    };

    std::vector<Film> films;
    films.reserve(count);
    for (int i = 0; i < count; ++i) {
        films.push_back(examples[i % examples.size()]);
    }
    return films;
}

void findFilms(const std::vector<Film>& films, const std::string& director,
               std::size_t begin, std::size_t end, FilmIndices& matches)
{
    for (std::size_t i = begin; i < end; ++i) {
        const auto& directors = films[i].directors;
        if (std::find(directors.begin(), directors.end(), director) != directors.end()) {
            matches.push_back(i);
        }
    }
}

FilmIndices findFilmsParallel(const std::vector<Film>& films, const std::string& director,
                              std::size_t threadCount)
{
    std::vector<FilmIndices> parts(threadCount);
    {
        std::vector<std::jthread> threads;
        threads.reserve(threadCount);
        std::size_t begin = 0;
        for (std::size_t i = 0; i < threadCount; ++i) {
            const std::size_t length = films.size() / threadCount + (i < films.size() % threadCount);
            const std::size_t end = begin + length;
            parts[i].reserve(length);
            threads.emplace_back([&, i, begin, end] {
                findFilms(films, director, begin, end, parts[i]);
            });
            begin = end;
        }
    } // Все потоки завершаются до объединения результатов.

    FilmIndices matches;
    matches.reserve(films.size());
    for (const auto& part : parts) {
        matches.insert(matches.end(), part.begin(), part.end());
    }
    return matches;
}
}

void runFilmsTask()
{
    std::cout << "\nПоиск фильмов по режиссёру\n"
              << "1. Готовый набор (6 фильмов, при необходимости повторяются)\n"
              << "2. Ввести фильмы вручную\n";
    const int mode = readInt("Режим: ", 1, 2);
    const int count = readInt("Количество фильмов: ", 1, 1000000);
    const int threadCount = readInt("Количество потоков: ", 1, 256);
    const auto films = mode == 1 ? makeExample(count) : readFilms(count);

    if (mode == 1) {
        std::cout << "Для примера можно ввести «Кристофер Нолан» или «Ли Анкрич».\n";
    }
    const std::string director = readText("Имя режиссёра (точное совпадение): ");

    const auto sequentialStart = Clock::now();
    FilmIndices sequential;
    sequential.reserve(films.size());
    findFilms(films, director, 0, films.size(), sequential);
    const Milliseconds sequentialTime = Clock::now() - sequentialStart;

    const auto parallelStart = Clock::now();
    const auto parallel = findFilmsParallel(films, director, threadCount);
    const Milliseconds parallelTime = Clock::now() - parallelStart;

    std::cout << std::fixed << std::setprecision(6)
              << "\nПоследовательный поиск: " << sequentialTime.count() << " мс\n"
              << "Параллельный поиск (" << threadCount << " потоков): "
              << parallelTime.count() << " мс\n"
              << "Результаты поиска: " << (sequential == parallel ? "совпадают" : "различаются")
              << '\n'
              << "Найдено фильмов: " << parallel.size() << '\n';

    for (const auto index : parallel) {
        const Film& film = films[index];
        std::cout << film.title << " (" << film.year << "), " << film.genre << ". Режиссёры: "
                  << film.directors.front();
        for (std::size_t i = 1; i < film.directors.size(); ++i) {
            std::cout << ", " << film.directors[i];
        }
        std::cout << '\n';
    }
}
