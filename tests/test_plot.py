from pathlib import Path
from unittest.mock import patch

import matplotlib
import pandas as pd

matplotlib.use("Agg")
import matplotlib.pyplot as plt

from h4dlogger.loader import load_logs
from h4dlogger.plot import _auto_interval, _series, plot_dashboard


def test_plot_devices_and_shared_gradient_axis() -> None:
    df = load_logs([Path(__file__).parent / "fixtures" / "mixed_devices.csv"])
    for room in ("bedroom", "kitchen"):
        df[room, "sht40", "temp_grad"] = 0.1
    with patch.object(plt, "show"):
        plot_dashboard(df)
    fig = plt.gcf()
    try:
        fig.canvas.draw()
        assert len(fig.axes) == 4  # temperature, humidity, uptime and one gradient axis
        assert {line.get_label() for line in fig.axes[2].lines} == {
            "kitchen/system",
            "bedroom/system",
        }
    finally:
        plt.close(fig)


def test_plot_breaks_across_outage() -> None:
    values = pd.Series([1, 2], index=pd.to_datetime([0, 3600], unit="s", utc=True))
    assert _series(values, None, "60min").isna().sum() == 1


def test_auto_intervals() -> None:
    start = pd.Timestamp("2024-01-01", tz="UTC")
    for days, interval in [
        (1, None),
        (7, None),
        (30, "30min"),
        (90, "1h"),
        (183, "2h"),
        (365, "4h"),
        (1095, "12h"),
    ]:
        end = start + pd.Timedelta(days=days)
        assert _auto_interval(pd.DatetimeIndex([start, end])) == interval


def test_system_bins_and_outage() -> None:
    index = pd.to_datetime([0, 300, 600, 7200], unit="s", utc=True)
    for metric, expected in [("heap", 1), ("uptime", 2), ("wifi_rssi", 3)]:
        raw = pd.Series([6, 1, 2, 4], index=index, name=("room", "system", metric))
        result = _series(raw, "1h", None)
        assert result.iloc[0] == expected
        assert pd.isna(result.iloc[1])
        assert result.iloc[2] == 4


def test_long_plot_bins_and_preserves_input() -> None:
    index = pd.date_range("2025-01-01", periods=30 * 288, freq="5min", tz="UTC")
    df = pd.DataFrame(
        {
            ("room", "sht40", "temp_mean"): [10, 20] * (len(index) // 2),
            ("room", "sht40", "temp_grad"): [0, 2] * (len(index) // 2),
        },
        index=index,
    )
    df.columns.names = ["device", "sensor", "metric"]
    df.iloc[6:12] = float("nan")
    original = df.copy()
    with patch.object(plt, "show"):
        plot_dashboard(df)
    fig = plt.gcf()
    try:
        fig.canvas.draw()
        main, gradient = fig.axes
        assert len(main.lines) == 1
        values = main.lines[0].get_ydata()
        assert len(values) == 1440
        assert values[0] == 15 and pd.isna(values[1])
        assert gradient.lines[0].get_ydata()[0] == 1
        band = main.collections[0].get_paths()[0].vertices[:, 1]
        assert band.min() == 10 and band.max() == 20
        pd.testing.assert_frame_equal(df, original)
    finally:
        plt.close(fig)
