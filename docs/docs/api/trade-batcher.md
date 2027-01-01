---
description: 'Group incoming trades into fewer native calls and manage their lifecycle.'
---

# Trade batcher

```ts
createTradeBatcher(chartId: string, options?: TradeBatcherOptions): TradeBatcher
```

Create one batcher per chart and feed. The first queued trade starts a timer. When it fires, the batcher sends the trades in order through one `updateTrades` call. Native aggregation still sees each execution.

| Property     | Type / values                       | Default | Description                                      |
| ------------ | ----------------------------------- | ------- | ------------------------------------------------ |
| `intervalMs` | Integer from `1` to `2_147_483_647` | `32`    | Scheduled delay before forwarding queued trades. |

| Batcher method | Arguments    | Returns | Description                                                                |
| -------------- | ------------ | ------- | -------------------------------------------------------------------------- |
| `add`          | `TradeEvent` | `void`  | Validates and queues one non-decreasing trade.                             |
| `flush`        | None         | `void`  | Immediately sends the queued batch.                                        |
| `dispose`      | None         | `void`  | Cancels the timer, drops queued trades, and permanently stops the batcher. |

## Lifecycle example

<<< ../../examples/streaming.tsx

## Validation and teardown

A blank `chartId` or invalid interval throws `TypeError`. `add` validates each trade immediately. Use nonnegative safe integer milliseconds, a finite price and an optional finite, nonnegative size. Timestamps can repeat but must never decrease, even across flushes.

The JavaScript event loop can delay delivery. `flush()` cancels the timer and sends queued trades immediately. Call it before `dispose()` to keep the last batch. After disposal, `add` throws `Error` and `flush` and `dispose` have no effect.
