import { expect, it } from '@jest/globals';
import { resolveChartConfig } from '../config';
import { encodeMarkers } from '../markers';

it('keeps the marker pipeline off for charts without events', () => {
  expect(encodeMarkers()).toBe('');
  expect(encodeMarkers([])).toBe('');
});

it('orders candle anchors and preserves every original id in a group', () => {
  const events = [
    {
      id: 'news',
      timestamp: 200,
      label: 'N',
      image: 'data:image/png;base64,ABCD',
    },
    {
      id: 'wallet,1',
      timestamp: 100,
      position: 'below',
      label: 'W',
      color: '#12835F',
    },
    { id: 'fill"2', timestamp: 100, label: 'F', position: 'above' },
  ] as const;
  expect(JSON.parse(encodeMarkers(events))).toEqual([
    {
      timestamp: 100,
      below: true,
      color: 0x12835f,
      label: '2',
      idsJson: JSON.stringify(['wallet,1', 'fill"2']),
    },
    {
      timestamp: 200,
      below: false,
      color: 0x7262ef,
      label: 'N',
      idsJson: '["news"]',
      image: 'ABCD',
    },
  ]);
  expect(events[0].id).toBe('news');
});

it('rejects ambiguous ids, invalid anchors and network images before native dispatch', () => {
  const event = { id: 'a', timestamp: 0 };
  expect(() => encodeMarkers([event, event])).toThrow(TypeError);
  for (const bad of [
    { id: ' ' },
    { timestamp: NaN },
    { timestamp: -1 },
    { timestamp: 1.2 },
    { color: 'green' },
    { borderColor: 'green' },
    { scale: NaN },
    { scale: 4.1 },
    { scale: 0.74 },
    { scale: Infinity },
    { label: '' },
    { image: 'https://example.org/a.png' },
  ]) {
    expect(() => encodeMarkers([{ ...event, ...bad }])).toThrow(TypeError);
  }
});

it('bounds avatar previews without losing any events or changing hit order', () => {
  const images = ['AA==', 'AA==', 'BB=='];
  const events = Array.from({ length: 200 }, (_, i) => ({
    id: String(i),
    timestamp: 10,
    image:
      i === 0
        ? undefined
        : 'data:image/png;base64,' + (images[i - 1] ?? 'CC=='),
  }));
  expect(JSON.parse(encodeMarkers(events))).toEqual([
    {
      timestamp: 10,
      below: false,
      color: 0x7262ef,
      avatars: ['AA==', 'BB=='],
      label: '200',
      idsJson: JSON.stringify(events.map((e) => e.id)),
    },
  ]);
  expect(JSON.parse(encodeMarkers(events.slice(1, 3)))).toMatchObject([
    { avatars: ['AA=='], label: '2' },
  ]);
});

it('takes stack layout and border from the first event and preserves the IDs', () => {
  for (const scale of [0.75, 1, 1.5, 2, 3, 4]) {
    const first = {
      id: 'one',
      timestamp: 10,
      image: 'data:image/png;base64,AA==',
      scale,
      stackDirection: 'up',
      borderColor: '#00ffee',
      position: 'below',
    } as const;
    expect(
      JSON.parse(
        encodeMarkers([
          first,
          { ...first, id: 'two', scale: 1, stackDirection: 'down' },
        ])
      )
    ).toMatchObject([
      {
        scale,
        stackDirection: 'up',
        below: true,
        borderColor: 0xffee,
        idsJson: JSON.stringify(['one', 'two']),
      },
    ]);
  }
  expect(() =>
    // @ts-expect-error Invalid input from a JS consumer.
    encodeMarkers([{ id: 'x', timestamp: 0, stackDirection: 'side' }])
  ).toThrow(TypeError);
});

it('preserves execution points, group identity and highest priority', () => {
  const group = { timestamp: 1000, price: 25, eventTime: 1100, id: 'a' };
  const other = {
    ...group,
    id: 'b',
    price: 27,
    eventTime: 1250,
    priority: 2,
    color: '#ff0000',
  };
  expect(JSON.parse(encodeMarkers([group, other]))).toMatchObject([
    {
      timestamp: 1000,
      points: [
        [1100, 25, 0x7262ef, 1],
        [1250, 27, 0xff0000, 1],
      ],
      priority: 2,
      color: 0xff0000,
      idsJson: '["a","b"]',
    },
  ]);
  expect(() => encodeMarkers([{ ...group, eventTime: 999 }])).toThrow();
  expect(() => encodeMarkers([{ ...group, price: NaN }])).toThrow();
});

it('limits images per candle independently of member IDs and execution points', () => {
  const events = Array.from({ length: 30 }, (_, i) => ({
    id: String(i),
    timestamp: 100,
    price: i + 1,
    image: 'data:image/png;base64,AA==',
  }));
  for (const limit of [1, 4, 50, null]) {
    const groups = JSON.parse(encodeMarkers(events, limit));
    expect(groups).toHaveProperty(
      '0.avatars.length',
      Math.min(limit ?? 30, 30)
    );
    expect(groups).toHaveProperty('0.points.length', 30);
    expect(groups).toMatchObject([
      { label: '30', idsJson: JSON.stringify(events.map((e) => e.id)) },
    ]);
  }
});

it('uses the highest priority override, including an explicit unlimited stack', () => {
  const events = Array.from({ length: 6 }, (_, i) => ({
    id: String(i),
    timestamp: i < 3 ? 10 : 20,
    image: 'data:image/png;base64,AA==',
  }));
  const first = { ...events[0]!, stackSize: 1 };
  const next = { ...events[1]!, stackSize: null };
  const groups = (priority: number) =>
    JSON.parse(
      encodeMarkers([first, { ...next, priority }, ...events.slice(2)], 2)
    );
  expect(groups(0)).toHaveProperty('0.avatars.length', 1);
  expect(groups(1)).toHaveProperty('0.avatars.length', 3);
  expect(groups(1)).toHaveProperty('1.avatars.length', 2);
  expect(
    JSON.parse(encodeMarkers([first, ...events.slice(1)], null))
  ).toHaveProperty('0.avatars.length', 1);
});

it.each([0, -1, 1.5, NaN, Infinity, Number.MAX_SAFE_INTEGER + 1])(
  'rejects invalid stack sizes (%s)',
  (stackSize) => {
    expect(() => encodeMarkers([], stackSize)).toThrow(TypeError);
    expect(() => encodeMarkers([{ id: 'a', timestamp: 0, stackSize }])).toThrow(
      TypeError
    );
  }
);

it('hides overlapping markers by default and allows an explicit opt-in', () => {
  const view = { chartId: 'overlap' };
  expect(resolveChartConfig(view).allowMarkerOverlap).toBe(false);
  expect(
    resolveChartConfig({ ...view, allowMarkerOverlap: true }).allowMarkerOverlap
  ).toBe(true);
});
