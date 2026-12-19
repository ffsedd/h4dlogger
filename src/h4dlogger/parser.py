from __future__ import annotations

import gzip
import math
import re
from dataclasses import dataclass
from functools import lru_cache
from pathlib import Path
from typing import Iterable

import pandas as pd


_RECORD = re.compile(
    r"([a-zA-Z0-9_-]+/[a-zA-Z0-9_-]+/[a-zA-Z0-9_-]+),([0-9]+),"
    r"([+-]?[0-9]+(?:\.[0-9]+)?(?:[eE][+-]?[0-9]+)?)"
)


@lru_cache(maxsize=512)
def _topic_parts(topic: str) -> tuple[str, str, str]:
    device, sensor, metric = topic.split("/")
    return device, sensor, metric


@dataclass(frozen=True, slots=True)
class SensorLog:
    path: Path

    def rows(
        self, start_ts: int | None = None, end_ts: int | None = None
    ) -> Iterable[tuple[int, str, str, str, float]]:
        """
        Stream parsed rows from the log file (CSV-style: topic,ts,value)
        with optional timestamp filtering.

        Yields
        ------
        tuple[int, str, str, str, float]
            (timestamp, device, sensor, metric, value)
        """
        stream = (
            gzip.open(self.path, "rt")
            if self.path.suffix == ".gz"
            else self.path.open()
        )
        with stream as f:
            for line in f:
                match = _RECORD.fullmatch(line.strip())
                if not match:
                    continue
                topic, ts_raw, payload = match.groups()
                try:
                    ts = int(ts_raw)
                    value = float(payload)
                except ValueError:
                    continue

                if ts > 0xFFFFFFFF or not math.isfinite(value):
                    continue
                if start_ts is not None and ts < start_ts:
                    continue
                if end_ts is not None and ts > end_ts:
                    continue

                device, sensor, metric = _topic_parts(topic)
                yield ts, device, sensor, metric, value

    def parse(
        self,
        sort: bool = True,
        *,
        start_ts: int | None = None,
        end_ts: int | None = None,
        devices: set[str] | None = None,
    ) -> pd.DataFrame:
        """
        Parse the log file into a DataFrame.

        Returns
        -------
        pd.DataFrame
            Columns: ts (UTC datetime), device, sensor, metric, value
        """
        df = pd.DataFrame(
            (
                row
                for row in self.rows(start_ts, end_ts)
                if not devices or row[1] in devices
            ),
            columns=["ts", "device", "sensor", "metric", "value"],
        )
        if df.empty:
            return df

        df["ts"] = pd.to_datetime(df["ts"], unit="s", utc=True)

        if sort:
            df = df.sort_values(["ts", "device", "sensor", "metric"]).reset_index(
                drop=True
            )

        return df
