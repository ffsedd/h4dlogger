import gzip
import os
import subprocess
from datetime import date
from pathlib import Path
from unittest.mock import patch

import pandas as pd

from h4dlogger.loader import load_logs
from h4dlogger.main import main, parse_args

SCRIPT = Path(__file__).parents[1] / "mqtt_server" / "archive_logs.sh"


def archive(logs: Path) -> subprocess.CompletedProcess:
    # Avoid a system-wide disk flush in tests.
    tools = logs / "bin"
    tools.mkdir(exist_ok=True)
    sync = tools / "sync"
    sync.write_text("#!/bin/sh\nexit 0\n")
    sync.chmod(0o755)
    return subprocess.run(
        ["sh", str(SCRIPT), str(logs)],
        env={**os.environ, "PATH": f"{tools}:{os.environ['PATH']}"},
        capture_output=True,
        text=True,
    )


def test_monthly_archive_round_trip(tmp_path: Path) -> None:
    first = tmp_path / "room_a_2023-11-14.log"
    second = tmp_path / "room_a_2023-11-15.log"
    other = tmp_path / "room_b_2023-11-14.log"
    first.write_text("room_a/s/temp_mean,1700000000,20\n")
    second.write_text("room_a/s/temp_mean,1700086400,21\n")
    other.write_text("room_b/s/temp_mean,1700000000,24\n")
    current = tmp_path / f"room_a_{date.today():%Y-%m}-01.log"
    current.write_text("room_a/s/temp_mean,1800000000,23\n")
    expected = load_logs(tmp_path.glob("*.log"))
    result = archive(tmp_path)
    assert result.returncode == 0, result.stderr
    assert list(tmp_path.glob("*.log")) == [current]
    assert len(list(tmp_path.glob("*.csv.gz"))) == 2

    with (
        patch("sys.argv", ["dlogger", "--log-dir", str(tmp_path)]),
        patch("h4dlogger.main.plot_dashboard") as plot,
    ):
        main(parse_args())
    pd.testing.assert_frame_equal(plot.call_args.args[0], expected)

    # Re-running with no new files is a no-op. Late arrivals are merged once.
    assert archive(tmp_path).returncode == 0
    first.write_text("room_a/s/temp_mean,1700000300,22\n")
    assert archive(tmp_path).returncode == 0
    monthly = tmp_path / "room_a_2023-11.csv.gz"
    assert len(gzip.decompress(monthly.read_bytes()).splitlines()) == 3
    cache = tmp_path / "cache"
    data = load_logs(
        [
            monthly,
            tmp_path / "room_a_2023-09.csv.gz",
            tmp_path / "room_b_2023-11.csv.gz",
        ],
        devices={"room_a"},
        start_ts=1700000000,
        end_ts=1700000300,
        cache_dir=cache,
    )
    assert data.iloc[:, 0].tolist() == [20, 22]
    assert (cache / monthly.name).read_bytes() == monthly.read_bytes()


def test_unreadable_archive_preserves_daily_log(tmp_path: Path) -> None:
    monthly = tmp_path / "room_2023-11.csv.gz"
    monthly.write_bytes(b"damaged")
    daily = tmp_path / "room_2023-11-14.log"
    daily.write_text("room/s/temp_mean,1700000000,20\n")
    assert archive(tmp_path).returncode != 0
    assert daily.is_file()
    assert monthly.read_bytes() == b"damaged"
