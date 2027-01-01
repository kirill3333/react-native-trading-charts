import {
  readFileSync,
  writeFileSync,
  existsSync,
  mkdirSync,
  copyFileSync,
} from 'node:fs';
import { join } from 'node:path';
import { PNG } from 'pngjs';

// Metal writes BGRA from the top row. glReadPixels returns RGBA from the bottom.
function readFrame(
  path: string,
  platform: string,
  width: number,
  height: number
) {
  const bytes = readFileSync(path);
  if (bytes.length !== width * height * 4)
    throw new Error('Invalid frame size: ' + path);
  const image = new PNG({ width, height });
  let foreground = 0;
  for (let y = 0; y < height; y++) {
    const row = platform === 'ios' ? y : height - 1 - y;
    for (let x = 0; x < width; x++) {
      const src = (row * width + x) * 4;
      const dst = (y * width + x) * 4;
      const red = platform === 'ios' ? 2 : 0;
      image.data[dst] = bytes.readUInt8(src + red);
      image.data[dst + 1] = bytes.readUInt8(src + 1);
      image.data[dst + 2] = bytes.readUInt8(src + 2 - red);
      image.data[dst + 3] = bytes.readUInt8(src + 3);
      if (bytes.readUInt32LE(src) !== bytes.readUInt32LE(0)) foreground++;
    }
  }
  if (foreground < width * height * 0.01)
    throw new Error('Blank chart: ' + path);
  return image;
}

export function compare(expected: PNG, actual: PNG) {
  const { width, height } = actual;
  if (width !== expected.width || height !== expected.height)
    throw new Error('Image dimensions changed');
  const diff = new PNG({ width, height });
  let changed = 0;
  let maximum = 0;
  for (let i = 0; i < actual.data.length; i += 4) {
    let delta = 0;
    for (let c = i; c < i + 4; c++) {
      delta = Math.max(
        delta,
        Math.abs(actual.data.readUInt8(c) - expected.data.readUInt8(c))
      );
    }
    maximum = Math.max(maximum, delta);
    // Allow at most two levels of 8-bit rasterization noise per channel.
    if (delta > 2) {
      changed++;
      diff.data[i] = 255;
      diff.data[i + 2] = 110;
    } else {
      diff.data[i] =
        diff.data[i + 1] =
        diff.data[i + 2] =
          actual.data.readUInt8(i + 1) / 4;
    }
    diff.data[i + 3] = 255;
  }
  return { changed, maximum, diff };
}

function goldenDirectory(platform: string, out: string) {
  // Core Text rasterizes a few glyphs differently across simulator runtimes.
  const ios27 =
    platform === 'ios' && readFileSync(join(out, 'ios-major'), 'utf8') === '27';
  return join('tools/visual/goldens', ios27 ? 'ios-27' : platform);
}

export function checkFrames(
  platform: string,
  out: string,
  frames: { name: string; width: number; height: number }[],
  record: boolean
) {
  const golden = goldenDirectory(platform, out);
  const errors = [];
  let previous: PNG | undefined;
  for (const { name, width, height } of frames) {
    const reference = join(golden, name + '.png');
    const actual = readFrame(join(out, name + '.raw'), platform, width, height);
    if (
      previous &&
      name.endsWith('-selected') &&
      actual.data.equals(previous.data)
    ) {
      throw new Error('Selection did not change ' + name);
    }
    previous = actual;
    writeFileSync(join(out, name + '.png'), PNG.sync.write(actual));
    if (record) continue;
    if (!existsSync(reference)) {
      errors.push('Missing reference ' + reference);
      continue;
    }
    const expected = PNG.sync.read(readFileSync(reference));
    const { changed, maximum, diff } = compare(expected, actual);
    console.log(
      platform,
      name,
      'changed pixels',
      changed,
      'maximum channel delta',
      maximum
    );
    if (changed) {
      const path = join(out, name + '.diff.png');
      writeFileSync(path, PNG.sync.write(diff));
      errors.push(name + ' differs, see ' + path);
    }
  }
  if (errors.length) throw new Error(errors.join('\n'));
  if (record) {
    mkdirSync(golden, { recursive: true });
    for (const { name } of frames) {
      copyFileSync(join(out, name + '.png'), join(golden, name + '.png'));
    }
  }
  console.log(
    record ? 'Recorded' : 'Verified',
    frames.length,
    platform,
    'frames'
  );
}
