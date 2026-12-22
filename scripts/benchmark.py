##
# @file benchmark.py
# @brief Skrypt automatyzujacy testy wydajnosciowe programu src/main.exe oraz generujacy wykres wydajnosci.
# @details Uruchamia program wielowatkowy dla 3 wartosci podprzedzialow (10^8, 10^9, 3*10^9)
#          oraz liczby watkow od 1 do 50 (lacznie 150 uruchomien), zapisuje wyniki do pliku CSV
#          i generuje wykres liniowy przy uzyciu biblioteki Matplotlib.
##

"""Skrypt automatyzujacy testy wydajnosciowe programu src/main.exe dla metody prostokatow PI."""

from __future__ import annotations

import csv          # Zapis wynikow pomiarowych do pliku CSV
import re           # Wyrazenia regularne do wyodrebniania wartosci PI z tekstu
import subprocess   # Uruchamianie zewnetrznego programu C++ (main.exe) w tle
import sys          # Przekierowanie komunikatow bledow do strumienia stderr
from pathlib import Path  # Bezpieczne operowanie na sciezkach do plikow i katalogow

import matplotlib.pyplot as plt  # Generowanie i zapisywanie wykresu PNG


## @brief Badane liczby podprzedzialow calkowania.
INTERVAL_VALUES: tuple[int, ...] = (100_000_000, 1_000_000_000, 3_000_000_000)

## @brief Zakres testowanej liczby watkow roboczych (od 1 do 50).
THREAD_COUNTS: range = range(1, 51)

## @brief Wyrazenie regularne dopasowujace wiersz z przyblizona wartoscia liczby PI.
PI_PATTERN: re.Pattern[str] = re.compile(r"^Przyblizona wartosc PI:\s*([+-]?\d+(?:\.\d+)?(?:[eE][+-]?\d+)?)\s*$")

## @brief Prefiks wiersza zawierajacego zmierzony czas obliczen w sekundach.
TIME_PREFIX: str = "Czas obliczen (s):"


##
# @brief Parsuje standardowe wyjscie programu C++ w celu odczytania wartosci PI oraz czasu obliczen.
# @param stdout Tekst wypisany przez program C++ na standardowe wyjscie.
# @param num_intervals Liczba podprzedzialow uzyta w danym uruchomieniu (do komunikatow bledow).
# @param num_threads Liczba watkow uzyta w danym uruchomieniu (do komunikatow bledow).
# @return Krotka (pi_value, elapsed_time) zawierajaca obliczone przyblizenie PI oraz czas w sekundach.
# @throws ValueError Jesli nie uda sie odnalezc lub sparsowac wymaganych wartosci w wyjsciu programu.
##
def parse_program_output(stdout: str, num_intervals: int, num_threads: int) -> tuple[float, float]:
    """Wyciaga przyblizona wartosc PI oraz czas obliczen ze standardowego wyjscia programu."""
    pi_value: float | None = None
    elapsed_time: float | None = None

    # Przetwarza wyjscie programu linia po linii w poszukiwaniu PI oraz czasu obliczen
    for raw_line in stdout.splitlines():
        line = raw_line.strip()
        pi_match = PI_PATTERN.match(line)
        if pi_match:
            # Wyodrebnia pierwsza grupe z wyrazenia regularnego i konwertuje na float
            pi_value = float(pi_match.group(1))
        elif line.startswith(TIME_PREFIX):
            # Odcina prefiks tekstowy i pobiera pierwsza wartosc liczbowa po nim
            time_part = line[len(TIME_PREFIX) :].strip().split()[0]
            elapsed_time = float(time_part)

    # Zglasza wyjatek, jesli ktorejs z wymaganych wartosci brakuje w wyjsciu
    if pi_value is None or elapsed_time is None:
        raise ValueError(
            f"Nie udalo sie sparsowac wyjscia programu dla podprzedzialow={num_intervals}, "
            f"watkow={num_threads}.\nWyjscie:\n{stdout}"
        )

    return pi_value, elapsed_time


##
# @brief Uruchamia serie 150 testow wydajnosciowych i zapisuje surowe wyniki do pliku CSV.
# @param exe_path Sciezka do pliku wykonywalnego programu C++ (src/main.exe).
# @param csv_path Sciezka docelowa pliku CSV z wynikami pomiarow.
# @return Slownik mapujacy liczbe podprzedzialow na liste krotek (liczba_watkow, czas_obliczen_s).
# @throws RuntimeError Jesli program C++ zakonczy sie niezerowym kodem wyjscia.
##
def run_benchmarks(exe_path: Path, csv_path: Path) -> dict[int, list[tuple[int, float]]]:
    """Uruchamia testy wydajnosciowe (150 przebiegow) i zapisuje wyniki do pliku CSV."""
    # Tworzy katalog docelowy, jesli jeszcze nie istnieje
    csv_path.parent.mkdir(parents=True, exist_ok=True)

    total_runs = len(INTERVAL_VALUES) * len(THREAD_COUNTS)
    current_run = 0
    # Inicjalizuje slownik z pustymi listami na serie danych dla kazdej liczby podprzedzialow
    series_by_intervals: dict[int, list[tuple[int, float]]] = {n: [] for n in INTERVAL_VALUES}

    # Otwiera plik CSV z separatorem ';' kompatybilnym z polskim arkuszem Excel
    with csv_path.open(mode="w", newline="", encoding="utf-8") as csv_file:
        writer = csv.writer(csv_file, delimiter=";")
        writer.writerow(["liczba_podprzedzialow", "liczba_watkow", "przyblizone_pi", "czas_obliczen_s"])

        # Podwojna petla wykonuje lacznie 150 pomiarow (3 wartosci N x 50 konfiguracji watkow)
        for num_intervals in INTERVAL_VALUES:
            for num_threads in THREAD_COUNTS:
                current_run += 1
                print(
                    f"[{current_run}/{total_runs}] Podprzedzialy: {num_intervals}, "
                    f"Watki: {num_threads} ...",
                    end=" ",
                    flush=True,
                )

                # Uruchamia program C++ w trybie wsadowym i przechwytuje jego stdout/stderr
                completed = subprocess.run(
                    [str(exe_path), str(num_intervals), str(num_threads)],
                    capture_output=True,
                    text=True,
                    check=False,
                )

                # Weryfikuje kod wyjscia procesu potomnego
                if completed.returncode != 0:
                    raise RuntimeError(
                        f"Program zakonczyl sie kodem {completed.returncode} dla "
                        f"podprzedzialow={num_intervals}, watkow={num_threads}.\n"
                        f"STDERR:\n{completed.stderr}\nSTDOUT:\n{completed.stdout}"
                    )

                # Parsuje wyjscie i natychmiast dopisuje wiersz z wynikami do pliku CSV
                pi_value, elapsed_time = parse_program_output(
                    completed.stdout, num_intervals, num_threads
                )
                writer.writerow([num_intervals, num_threads, f"{pi_value:.15f}", f"{elapsed_time:.6f}"])
                csv_file.flush()  # Wymusza zapis na dysk po kazdym pojedynczym pomiarze

                # Zapamietuje punkt pomiarowy do wygenerowania wykresu
                series_by_intervals[num_intervals].append((num_threads, elapsed_time))
                print(f"PI={pi_value:.12f}, czas={elapsed_time:.6f} s")

    return series_by_intervals


##
# @brief Generuje i zapisuje wykres liniowy zaleznosci czasu obliczen od liczby watkow.
# @param series_by_intervals Slownik z zebranymi wynikami pomiarow dla poszczegolnych serii.
# @param chart_path Sciezka docelowa pliku graficznego PNG z wykresem.
##
def generate_chart(series_by_intervals: dict[int, list[tuple[int, float]]], chart_path: Path) -> None:
    """Generuje i zapisuje wykres liniowy czasu obliczen w zaleznosci od liczby watkow."""
    # Tworzy katalog wyjsciowy dla obrazu, jesli nie istnieje
    chart_path.parent.mkdir(parents=True, exist_ok=True)

    # Ustawia rozmiar figury wykresu w calach
    plt.figure(figsize=(11, 6.5))

    # Rysuje osobna krzywa dla kazdej badanej liczby podprzedzialow
    for num_intervals in INTERVAL_VALUES:
        points = series_by_intervals[num_intervals]
        threads = [p[0] for p in points]
        times = [p[1] for p in points]
        plt.plot(
            threads,
            times,
            marker="o",
            markersize=3.5,
            linewidth=1.6,
            label=f"{num_intervals:,} podprzedzialow".replace(",", " "),
        )

    # Konfiguruje tytul, etykiety osi, podzialke, siatke oraz legende
    plt.title("Czas obliczen liczby PI w zaleznosci od liczby watkow")
    plt.xlabel("Liczba watkow")
    plt.ylabel("Czas obliczen (s)")
    plt.xlim(1, 50)
    plt.xticks(range(1, 51, 2))
    plt.grid(True, linestyle="--", alpha=0.6)
    plt.legend(title="Liczba podprzedzialow")
    plt.tight_layout()  # Automatycznie dopasowuje marginesy wykresu

    # Zapisuje wykres do pliku PNG i zwalnia pamiec figury
    plt.savefig(chart_path, dpi=150)
    plt.close()


##
# @brief Glowna funkcja sterujaca wykonaniem skryptu benchmarkowego.
# @return Kod wyjscia programu (0 w przypadku powodzenia, 1 w przypadku bledu).
##
def main() -> int:
    """Glowny punkt wejscia skryptu benchmarkowego."""
    # Wyznacza katalog glowny projektu na podstawie polozenia pliku skryptu (scripts/benchmark.py)
    project_root = Path(__file__).resolve().parent.parent
    exe_path = project_root / "src" / "main.exe"
    csv_path = project_root / "results" / "wyniki.csv"
    chart_path = project_root / "results" / "wykres_wydajnosci.png"

    # Sprawdza istnienie skompilowanego pliku wykonywalnego przed rozpoczeciem testow
    if not exe_path.is_file():
        print(f"Blad: nie znaleziono pliku wykonywalnego '{exe_path}'.", file=sys.stderr)
        return 1

    # Uruchamia serie benchmarkow oraz generuje wykres z obsluga bledow wykonania
    try:
        series_by_intervals = run_benchmarks(exe_path, csv_path)
        generate_chart(series_by_intervals, chart_path)
    except (RuntimeError, ValueError, OSError) as exc:
        print(f"Blad podczas wykonywania testow: {exc}", file=sys.stderr)
        return 1

    print(f"\nZapisano wyniki do: {csv_path}")
    print(f"Zapisano wykres do: {chart_path}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
