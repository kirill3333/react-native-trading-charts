import { type ChartMarker } from './types';

const PNG = 'data:image/png;base64,';

function validateStackSize(size?: number | null) {
  if (size != null && (!Number.isSafeInteger(size) || size < 1))
    throw new TypeError('Marker stack size must be a positive integer or null');
}

function preview(
  images: string[],
  chartSize: number | null | undefined,
  size = chartSize
) {
  if (!images.length) return undefined;
  if (size !== undefined) {
    const visible = size === null ? images : images.slice(0, size);
    return visible.map((image) => image.slice(PNG.length));
  }
  // Preserve the original distinct-image preview when no limit was specified.
  const first = images[0]!;
  const second = images.find((image) => image !== first);
  return (second ? [first, second] : [first]).map((image) =>
    image.slice(PNG.length)
  );
}

export function encodeMarkers(
  markers?: readonly ChartMarker[],
  markerStackSize?: number | null
) {
  validateStackSize(markerStackSize);
  if (!markers?.length) return '';
  const ids = new Set<string>();
  const groups = new Map<
    number,
    {
      marker: ChartMarker;
      ids: string[];
      avatars: string[];
      points: number[][];
    }
  >();
  for (const marker of markers) {
    validate(marker, ids);
    const { id, timestamp } = marker;
    let group = groups.get(timestamp);
    if (!group) {
      group = { marker, ids: [], avatars: [], points: [] };
      groups.set(timestamp, group);
    }
    if ((marker.priority ?? 0) > (group.marker.priority ?? 0))
      group.marker = marker;
    group.ids.push(id);
    if (marker.price != null || marker.position === 'vertical') {
      group.points.push([
        marker.eventTime ?? timestamp,
        marker.price ?? 0,
        Number.parseInt((marker.color ?? '#7262EF').slice(1), 16),
        marker.position === 'vertical' ? 2 : 1,
      ]);
    }
    if (marker.image) group.avatars.push(marker.image);
  }
  return JSON.stringify(
    Array.from(groups.values())
      .sort((a, b) => a.marker.timestamp - b.marker.timestamp)
      .map(({ marker, ids: members, avatars, points }) => ({
        timestamp: marker.timestamp,
        points: points.length ? points : undefined,
        priority: marker.priority,
        below: marker.position === 'below',
        color: Number.parseInt((marker.color ?? '#7262EF').slice(1), 16),
        borderColor:
          marker.borderColor &&
          Number.parseInt(marker.borderColor.slice(1), 16),
        scale: marker.scale,
        stackDirection: marker.stackDirection,
        label:
          members.length > 1 ? String(members.length) : (marker.label ?? '•'),
        image:
          members.length === 1 ? marker.image?.slice(PNG.length) : undefined,
        avatars:
          members.length > 1
            ? preview(avatars, markerStackSize, marker.stackSize)
            : undefined,
        idsJson: JSON.stringify(members),
      }))
  );
}

function validate(marker: ChartMarker, ids: Set<string>) {
  const { id, timestamp, position, color, label, image } = marker;
  if (!id.trim() || ids.has(id)) {
    throw new TypeError('Marker ids must be unique and non-empty');
  }
  ids.add(id);
  if (!Number.isSafeInteger(timestamp) || timestamp < 0) {
    throw new TypeError('Invalid marker timestamp');
  }
  validatePoint(marker);
  validateStackSize(marker.stackSize);
  checkStyle(position, color, label, image);
  if (
    marker.scale != null &&
    !(
      Number.isFinite(marker.scale) &&
      marker.scale >= 0.75 &&
      marker.scale <= 4
    )
  ) {
    throw new TypeError('Marker scale must be between 0.75 and 4');
  }
  if (
    marker.borderColor != null &&
    !/^#[0-9a-f]{6}$/i.test(marker.borderColor)
  ) {
    throw new TypeError('Marker borderColor must be #RRGGBB');
  }
  if (
    marker.stackDirection != null &&
    !['up', 'down', 'right'].includes(marker.stackDirection)
  ) {
    throw new TypeError('Invalid marker stackDirection');
  }
}
function checkStyle(
  position: ChartMarker['position'],
  color?: string,
  label?: string,
  image?: string
) {
  if (
    position != null &&
    position !== 'above' &&
    position !== 'below' &&
    position !== 'vertical'
  ) {
    throw new TypeError('Invalid marker position');
  }
  if (color != null && !/^#[0-9a-f]{6}$/i.test(color)) {
    throw new TypeError('Marker color must be #RRGGBB');
  }
  if (label != null && (!label.trim() || label.length > 16)) {
    throw new TypeError('Marker label must be 1–16 characters');
  }
  if (image != null && (!image.startsWith(PNG) || image.length > 98304)) {
    throw new TypeError('Expected a small inline PNG marker image');
  }
}

function validatePoint(marker: ChartMarker) {
  const { position, timestamp } = marker;
  const { eventTime, price, priority } = marker;
  if (eventTime != null) {
    const missingPrice = price == null && position !== 'vertical';
    if (
      !Number.isSafeInteger(eventTime) ||
      eventTime < timestamp ||
      missingPrice
    )
      throw new TypeError('Invalid marker time');
  }
  if (price != null && (!Number.isFinite(price) || position === 'vertical'))
    throw new TypeError('Invalid marker price');
  if (priority != null && !Number.isFinite(priority))
    throw new TypeError('Invalid marker priority');
}
