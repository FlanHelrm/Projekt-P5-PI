/**
 * @file main.cpp
 * @brief Program obliczajacy przyblizona wartosc liczby PI metoda prostokatow ze srodkiem przedzialu z uzyciem thread w trybie wsadowym i interaktywnym.
 */

#include <algorithm> // min - wybieranie mniejszej z dwoch liczb
#include <chrono>    // steady_clock - stoper do pomiaru czasu
#include <cerrno>    // errno, ERANGE - wykrywanie przepelnienia przy konwersji liczb
#include <cstdint>   // uint64_t - duza liczba calkowita (miesci 3 mld i wiecej)
#include <cstdlib>   // strtoull, strtol - zamiana tekstu na liczbe
#include <iomanip>   // setprecision, fixed - formatowanie wynikow
#include <iostream>  // cout, cerr, cin - obsluga konsoli
#include <limits>    // numeric_limits - maksymalne wartosci typow
#include <string>    // string, getline - obsluga tekstu
#include <thread>    // thread - tworzenie watkow procesora
#include <vector>    // vector - dynamiczne tablice na watki i wyniki

using namespace std;

/**
 * @brief Usuwa koncowy znak powrotu karetki ('\r') z wiersza wejsciowego.
 *
 * @param line Wiersz wejsciowy do oczyszczenia.
 */
void strip_trailing_cr(string &line)
{
    // Usuwa znak '\r' z konca linii Windows ('\r\n'), zeby porownania tekstow dzialaly poprawnie
    if (!line.empty() && line.back() == '\r')
    {
        line.pop_back();
    }
}

/**
 * @brief Parsuje napis na dodatnia liczbe calkowita typu uint64_t z pelna walidacja.
 *
 * @param str Napis wejsciowy do sparsowania.
 * @param out Wynik parsowania w przypadku powodzenia.
 * @return true Jesli napis reprezentuje poprawna dodatnia wartosc uint64_t.
 * @return false Jesli napis jest pusty, ujemny, zawiera niepoprawne znaki, wynosi 0 lub powoduje przepelnienie.
 */
bool parse_positive_u64(const string &str, uint64_t &out)
{
    // Odrzuca pusty napis
    if (str.empty())
    {
        return false;
    }

    // Weryfikuje, czy kazdy znak jest cyfra od '0' do '9' (brak minusow, liter i spacji)
    for (char c : str)
    {
        if (c < '0' || c > '9')
        {
            return false;
        }
    }

    // Zeruje flage bledu i zamienia napis na liczbe w systemie dziesietnym (10)
    errno = 0;
    char *end_ptr = nullptr;
    const unsigned long long val = strtoull(str.c_str(), &end_ptr, 10);

    // Wychwytuje przepelnienie zakresu oraz dodatkowe znaki na koncu napisu
    if (errno == ERANGE || end_ptr == str.c_str() || *end_ptr != '\0')
    {
        return false;
    }

    // Odrzuca wartosc 0 oraz liczby przekraczajace zakres typu uint64_t
    if (val == 0ULL || val > static_cast<unsigned long long>(numeric_limits<uint64_t>::max()))
    {
        return false;
    }

    // Zapisuje poprawna liczbe do zmiennej wyjsciowej
    out = static_cast<uint64_t>(val);
    return true;
}

/**
 * @brief Parsuje napis na dodatnia liczbe calkowita typu int z pelna walidacja.
 *
 * @param str Napis wejsciowy do sparsowania.
 * @param out Wynik parsowania w przypadku powodzenia.
 * @return true Jesli napis reprezentuje poprawna dodatnia wartosc int.
 * @return false Jesli napis jest pusty, ujemny, zawiera niepoprawne znaki, wynosi 0 lub wykracza poza zakres int.
 */
bool parse_positive_int(const string &str, int &out)
{
    // Odrzuca pusty napis
    if (str.empty())
    {
        return false;
    }

    // Weryfikuje, czy napis zawiera wylacznie cyfry od '0' do '9'
    for (char c : str)
    {
        if (c < '0' || c > '9')
        {
            return false;
        }
    }

    // Zeruje flage bledu i zamienia tekst na liczbe typu long
    errno = 0;
    char *end_ptr = nullptr;
    const long val = strtol(str.c_str(), &end_ptr, 10);

    // Wychwytuje bledy konwersji i przepelnienie
    if (errno == ERANGE || end_ptr == str.c_str() || *end_ptr != '\0')
    {
        return false;
    }

    // Sprawdza, czy wartosc jest dodatnia i miesci sie w zakresie int
    if (val <= 0L || val > static_cast<long>(numeric_limits<int>::max()))
    {
        return false;
    }

    out = static_cast<int>(val);
    return true;
}

/**
 * @brief Wyswietla instrukcje uzycia programu na standardowym wyjsciu bledow.
 *
 * @param prog_name Nazwa programu (argv[0]).
 */
void print_usage(const char *prog_name)
{
    const char *name = prog_name ? prog_name : "program";
    cerr << "Uzycie:\n"
         << "  " << name << " <liczba_podprzedzialow> <liczba_watkow>  (tryb wsadowy)\n"
         << "  " << name << "                                          (tryb interaktywny)\n"
         << "  <liczba_podprzedzialow> : dodatnia liczba calkowita (uint64_t > 0)\n"
         << "  <liczba_watkow>         : dodatnia liczba calkowita (int > 0)\n";
}

/**
 * @brief Pobiera i waliduje dodatnia liczbe podprzedzialow calkowania w trybie interaktywnym.
 *
 * @param out Wyjsciowa liczba podprzedzialow (uint64_t > 0).
 * @return true Jesli udalo sie poprawnie pobrac wartosc.
 * @return false Jesli wystapil blad strumienia lub koniec wejscia (EOF).
 */
bool prompt_num_intervals(uint64_t &out)
{
    // Petla powtarza pytanie, dopoki uzytkownik nie wybierze poprawnej opcji
    while (true)
    {
        cout << "\nWybierz liczbe podprzedzialow calkowania:\n"
             << "  1 -> 100 000 000\n"
             << "  2 -> 1 000 000 000\n"
             << "  3 -> 3 000 000 000\n"
             << "  4 -> Wlasna wartosc\n"
             << "Wybor (1-4): " << flush;

        // Odczytuje caly wiersz z klawiatury
        string choice_line;
        if (!getline(cin, choice_line))
        {
            cerr << "\nBlad: nieoczekiwany koniec wejscia podczas wyboru liczby podprzedzialow.\n";
            return false;
        }
        strip_trailing_cr(choice_line);

        // Gotowe wartosci domyslne do szybkiego testowania
        if (choice_line == "1") { out = 100000000ULL; return true; }
        if (choice_line == "2") { out = 1000000000ULL; return true; }
        if (choice_line == "3") { out = 3000000000ULL; return true; }

        // Obsluga recznego wpisania dowolnej liczby podprzedzialow z walidacja
        if (choice_line == "4")
        {
            while (true)
            {
                cout << "Podaj wlasna liczbe podprzedzialow (dodatnia liczba calkowita uint64_t): " << flush;
                string custom_line;
                if (!getline(cin, custom_line))
                {
                    cerr << "\nBlad: nieoczekiwany koniec wejscia podczas podawania liczby podprzedzialow.\n";
                    return false;
                }
                strip_trailing_cr(custom_line);

                if (parse_positive_u64(custom_line, out))
                {
                    return true;
                }
                cerr << "Blad: niepoprawna wartosc '" << custom_line
                     << "'. Wpisz dodatnia liczbe calkowita w zakresie uint64_t.\n";
            }
        }

        cerr << "Blad: niepoprawna opcja '" << choice_line << "'. Wybierz numer od 1 do 4.\n";
    }
}

/**
 * @brief Pobiera i waliduje dodatnia liczbe watkow w trybie interaktywnym.
 *
 * @param out Wyjsciowa liczba watkow (int > 0).
 * @return true Jesli udalo sie poprawnie pobrac wartosc.
 * @return false Jesli wystapil blad strumienia lub koniec wejscia (EOF).
 */
bool prompt_num_threads(int &out)
{
    // Petla menu wyboru liczby watkow
    while (true)
    {
        cout << "\nWybierz liczbe watkow:\n"
             << "  1 -> 1 watek\n"
             << "  2 -> 2 watki\n"
             << "  3 -> 4 watki\n"
             << "  4 -> 8 watkow\n"
             << "  5 -> 16 watkow\n"
             << "  6 -> 32 watki\n"
             << "  7 -> Wlasna wartosc\n"
             << "Wybor (1-7): " << flush;

        string choice_line;
        if (!getline(cin, choice_line))
        {
            cerr << "\nBlad: nieoczekiwany koniec wejscia podczas wyboru liczby watkow.\n";
            return false;
        }
        strip_trailing_cr(choice_line);

        if (choice_line == "1") { out = 1; return true; }
        if (choice_line == "2") { out = 2; return true; }
        if (choice_line == "3") { out = 4; return true; }
        if (choice_line == "4") { out = 8; return true; }
        if (choice_line == "5") { out = 16; return true; }
        if (choice_line == "6") { out = 32; return true; }

        // Obsluga recznego wpisania liczby watkow z walidacja
        if (choice_line == "7")
        {
            while (true)
            {
                cout << "Podaj wlasna liczbe watkow (dodatnia liczba calkowita int): " << flush;
                string custom_line;
                if (!getline(cin, custom_line))
                {
                    cerr << "\nBlad: nieoczekiwany koniec wejscia podczas podawania liczby watkow.\n";
                    return false;
                }
                strip_trailing_cr(custom_line);

                if (parse_positive_int(custom_line, out))
                {
                    return true;
                }
                cerr << "Blad: niepoprawna wartosc '" << custom_line
                     << "'. Wpisz dodatnia liczbe calkowita w zakresie int.\n";
            }
        }

        cerr << "Blad: niepoprawna opcja '" << choice_line << "'. Wybierz numer od 1 do 7.\n";
    }
}

/**
 * @brief Glowna funkcja programu obslugujaca tryb CLI i tryb interaktywny, obliczenia rownolegle oraz pomiar czasu.
 *
 * @param argc Liczba argumentow wiersza polecen.
 * @param argv Tablica argumentow wiersza polecen.
 * @return 0 w przypadku powodzenia, wartosc niezerowa w przypadku bledu argumentow lub wejscia.
 */
int main(int argc, char *argv[])
{
    uint64_t num_intervals = 0;
    int requested_threads = 0;

    // Tryb wsadowy (CLI) uzywany przez skrypt Pythona: main.exe <podprzedzialy> <watki>
    if (argc == 3)
    {
        if (!parse_positive_u64(argv[1], num_intervals))
        {
            cerr << "Blad: niepoprawna liczba podprzedzialow '" << argv[1]
                 << "'. Oczekiwano dodatniej liczby calkowitej (uint64_t).\n";
            print_usage(argv[0]);
            return 1;
        }

        if (!parse_positive_int(argv[2], requested_threads))
        {
            cerr << "Blad: niepoprawna liczba watkow '" << argv[2]
                 << "'. Oczekiwano dodatniej liczby calkowitej (int).\n";
            print_usage(argv[0]);
            return 1;
        }
    }
    // Tryb interaktywny przy uruchomieniu programu bez argumentow
    else if (argc == 1)
    {
        if (!prompt_num_intervals(num_intervals) || !prompt_num_threads(requested_threads))
        {
            return 1;
        }
    }
    // Niepoprawna liczba argumentow wywolania
    else
    {
        cerr << "Blad: niepoprawna liczba argumentow.\n";
        print_usage(argc > 0 ? argv[0] : nullptr);
        return 1;
    }

    // Ogranicza liczbe watkow do liczby podprzedzialow, zeby nie tworzyc pustych watkow
    const size_t active_threads = static_cast<size_t>(
        min<uint64_t>(num_intervals, static_cast<uint64_t>(requested_threads)));

    // Szerokosc pojedynczego prostokata (h = 1 / N)
    const double step = 1.0 / static_cast<double>(num_intervals);

    // Wylicza bazowy rozmiar paczki dla kazdego watku oraz reszte z dzielenia
    const uint64_t base_chunk = num_intervals / static_cast<uint64_t>(active_threads);
    const uint64_t remainder = num_intervals % static_cast<uint64_t>(active_threads);

    // Osobna komorka na wynik dla kazdego watku (brak potrzeby stosowania mutex i brak data race)
    vector<double> partial_sums(active_threads, 0.0);
    vector<thread> threads;
    threads.reserve(active_threads); // Rezerwuje z gory pamiec pod obiekty watkow

    // Uruchamia stoper bezposrednio przed utworzeniem watkow
    const auto start_time = chrono::steady_clock::now();

    // Tworzy i uruchamia watki robocze
    for (size_t t = 0; t < active_threads; ++t)
    {
        const uint64_t t_u64 = static_cast<uint64_t>(t);
        // Rozdziela reszte po 1 podprzedziale dla pierwszych watkow, zeby zaden nie zostal pominiety
        const uint64_t start_idx = t_u64 * base_chunk + min<uint64_t>(t_u64, remainder);
        const uint64_t chunk_size = base_chunk + (t_u64 < remainder ? 1ULL : 0ULL);
        const uint64_t end_idx = start_idx + chunk_size;

        // Przekazuje zadanie do watku w postaci wyrazenia lambda
        threads.emplace_back([start_idx, end_idx, step, &partial_sums, t]()
        {
            // Lokalny akumulator w rejestrze CPU (brak konfliktow przy zapisie do wspolnej pamieci)
            double local_sum = 0.0;
            for (uint64_t i = start_idx; i < end_idx; ++i)
            {
                // Wyznacza srodek i-tego podprzedzialu oraz wartosc funkcji f(x) = 4 / (1 + x^2)
                const double x = (static_cast<double>(i) + 0.5) * step;
                local_sum += 4.0 / (1.0 + x * x);
            }
            // Mnozy sume wysokosci przez szerokosc i zapisuje wynik czastkowy watku
            partial_sums[t] = local_sum * step;
        });
    }

    // Czeka na zakonczenie pracy wszystkich watkow (synchronizacja)
    for (thread &th : threads)
    {
        if (th.joinable())
        {
            th.join();
        }
    }

    // Zatrzymuje stoper po zakonczeniu wszystkich obliczen rownoleglych
    const auto end_time = chrono::steady_clock::now();

    // Sumuje wyniki czastkowe ze wszystkich watkow do koncowego przyblizenia PI
    double pi_approx = 0.0;
    for (double val : partial_sums)
    {
        pi_approx += val;
    }

    // Oblicza calkowity czas trwania pomiaru w sekundach
    const chrono::duration<double> elapsed_seconds = end_time - start_time;

    // Wypisuje wyniki w formacie czytelnym dla uzytkownika oraz skryptu Pythona
    cout << "\n"
         << setprecision(15)
         << "Przyblizona wartosc PI: " << pi_approx << "\n"
         << "Uzyta liczba watkow:    " << active_threads << "\n"
         << "Liczba podprzedzialow:  " << num_intervals << "\n"
         << setprecision(6) << fixed
         << "Czas obliczen (s):      " << elapsed_seconds.count() << "\n";

    return 0;
}
