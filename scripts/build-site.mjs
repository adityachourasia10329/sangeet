import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const ROOT = path.dirname(path.dirname(fileURLToPath(import.meta.url)));
const WEB_DIR = path.join(ROOT, 'web');
const DIST_TRACE = path.join(ROOT, 'dist', 'trace.json');
const OUT_DIR = path.join(ROOT, 'public');
const OUT_DIST = path.join(OUT_DIR, 'dist');

fs.rmSync(OUT_DIR, { recursive: true, force: true });
fs.mkdirSync(OUT_DIST, { recursive: true });

for (const file of ['index.html', 'styles.css', 'app.js']) {
  fs.copyFileSync(path.join(WEB_DIR, file), path.join(OUT_DIR, file));
}

if (fs.existsSync(DIST_TRACE)) {
  fs.copyFileSync(DIST_TRACE, path.join(OUT_DIST, 'trace.json'));
} else {
  console.warn('Warning: dist/trace.json missing; dashboard will use built-in Q11 mirror.');
}

console.log('Built Cloudflare static bundle in ./public');
