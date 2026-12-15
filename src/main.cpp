/**
 * @file main.cpp
 * @brief Program obliczający przybliżoną wartość liczby PI metodą prostokątów ze środkiem przedziału z użyciem std::thread.
 */

#include <algorithm>
#include <chrono>
#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <limits>
#include <string>
#include <thread>
#include <vector>

/**
 * @brief Parsuje napis na dodatnią liczbę całkowitą typu uint64_t z pełną walidacją.
 *
 * @param str Napis wejściowy do sparsowania.
 * @param out Wynik parsowania w przypadku powodzenia.
 * @return true Jeśli napis reprezentuje poprawną dodatnią wartość uint64_t.
 * @return false Jeśli napis jest pusty, ujemny, zawiera niepoprawne znaki, wynosi 0 lub powoduje przepełnienie.
 */
bool parse_positive_u64(const std::string& str, uint64_t& out) {
    if (str.empty()) {
        return false;
    }

    for (char c : str) {
        if (c < '0' || c > '9') {
            return false;
        }
    }

    errno = 0;
    char* end_ptr = nullptr;
    const unsigned long long val = std::strtoull(str.c_str(), &end_ptr, 10);

    if (errno == ERANGE || end_ptr == str.c_str() || *end_ptr != '\0') {
        return false;
    }

    if (val == 0ULL || val > static_cast<unsigned long long>(std::numeric_limits<uint64_t>::max())) {
        return false;
    }

    out = static_cast<uint64_t>(val);
    return true;
}

/**
 * @brief Parsuje napis na dodatnią liczbę całkowitą typu int z pełną walidacją.
 *
 * @param str Napis wejściowy do sparsowania.
 * @param out Wynik parsowania w przypadku powodzenia.
 * @return true Jeśli napis reprezentuje poprawną dodatnią wartość int.
 * @return false Jeśli napis jest pusty, ujemny, zawiera niepoprawne znaki, wynosi 0 lub wykracza poza zakres int.
 */
bool parse_positive_int(const std::string& str, int& out) {
    if (str.empty()) {
        return false;
    }

    for (char c : str) {
        if (c < '0' || c > '9') {
            return false;
        }
    }

    errno = 0;
    char* end_ptr = nullptr;
    const long val = std::strtol(str.c_str(), &end_ptr, 10);

    if (errno == ERANGE || end_ptr == str.c_str() || *end_ptr != '\0') {
        return false;
    }

    if (val <= 0L || val > static_cast<long>(std::numeric_limits<int>::max())) {
        return false;
    }

    out = static_cast<int>(val);
    return true;
}

/**
 * @brief Wyświetla instrukcję użycia programu na standardowym wyjściu błędów.
 *
 * @param prog_name Nazwa programu (argv[0]).
 */
void print_usage(const char* prog_name) {
    std::cerr << "Uzycie: " << (prog_name ? prog_name : "program")
              << " <liczba_podprzedzialow> <liczba_watkow>\n"
              << "  <liczba_podprzedzialow> : dodatnia liczba calkowita (uint64_t > 0)\n"
              << "  <liczba_watkow>         : dodatnia liczba calkowita (int > 0)\n";
}

/**
 * @brief Główna funkcja programu realizująca walidację argumentów, obliczenia równoległe i pomiar czasu.
 *
 * @param argc Liczba argumentów wiersza poleceń.
 * @param argv Tablica argumentów wiersza poleceń.
 * @return 0 w przypadku powodzenia, wartość niezerowa w przypadku błędu argumentów.
 */
int main(int argc, char* argv[]) {
    if (argc != 3) {
        std::cerr << "Blad: wymagane sa dokladnie dwa argumenty.\n";
        print_usage(argc > 0 ? argv[0] : nullptr);
        return 1;
    }

    uint64_t num_intervals = 0;
    int requested_threads = 0;

    if (!parse_positive_u64(argv[1], num_intervals)) {
        std::cerr << "Blad: niepoprawna liczba podprzedzialow '" << argv[1]
                  << "'. Oczekiwano dodatniej liczby calkowitej (uint64_t).\n";
        print_usage(argv[0]);
        return 1;
    }

    if (!parse_positive_int(argv[2], requested_threads)) {
        std::cerr << "Blad: niepoprawna liczba watkow '" << argv[2]
                  << "'. Oczekiwano dodatniej liczby calkowitej (int).\n";
        print_usage(argv[0]);
        return 1;
    }

    // Jesli podprzedzialow jest mniej niz zadanych watkow, nie ma sensu tworzyc pustych watkow.
    const std::size_t active_threads = static_cast<std::size_t>(
        std::min<uint64_t>(num_intervals, static_cast<uint64_t>(requested_threads))
    );

    const double step = 1.0 / static_cast<double>(num_intervals);
    const uint64_t base_chunk = num_intervals / static_cast<uint64_t>(active_threads);
    const uint64_t remainder = num_intervals % static_cast<uint64_t>(active_threads);

    std::vector<double> partial_sums(active_threads, 0.0);
    std::vector<std::thread> threads;
    threads.reserve(active_threads);

    const auto start_time = std::chrono::steady_clock::now();

    for (std::size_t t = 0; t < active_threads; ++t) {
        const uint64_t t_u64 = static_cast<uint64_t>(t);
        const uint64_t start_idx = t_u64 * base_chunk + std::min<uint64_t>(t_u64, remainder);
        const uint64_t chunk_size = base_chunk + (t_u64 < remainder ? 1ULL : 0ULL);
        const uint64_t end_idx = start_idx + chunk_size;

        threads.emplace_back([start_idx, end_idx, step, &partial_sums, t]() {
            double local_sum = 0.0;
            for (uint64_t i = start_idx; i < end_idx; ++i) {
                const double x = (static_cast<double>(i) + 0.5) * step;
                local_sum += 4.0 / (1.0 + x * x);
            }
            partial_sums[t] = local_sum * step;
        });
    }

    for (std::thread& th : threads) {
        if (th.joinable()) {
            th.join();
        }
    }

    const auto end_time = std::chrono::steady_clock::now();

    double pi_approx = 0.0;
    for (double val : partial_sums) {
        pi_approx += val;
    }

    const std::chrono::duration<double> elapsed_seconds = end_time - start_time;

    std::cout << std::setprecision(15)
              << "Przyblizona wartosc PI: " << pi_approx << "\n"
              << "Uzyta liczba watkow:    " << active_threads << "\n"
              << "Liczba podprzedzialow:  " << num_intervals << "\n"
              << std::setprecision(6) << std::fixed
              << "Czas obliczen (s):      " << elapsed_seconds.count() << "\n";

    return 0;
}