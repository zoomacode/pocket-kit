"""Print a fixed simulator feed. Every ticker, holding and price is fictional."""

from datetime import datetime, timedelta, timezone
from random import Random


# Symbol, shares, opening price, monthly return and final day's return (%).
DEMO = (
    ("AUR1", 42, 126.30, 8.7, 1.63),
    ("VEL2", 68, 67.85, 5.4, -0.74),
    ("KIN3", 19, 195.10, 2.6, 0.83),
    ("FEN4", 51, 64.20, -6.3, -1.20),
    ("SOL5", 42, 60.70, -3.5, 0.49),
    ("SKY6", 90, 22.90, -0.6, -0.22),
)


def series(start, end, count, volatility, rng):
    """Tie both ends of a small random walk to known prices."""
    walk = [0.0]
    for _ in range(count - 1):
        walk.append(walk[-1] + start * rng.uniform(-volatility, volatility))
    correction = end - start - walk[-1]
    return [round(start + move + correction * i / (count - 1), 2)
            for i, move in enumerate(walk)]


def main():
    close = datetime(2026, 8, 28, 20, tzinfo=timezone.utc)
    dates = [close - timedelta(days=i) for i in range(31, -1, -1)]
    month = [d for d in dates if d.weekday() < 5]
    day = [close - timedelta(minutes=10 * i) for i in range(39, -1, -1)]
    rng = Random(25)
    print(f"T|16:47:12|{close.date()}|{len(DEMO)}|" + ",".join(row[0] for row in DEMO))
    print("H|" + ",".join(f"{symbol}={shares}" for symbol, shares, *_ in DEMO))
    for i, (symbol, _, opening, monthly, daily) in enumerate(DEMO):
        latest = round(opening * (1 + monthly / 100), 2)
        previous = round(latest / (1 + daily / 100), 2)
        daily_prices = series(previous, latest, len(day), 0.0028, rng)
        monthly_prices = series(opening, previous, len(month) - 1, 0.008, rng) + [latest]
        for period, dates, prices in (("1D", day, daily_prices), ("1M", month, monthly_prices)):
            change = (latest / prices[0] - 1) * 100
            samples = ",".join(f"{p:.2f}" for p in prices)
            stamps = ",".join(str(int(t.timestamp())) for t in dates)
            print(f"Q|{i}|{symbol}|USD|{period}|{int(close.timestamp())}|"
                  f"{latest:.2f}|{change:.2f}|{samples}|{stamps}")


if __name__ == "__main__":
    main()
