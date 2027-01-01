import {
  type ChartAnchor,
  type ChartDrawing,
  type RangeStudies,
} from './types';

const kinds = ['segment', 'ray', 'vertical', 'zone', 'ruler', 'horizontal'];
function valid(a: ChartAnchor) {
  return (
    Number.isSafeInteger(a.timestamp) &&
    a.timestamp >= 0 &&
    Number.isFinite(a.value)
  );
}
function rgb(color: string) {
  if (!/^#[0-9a-f]{6}$/i.test(color))
    throw new TypeError('Invalid study color');
  return Number.parseInt(color.slice(1), 16);
}

function checkRange(from: number, to: number) {
  if (
    !Number.isSafeInteger(from) ||
    !Number.isSafeInteger(to) ||
    from < 0 ||
    to < from
  )
    throw new TypeError('Invalid study time range');
}

function drawingFlags(
  item: ChartDrawing,
  handles: boolean,
  interactive: boolean,
  selectedId?: number
) {
  const { id, locked } = item;
  if (id == null || !interactive) return Number(handles);
  if (!Number.isInteger(id) || id < 1 || id > 0x7fffffff)
    throw new TypeError('Drawing id must be a positive int32');
  const selected = selectedId === id;
  return (
    id * 8 +
    Number(selected && !locked && item.handles !== false) +
    2 * Number(selected) +
    4 * Number(!!locked)
  );
}

export function encodeDrawings(
  drawings?: readonly ChartDrawing[],
  studies?: RangeStudies,
  interactive = false,
  selectedId?: number
) {
  const data: number[] = [];
  for (const item of drawings ?? []) {
    const {
      type,
      from,
      color = '#709CFF',
      opacity = 1,
      width = 1.5,
      handles = false,
    } = item;
    const kind = kinds.indexOf(type);
    const one = type === 'vertical' || type === 'horizontal';
    if (kind < 0 || (!one && !item.to))
      throw new TypeError('Invalid drawing type or endpoint');
    const to = item.to ?? from;
    if (!valid(from) || !valid(to))
      throw new TypeError('Invalid drawing coordinates');
    if (!/^#[0-9a-f]{6}$/i.test(color) || !(opacity >= 0 && opacity <= 1))
      throw new TypeError('Invalid drawing color or opacity');
    if (!(width > 0 && width <= 8))
      throw new TypeError('Invalid drawing width');
    data.push(
      from.timestamp,
      from.value,
      to.timestamp,
      to.value,
      Number.parseInt(color.slice(1), 16),
      opacity,
      width,
      kind,
      drawingFlags(item, handles, interactive, selectedId)
    );
  }
  appendStudies(data, studies);
  return data.length ? JSON.stringify(data) : '';
}

function appendStudies(data: number[], studies?: RangeStudies) {
  // Two constant-size records share the existing Fabric drawing channel.
  if (studies?.anchoredVwap) {
    const {
      from,
      to = Number.MAX_SAFE_INTEGER,
      source = 'hlc3',
      color = '#F7B551',
      width = 2,
    } = studies.anchoredVwap;
    const field = ['hlc3', 'hl2', 'close'].indexOf(source);
    checkRange(from, to);
    if (field < 0 || !(width > 0 && width <= 8))
      throw new TypeError('Invalid VWAP parameters');
    data.push(from, field, to, 0, rgb(color), 1, width, 6, 0);
  }
  if (studies?.volumeProfile) appendProfile(data, studies.volumeProfile);
}
function appendProfile(
  data: number[],
  profile: NonNullable<RangeStudies['volumeProfile']>
) {
  const {
    range,
    bins = 18,
    widthPercent = 40,
    color = '#A696FF',
    opacity = 0.74,
    pocColor = '#F7B551',
  } = profile;
  if (range) checkRange(range.from, range.to);
  if (range && range.from === range.to)
    throw new TypeError('Empty profile range');
  if (!Number.isInteger(bins) || bins < 1 || bins > 256)
    throw new TypeError('Invalid profile bins');
  if (!(widthPercent > 0 && widthPercent <= 100))
    throw new TypeError('Invalid profile width');
  if (!(opacity >= 0 && opacity <= 1))
    throw new TypeError('Invalid profile opacity');
  data.push(
    range?.from ?? 0,
    bins,
    range?.to ?? 0,
    widthPercent,
    rgb(color),
    opacity,
    1,
    7,
    rgb(pocColor)
  );
}
