---
description: 'Choose candle intervals and market-session rules for incoming trades.'
---

# Time & trade aggregation

`resolution` groups [raw trades](/docs/data#stream-raw-trades) into candles. The first trade sets the open, the last sets the close, and sizes add to volume. Empty intervals stay empty. The engine keeps timestamps on supplied candles and never resamples history.

## Resolution

| Unit | Duration | Alignment |
| --- | --- | --- |
| `fixed` | `durationMs`, a positive safe integer | Elapsed milliseconds from the bucket origin |
| `second`, `minute`, `hour` | `multiplier` units | Elapsed time from the bucket origin |
| `day`, `week`, `month` | `multiplier` calendar units | Start of the trading date, week or month |

The default is one minute. `multiplier` accepts integers from 1 to 2,147,483,647 and defaults to 1. Use `{ unit: 'minute', multiplier: 5 }` for five minutes or `{ unit: 'fixed', durationMs: 250 }` for 250 ms.

## Aggregation properties

Set these options on [`tradeAggregation`](/docs/api/types#tradeaggregationoptions).

| Property | Default | Behavior |
| --- | --- | --- |
| `bucketOrigin` | `'epoch'` | Align fixed and intraday buckets to the Unix epoch, a session open (`'session'`) or `{ timestamp }` in milliseconds. Calendar units require `'epoch'`. |
| `calendar` | None | Define sessions and trading dates. Without a calendar, trading is continuous in UTC. |
| `outsideSession` | `'ignore'` | Skip off-session trades. With `'reject'`, one off-session trade rejects the entire batch before any candle changes. |
| `candleTimestamp` | `'bucketStart'` | For calendar units, use local midnight at the start of the period. `'tradingDateUtc'` uses midnight UTC on the same date and requires a calendar unit. |

`updateTrade` and `updateTrades` return `void`. A native session rejection does not throw in JavaScript. Ignored off-session trades still advance the [timestamp used for ordering](/docs/data#stream-raw-trades).

## Calendar properties

Set `calendar.timeZone` to an IANA zone for aggregation. Set [`xAxis.timeZone`](/docs/axes) separately for display. With a calendar, native time zone data covers trade timestamps from 1970-01-01 UTC up to, but excluding, 2101-01-01 UTC.

| Property | Default | Behavior |
| --- | --- | --- |
| `timeZone` | Required | Local time zone for session boundaries and trading dates. |
| `sessions` | `[]` | Recurring weekly hours. An empty list opens every day for 24 hours. |
| `holidays` | `[]` | Closed trading dates in `YYYY-MM-DD` format. |
| `overrides` | `[]` | One entry per date. Overrides take precedence over holidays and weekly hours. An empty override session list closes the date. |
| `weekStartsOn` | `'monday'` | Set to `'sunday'` to start weekly buckets on Sunday. |

### Session segments

`days` lists the **trading weekdays** for a recurring session. Use lowercase names such as `'monday'`. Override segments use the override date instead. The local time interval includes `start` and excludes `end`. Both accept `HH:mm` or `HH:mm:ss`.

Offsets are relative to the trading date. `startDayOffset` defaults to 0. `endDayOffset` defaults to 1 when the end time is at or before the start time, otherwise 0. For a Monday session that opens on Sunday at 18:00 and closes on Monday at 17:00, set `startDayOffset: -1` and `endDayOffset: 0`.

## Session-aligned chart

The first two trades form the 09:30 candle with volume 3. The next candles open at 10:30 and 12:30. No trade falls in the 11:30 bucket. The override closes the session at 13:00, so the chart skips the final trade.

<<< ../examples/time-aggregation.tsx
