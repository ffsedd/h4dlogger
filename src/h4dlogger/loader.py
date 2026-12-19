from __future__ import annotations

import re
from concurrent.futures import ThreadPoolExecutor
from datetime import datetime, timedelta, timezone
from itertools import chain
from pathlib import Path
from typing import Iterable

import pandas as pd

from .cache import cached_log
from .parser import SensorLog

_DAILY = re.compile(r"(.+)_(\d{4}-\d{2}-\d{2})\.log")
_MONTHLY = re.compile(r"(.+)_(\d{4}-\d{2})\.csv\.gz")


def load_logs(
    paths: Iterable[Path],
    *,
    start_ts: int | None = None,
    end_ts: int | None = None,
    devices: set[str] | None = None,
    cache_dir: Path | None = None,
) -> pd.DataFrame:
    # Router filenames use local dates. Include adjacent days at UTC boundaries.
    first = (
        datetime.fromtimestamp(start_ts, timezone.utc).date() - timedelta(days=1)
        if start_ts is not None
        else None
    )
    last = (
        datetime.fromtimestamp(end_ts, timezone.utc).date() + timedelta(days=1)
        if end_ts is not None
        else None
    )
    selected = []

    for p in sorted(paths):
        dated = _DAILY.fullmatch(p.name) or _MONTHLY.fullmatch(p.name)
        if dated:
            device, period = dated.groups()
            if devices and device not in devices:
                continue
            # Compare at the precision of the filename (month or day).
            if (first and period < first.isoformat()[: len(period)]) or (
                last and period > last.isoformat()[: len(period)]
            ):
                continue
        selected.append(p)

    if cache_dir is not None and selected:
        try:
            cache_dir.mkdir(mode=0o700, parents=True, exist_ok=True)
        except OSError:
            cache_dir = None

    def read_rows(path: Path) -> list[tuple[int, str, str, str, float]]:
        if cache_dir is not None:
            path = cached_log(path, cache_dir)
        rows = SensorLog(path).rows(start_ts, end_ts)
        return [row for row in rows if not devices or row[1] in devices]

    # Overlap file reads on SSHFS. map preserves the sorted file order.
    with ThreadPoolExecutor(max_workers=4) as pool:
        df = pd.DataFrame(
            chain.from_iterable(pool.map(read_rows, selected)),
            columns=["ts", "device", "sensor", "metric", "value"],
        )
    if df.empty:
        return pd.DataFrame()

    result = df.drop_duplicates().pivot_table(
        index="ts",
        columns=["device", "sensor", "metric"],
        values="value",
        aggfunc="mean",
    )
    result.index = pd.to_datetime(result.index, unit="s", utc=True)
    return result
