from __future__ import annotations

import argparse
import os
import time
from pathlib import Path

from .loader import load_logs
from .metrics import add_abs_humidity
from .plot import plot_dashboard


def parse_args() -> argparse.Namespace:
    p = argparse.ArgumentParser()
    p.add_argument(
        "--log-dir",
        type=Path,
        help="Read local logs without mounting the router",
    )
    p.add_argument("--device", nargs="+", help="Limit to these device IDs")
    p.add_argument("--days", type=int, help="Last N days (rolling 24-hour periods)")
    args = p.parse_args()
    if args.days is not None and args.days <= 0:
        p.error("--days must be positive")
    return args


def main(args: argparse.Namespace) -> None:
    router_logs = Path.home() / "mnt" / "dlogger" / "logs"
    log_dir = args.log_dir or router_logs
    cache_dir = None
    if log_dir == router_logs:
        cache_home = os.environ.get("XDG_CACHE_HOME") or Path.home() / ".cache"
        cache_dir = Path(cache_home) / "h4dlogger" / "logs"

    paths = [p for p in log_dir.iterdir() if p.name.endswith((".log", ".csv.gz"))]
    print(f"found {len(paths)} log files")

    end = int(time.time()) if args.days else None
    start = end - args.days * 86400 if end is not None else None
    df = load_logs(
        paths,
        start_ts=start,
        end_ts=end,
        devices=set(args.device or []),
        cache_dir=cache_dir,
    )
    print(f"loaded {len(df)} rows")

    if df.empty:
        print("no data")
        return

    df = add_abs_humidity(df)

    plot_dashboard(
        df,
        roll_window="60min",
        resample=None,
    )


if __name__ == "__main__":
    main(parse_args())
