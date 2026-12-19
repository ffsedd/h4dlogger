from __future__ import annotations

import numpy as np
import pandas as pd


def dew_point(temp: pd.Series, rh: pd.Series) -> pd.Series:
    a = 17.62
    b = 243.12
    rh = rh.where((rh > 0) & (rh <= 100))
    gamma = (a * temp / (b + temp)) + np.log(rh / 100)
    return (b * gamma) / (a - gamma)


def absolute_humidity(temp: pd.Series, rh: pd.Series) -> pd.Series:
    rh = rh.where(rh.between(0, 100))
    return (
        6.112 * np.exp((17.67 * temp) / (temp + 243.5)) * rh * 2.1674 / (273.15 + temp)
    )  # type: ignore


def add_abs_humidity(df: pd.DataFrame) -> pd.DataFrame:
    if df.columns.nlevels != 3:
        return df

    for device, sensor in df.columns.droplevel(2).unique():
        temp = (device, sensor, "temp_mean")
        rh = (device, sensor, "rh_mean")
        if temp not in df or rh not in df:
            continue
        df[device, sensor, "dew"] = dew_point(df[temp], df[rh])
        df[device, sensor, "abs_hum"] = absolute_humidity(df[temp], df[rh])
    return df
