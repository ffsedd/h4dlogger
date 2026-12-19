from pathlib import Path
from unittest.mock import patch

import matplotlib
import pandas as pd

matplotlib.use("Agg")
import matplotlib.pyplot as plt

from h4dlogger.loader import load_logs
from h4dlogger.plot import _series, plot_dashboard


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
