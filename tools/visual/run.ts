import { execFileSync } from 'node:child_process';
import { mkdirSync, mkdtempSync, unlinkSync, writeFileSync } from 'node:fs';
import { resolve } from 'node:path';
import { fixtures, frames } from './fixtures';
import { checkFrames } from './compare';

const [target, mode, ...extra] = process.argv.slice(2);
const invalidMode = mode !== undefined && mode !== '--record';
const invalidTarget =
  target !== undefined && target !== 'ios' && target !== 'android';
if (invalidTarget || invalidMode || extra.length) {
  throw new Error('Usage: yarn test:visual [ios|android [--record]]');
}
const base = resolve('build/visual');
mkdirSync(base, { recursive: true });
for (const platform of target ? [target] : ['ios', 'android']) {
  // A fresh directory prevents stale output from disguising a failed render.
  const out = mkdtempSync(resolve(base, platform + '-'));
  console.log('Visual artifacts', out);
  writeFileSync(resolve(out, 'fixtures.json'), JSON.stringify(fixtures));
  writeFileSync(
    resolve(out, 'frames.txt'),
    frames.map(({ name }) => name + '\n').join('')
  );
  execFileSync('bash', ['tools/visual/' + platform + '/run.sh', out], {
    stdio: 'inherit',
  });
  checkFrames(platform, out, frames, mode === '--record');
  for (const { name } of frames) unlinkSync(resolve(out, name + '.raw'));
}
