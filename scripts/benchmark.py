"""Skrypt automatyzujacy testy wydajnosciowe programu src/main.exe dla metody prostokatow PI."""

from __future__ import annotations

import csv
import re
import subprocess
import sys
from pathlib import Path

import matplotlib.pyplot as plt


INTERVAL_VALUES: tuple[int, ...] = (100_000_000, 1_000_000_000, 3_000_000_000)
THREAD_COUNTS: range = range(1, 51)
PI_PATTERN: re.Pattern[str] = re.compile(r"^Przyblizona wartosc PI:\s*([+-]?\d+(?:\.\d+)?(?:[eE][+-]?\d+)?)\s*$")
TIME_PREFIX: str = "Czas obliczen (s):"


def parse_program_output(stdout: str, num_intervals: int, num_threads: int) -> tuple[float, float]:
    """Wyciaga przyblizona wartosc PI oraz czas obliczen ze standardowego wyjscia programu."""
    pi_value: float | None = None
    elapsed_time: float | None = None

    for raw_line in stdout.splitlines():
        line = raw_line.strip()
        pi_match = PI_PATTERN.match(line)
        if pi_match:
            pi_value = float(pi_match.group(1))
        elif line.startswith(TIME_PREFIX):
            time_part = line[len(TIME_PREFIX) :].strip().split()[0]
            elapsed_time = float(time_part)

    if pi_value is None or elapsed_time is None:
        raise ValueError(
            f"Nie udalo sie sparsowac wyjscia programu dla podprzedzialow={num_intervals}, "
            f"watkow={num_threads}.\nWyjscie:\n{stdout}"
        )

    return pi_value, elapsed_time


def run_benchmarks(exe_path: Path, csv_path: Path) -> dict[int, list[tuple[int, float]]]:
    """Uruchamia testy wydajnosciowe (150 przebiegow) i zapisuje wyniki do pliku CSV."""
    csv_path.parent.mkdir(parents=True, exist_ok=True)

    total_runs = len(INTERVAL_VALUES) * len(THREAD_COUNTS)
    current_run = 0
    series_by_intervals: dict[int, list[tuple[int, float]]] = {n: [] for n in INTERVAL_VALUES}

    with csv_path.open(mode="w", newline="", encoding="utf-8") as csv_file:
        writer = csv.writer(csv_file, delimiter=";")
        writer.writerow(["liczba_podprzedzialow", "liczba_watkow", "przyblizone_pi", "czas_obliczen_s"])

        for num_intervals in INTERVAL_VALUES:
            for num_threads in THREAD_COUNTS:
                current_run += 1
                print(
                    f"[{current_run}/{total_runs}] Podprzedzialy: {num_intervals}, "
                    f"Watki: {num_threads} ...",
                    end=" ",
                    flush=True,
                )

                completed = subprocess.run(
                    [str(exe_path), str(num_intervals), str(num_threads)],
                    capture_output=True,
                    text=True,
                    check=False,
                )

                if completed.returncode != 0:
                    raise RuntimeError(
                        f"Program zakonczyl sie kodem {completed.returncode} dla "
                        f"podprzedzialow={num_intervals}, watkow={num_threads}.\n"
                        f"STDERR:\n{completed.stderr}\nSTDOUT:\n{completed.stdout}"
                    )

                pi_value, elapsed_time = parse_program_output(
                    completed.stdout, num_intervals, num_threads
                )
                writer.writerow([num_intervals, num_threads, f"{pi_value:.15f}", f"{elapsed_time:.6f}"])
                csv_file.flush()

                series_by_intervals[num_intervals].append((num_threads, elapsed_time))
                print(f"PI={pi_value:.12f}, czas={elapsed_time:.6f} s")

    return series_by_intervals


def generate_chart(series_by_intervals: dict[int, list[tuple[int, float]]], chart_path: Path) -> None:
    """Generuje i zapisuje wykres liniowy czasu obliczen w zaleznosci od liczby watkow."""
    chart_path.parent.mkdir(parents=True, exist_ok=True)

    plt.figure(figsize=(11, 6.5))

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

    plt.title("Czas obliczen liczby PI w zaleznosci od liczby watkow")
    plt.xlabel("Liczba watkow")
    plt.ylabel("Czas obliczen (s)")
    plt.xlim(1, 50)
    plt.xticks(range(1, 51, 2))
    plt.grid(True, linestyle="--", alpha=0.6)
    plt.legend(title="Liczba podprzedzialow")
    plt.tight_layout()
    plt.savefig(chart_path, dpi=150)
    plt.close()


def main() -> int:
    """Glowny punkt wejscia skryptu benchmarkowego."""
    project_root = Path(__file__).resolve().parent.parent
    exe_path = project_root / "src" / "main.exe"
    csv_path = project_root / "results" / "wyniki.csv"
    chart_path = project_root / "results" / "wykres_wydajnosci.png"

    if not exe_path.is_file():
        print(f"Blad: nie znaleziono pliku wykonywalnego '{exe_path}'.", file=sys.stderr)
        return 1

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