from pathlib import Path

import pandas as pd

from h4dlogger.loader import load_logs
from h4dlogger.metrics import add_abs_humidity

MIXED = Path(__file__).parent / "fixtures" / "mixed_devices.csv"


def test_device_identity_and_missing_pairs() -> None:
    data = add_abs_humidity(load_logs([MIXED]))
    assert data.columns.names == ["device", "sensor", "metric"]
    assert len(data) == 2
    assert data["kitchen", "sht40", "temp_mean"].tolist() == [20, 21]
    assert data["bedroom", "sht40", "temp_mean"].iloc[0] == 26
    for metric in ("dew", "abs_hum"):
        kitchen = data["kitchen", "sht40", metric]
        bedroom = data["bedroom", "sht40", metric]
        assert kitchen.iloc[0] < bedroom.iloc[0]
        assert pd.isna(kitchen.iloc[1]) and pd.isna(bedroom.iloc[1])


def test_filters_skip_unrelated_files_and_check_rows(tmp_path: Path) -> None:
    paths = [
        tmp_path / "kitchen_2020-01-01.log",
        tmp_path / "other_2023-11-14.log",
        MIXED,
    ]
    data = load_logs(paths, start_ts=1700000300, end_ts=1700000300, devices={"kitchen"})
    assert len(data) == 1
    assert set(data.columns.get_level_values("device")) == {"kitchen"}
    assert data["kitchen", "sht40", "temp_mean"].iloc[0] == 21


def test_local_cli_filters_without_mounting(tmp_path: Path) -> None:
    from unittest.mock import patch

    import h4dlogger.main as app
    from h4dlogger.cli import dlogger

    (tmp_path / "mixed.log").write_bytes(MIXED.read_bytes())
    args = ["dlogger", "--log-dir", str(tmp_path), "--days", "1", "--device", "kitchen"]
    with (
        patch("sys.argv", args),
        patch("h4dlogger.cli._mount") as mount,
        patch.object(app.time, "time", return_value=1700000000 + 86401),
        patch.object(app, "plot_dashboard") as plot,
    ):
        dlogger()
    mount.assert_not_called()
    data = plot.call_args.args[0]
    assert data["kitchen", "sht40", "temp_mean"].tolist() == [21]
    assert set(data.columns.get_level_values("device")) == {"kitchen"}


def test_parallel_cache_refresh_and_source_removal(tmp_path: Path) -> None:
    from unittest.mock import patch

    first = tmp_path / "first.log"
    other = tmp_path / "other.log"
    first.write_text("a/s/temp_mean,1700000300,21\na/s/temp_mean,1700000000,20\n")
    other.write_text("b/s/temp_mean,1700000000,26\na/s/temp_mean,1700000000,20\n")
    cache = tmp_path / "cache"
    expected = load_logs([first, other])
    assert expected.index.is_monotonic_increasing
    assert str(expected.index.tz) == "UTC"
    cold = load_logs([other, first], cache_dir=cache)
    pd.testing.assert_frame_equal(cold, expected)
    with patch("h4dlogger.cache.shutil.copyfile", side_effect=AssertionError):
        warm = load_logs([first, other], cache_dir=cache)
    pd.testing.assert_frame_equal(warm, expected)

    first.write_text(first.read_text() + "a/s/temp_mean,1700000600,22\n")
    other.unlink()
    changed = load_logs(tmp_path.glob("*.log"), cache_dir=cache)
    assert changed.columns.tolist() == [("a", "s", "temp_mean")]
    assert changed.iloc[:, 0].tolist() == [20, 21, 22]


def test_empty_and_unavailable_cache(tmp_path: Path) -> None:
    invalid = tmp_path / "empty.log"
    invalid.write_text("bad row\n")
    assert load_logs([invalid]).empty
    assert load_logs([]).empty
    pd.testing.assert_frame_equal(
        load_logs([MIXED], cache_dir=invalid), load_logs([MIXED])
    )
