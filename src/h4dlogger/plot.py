from __future__ import annotations

from datetime import datetime
from math import ceil

import matplotlib.dates as mdates
import matplotlib.pyplot as plt
import pandas as pd

PANELS = [
    ("temp_mean", "Temperature (°C)", "temp_grad"),
    ("rh_mean", "Humidity (% RH)", "rh_grad"),
    ("dew", "Dew point (°C)", None),
    ("abs_hum", "Absolute humidity (g/m³)", None),
    ("pressure_mean", "Pressure (hPa)", None),
    ("lux_mean", "Light (lx)", None),
    ("co2_smooth", "CO₂ (ppm)", "co2_grad"),
    ("motion_fraction", "Motion fraction", None),
    ("heap", "Heap (B)", None),
    ("uptime", "Uptime (s)", None),
    ("wifi_rssi", "Wi-Fi RSSI (dBm)", None),
]


def _auto_interval(index: pd.DatetimeIndex) -> str | None:
    # Allow a little over 2,000 points to keep week-long views at full resolution.
    if len(index) < 2:
        return None
    minutes = (index.max() - index.min()).total_seconds() / (60 * 2200)
    if minutes <= 5:
        return None
    for size in (10, 15, 30, 60, 120, 240, 360, 720):
        if minutes <= size:
            return f"{size}min" if size < 60 else f"{size // 60}h"
    return f"{ceil(minutes / 1440)}D"


def _series(values: pd.Series, resample: str | None, window: str | None) -> pd.Series:
    # Ignore timestamps belonging only to other devices. Break the line across
    # gaps longer than two normal reporting intervals.
    values = values.dropna()
    if resample:
        metric = values.name[-1] if isinstance(values.name, tuple) else values.name
        method = {"heap": "min", "uptime": "last"}.get(metric, "mean")
        return values.resample(resample).agg(method)
    gaps = values.index.to_series().diff() > pd.Timedelta(minutes=10)
    if window:
        values = values.rolling(window).mean().where(values.notna())
    if gaps.any():
        breaks = values.index[gaps] - pd.Timedelta(seconds=1)
        values = values.reindex(values.index.union(breaks))
    return values


def plot_dashboard(
    df: pd.DataFrame,
    roll_window: str | None = "60min",
    resample: str | None = None,
) -> None:
    devices = sorted(df.columns.get_level_values("device").unique())
    colors = {device: f"C{i % 10}" for i, device in enumerate(devices)}
    panels = [p for p in PANELS if p[0] in df.columns.get_level_values("metric")]
    if not panels:
        print("No plottable metrics")
        return

    interval = resample or _auto_interval(df.index)
    cols = min(3, len(panels))
    rows = (len(panels) + cols - 1) // cols
    fig, grid = plt.subplots(
        rows,
        cols,
        sharex=True,
        squeeze=False,
        constrained_layout=True,
        figsize=(5 * cols, 3 * rows),
    )
    for ax, (metric, title, gradient) in zip(grid.flat, panels):
        right = None
        for device, sensor, key in df.columns:
            if key != metric:
                continue
            color = colors[device]
            raw = df[device, sensor, key]
            window = None if interval or sensor == "system" else roll_window
            if interval and metric in ("temp_mean", "rh_mean", "co2_smooth"):
                bins = raw.dropna().resample(interval).agg(["mean", "min", "max"])
                ax.fill_between(
                    bins.index, bins["min"], bins["max"], color=color, alpha=0.15
                )
                line = bins["mean"]
            else:
                if window:
                    ax.plot(_series(raw, None, None), color=color, alpha=0.25, lw=1)
                line = _series(raw, interval, window)
            ax.plot(line, color=color, label=f"{device}/{sensor}")
            if gradient and (device, sensor, gradient) in df:
                if right is None:
                    right = ax.twinx()
                    right.set_ylabel("Change/s (dashed)", fontsize=8)
                slope = _series(df[device, sensor, gradient], interval, window)
                right.plot(slope, color=color, ls="--", lw=1)

        ax.set_title(title, fontsize=10)
        ax.grid(True, ls="--", alpha=0.4)
        ax.legend(fontsize=7)
        ax.tick_params(axis="x", labelbottom=True, labelsize=7)
        ax.xaxis.set_major_locator(mdates.AutoDateLocator(minticks=2, maxticks=5))
        ax.xaxis.set_major_formatter(
            lambda x, _: datetime.fromtimestamp(
                mdates.num2date(x).timestamp()
            ).strftime("%m-%d\n%H:%M")
        )
    for ax in list(grid.flat)[len(panels) :]:
        ax.remove()
    resolution = f" · {interval} bins" if interval else ""
    fig.suptitle(
        "Sensor history · " + ", ".join(devices) + " · local time" + resolution
    )
    plt.show()
