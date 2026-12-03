# ts

This page documents the public time-series accessor returned by `Archive::ts()`, applied across every depth level.

## Using This Reference

- Use the left sidebar to open one method page at a time.
- Each method page contains its own signatures, parameter details, notes, verified outputs, and working previous/next navigation.
- This landing page stays intentionally short so the content panel is not one giant scroll of every method.

## Method Pages

The sidebar lists methods alphabetically. You can also use the search box to jump directly to a method name.

## Accessors

`ArchiveTimeSeriesAccessor` exposes nested accessors, each with its own method pages and sidebar:

- `resample("1D")` -> [`resample`](archive_ts_resampler_api_reference.md)

```{toctree}
:hidden:
:maxdepth: 1

archive_ts_resampler_api_reference
api/archive-ts/asfreq
api/archive-ts/diff
api/archive-ts/ewm
api/archive-ts/expanding
api/archive-ts/fill_gaps
api/archive-ts/lag
api/archive-ts/lead
api/archive-ts/log_returns
api/archive-ts/resample
api/archive-ts/returns
api/archive-ts/rolling
api/archive-ts/sort
```
