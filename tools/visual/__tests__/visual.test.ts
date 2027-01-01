import { describe, expect, it } from '@jest/globals';
import { readFileSync, readdirSync } from 'node:fs';
import { join } from 'node:path';
import { PNG } from 'pngjs';
import { compare } from '../compare';
import { frames } from '../fixtures';

describe('visual regression checks', () => {
  it.each(['ios', 'ios-27', 'android'])(
    'has a complete %s reference set',
    (platform) => {
      const directory = join(__dirname, '..', 'goldens', platform);
      const names = frames.map(({ name }) => name + '.png');
      expect(
        readdirSync(directory)
          .filter((name) => name.endsWith('.png'))
          .sort()
      ).toEqual(names.sort());
      for (const { name, width, height } of frames) {
        const reference = PNG.sync.read(
          readFileSync(join(directory, name + '.png'))
        );
        expect([reference.width, reference.height]).toEqual([width, height]);
      }
    }
  );

  it('flags a single changed pixel and marks its location in the diff', () => {
    const original = new PNG({ width: 2, height: 1 });
    original.data.fill(0);
    const actual = new PNG({ width: 2, height: 1 });
    actual.data.fill(0);
    actual.data[0] = 2;
    expect(compare(original, actual).changed).toBe(0);
    actual.data[7] = 3;
    const { changed, maximum, diff } = compare(original, actual);
    expect(changed).toBe(1);
    expect(maximum).toBe(3);
    expect([...diff.data.subarray(4)]).toEqual([255, 0, 110, 255]);
  });

  it('rejects a size change even with the same total pixel count', () => {
    const wide = new PNG({ width: 2, height: 1 });
    const tall = new PNG({ width: 1, height: 2 });
    expect(() => compare(wide, tall)).toThrow('dimensions');
  });
});
