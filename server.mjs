import http from 'node:http';
import fs from 'node:fs';
import path from 'node:path';
import { spawn } from 'node:child_process';
import { fileURLToPath } from 'node:url';

const __filename = fileURLToPath(import.meta.url);
const ROOT = path.dirname(__filename);
const WEB_DIR = path.join(ROOT, 'web');
const DIST_DIR = path.join(ROOT, 'dist');
const TRACE_PATH = path.join(DIST_DIR, 'trace.json');
const BIN_NAME = process.platform === 'win32' ? 'sangeet.exe' : 'sangeet';
const BIN_PATH = path.join(DIST_DIR, BIN_NAME);
const PORT = Number(process.env.PORT || 4110);
const HOST = process.env.HOST || '127.0.0.1';

const MIME = {
  '.html': 'text/html; charset=utf-8',
  '.css': 'text/css; charset=utf-8',
  '.js': 'text/javascript; charset=utf-8',
  '.mjs': 'text/javascript; charset=utf-8',
  '.json': 'application/json; charset=utf-8',
  '.svg': 'image/svg+xml',
  '.png': 'image/png',
  '.ico': 'image/x-icon',
};

function sendJson(res, code, data) {
  const body = JSON.stringify(data, null, 2);
  res.writeHead(code, {
    'Content-Type': 'application/json; charset=utf-8',
    'Cache-Control': 'no-store',
  });
  res.end(body);
}

function sendFile(res, filePath) {
  const ext = path.extname(filePath).toLowerCase();
  fs.readFile(filePath, (err, content) => {
    if (err) {
      sendJson(res, 404, { error: 'Not found' });
      return;
    }
    res.writeHead(200, {
      'Content-Type': MIME[ext] || 'application/octet-stream',
      'Cache-Control': 'no-store',
    });
    res.end(content);
  });
}

function readBody(req, maxBytes = 64 * 1024) {
  return new Promise((resolve, reject) => {
    let total = 0;
    const chunks = [];
    req.on('data', (chunk) => {
      total += chunk.length;
      if (total > maxBytes) {
        reject(new Error('Request body too large'));
        req.destroy();
        return;
      }
      chunks.push(chunk);
    });
    req.on('end', () => resolve(Buffer.concat(chunks).toString('utf8')));
    req.on('error', reject);
  });
}

function sanitizeTokenText(value, maxLen = 90) {
  return String(value ?? '')
    .replace(/[\r\n"]/g, ' ')
    .replace(/\s+/g, ' ')
    .trim()
    .slice(0, maxLen);
}

function toSafeInt(value, fallback = 0) {
  const n = Number(value);
  return Number.isFinite(n) ? Math.trunc(n) : fallback;
}

/* Converts validated JSON operation specs into safe line-based stdin for `sangeet --batch`. */
function serializeCommands(commands) {
  if (!Array.isArray(commands)) {
    throw new Error('commands must be an array');
  }
  if (commands.length > 50) {
    throw new Error('Maximum 50 commands per run');
  }
  const lines = [];
  for (const cmd of commands) {
    const op = String(cmd?.op || '');
    switch (op) {
      case 'FRONT':
        lines.push(`FRONT ${toSafeInt(cmd.songID)} "${sanitizeTokenText(cmd.title)}" "${sanitizeTokenText(cmd.artist)}" ${toSafeInt(cmd.duration)}`);
        break;
      case 'REAR':
        lines.push(`REAR ${toSafeInt(cmd.songID)} "${sanitizeTokenText(cmd.title)}" "${sanitizeTokenText(cmd.artist)}" ${toSafeInt(cmd.duration)}`);
        break;
      case 'AFTER':
        lines.push(`AFTER ${toSafeInt(cmd.targetSongID)} ${toSafeInt(cmd.songID)} "${sanitizeTokenText(cmd.title)}" "${sanitizeTokenText(cmd.artist)}" ${toSafeInt(cmd.duration)}`);
        break;
      case 'DEL_FRONT':
        lines.push('DEL_FRONT');
        break;
      case 'DEL_REAR':
        lines.push('DEL_REAR');
        break;
      case 'DEL_ID':
        lines.push(`DEL_ID ${toSafeInt(cmd.songID)}`);
        break;
      case 'SEARCH':
        lines.push(`SEARCH "${sanitizeTokenText(cmd.title)}"`);
        break;
      case 'DISPLAY':
        lines.push('DISPLAY');
        break;
      default:
        throw new Error(`Unsupported command: ${op}`);
    }
  }
  return lines.join('\n') + '\n';
}

function runCBinary(args, stdinText = '') {
  return new Promise((resolve, reject) => {
    if (!fs.existsSync(BIN_PATH)) {
      reject(new Error(`C binary not found at ${BIN_PATH}. Run make first.`));
      return;
    }
    const child = spawn(BIN_PATH, args, {
      cwd: ROOT,
      shell: false,
      stdio: ['pipe', 'pipe', 'pipe'],
    });
    let stdout = '';
    let stderr = '';
    child.stdout.on('data', (d) => { stdout += d.toString('utf8'); });
    child.stderr.on('data', (d) => { stderr += d.toString('utf8'); });
    child.on('error', reject);
    child.on('close', (code) => {
      resolve({ code, stdout, stderr });
    });
    if (stdinText) {
      child.stdin.write(stdinText);
    }
    child.stdin.end();
  });
}

function isInside(parent, target) {
  const rel = path.relative(parent, target);
  return rel !== '' && !rel.startsWith('..') && !path.isAbsolute(rel);
}

const server = http.createServer(async (req, res) => {
  const reqUrl = new URL(req.url || '/', `http://${HOST}:${PORT}`);
  const pathname = decodeURIComponent(reqUrl.pathname);

  if (req.method === 'GET' && pathname === '/api/health') {
    sendJson(res, 200, {
      ok: true,
      cBinary: fs.existsSync(BIN_PATH),
      traceExists: fs.existsSync(TRACE_PATH),
      engine: BIN_NAME,
    });
    return;
  }

  if (req.method === 'GET' && pathname === '/api/trace') {
    if (!fs.existsSync(TRACE_PATH)) {
      sendJson(res, 404, { error: 'dist/trace.json not found. Run make explain first.' });
      return;
    }
    sendFile(res, TRACE_PATH);
    return;
  }

  if (req.method === 'POST' && pathname === '/api/demo') {
    try {
      const raw = await readBody(req);
      const body = raw ? JSON.parse(raw) : {};
      const explain = body.explain !== false;
      const args = explain ? ['--explain', '--json', TRACE_PATH] : ['--json', TRACE_PATH];
      const result = await runCBinary(args);
      if (result.code !== 0) {
        sendJson(res, 500, { error: 'C demo failed', stderr: result.stderr, stdout: result.stdout });
        return;
      }
      const trace = JSON.parse(fs.readFileSync(TRACE_PATH, 'utf8'));
      trace.source = 'live-c-binary';
      trace.fullStdout = result.stdout;
      sendJson(res, 200, trace);
    } catch (err) {
      const blocked = err.code === 'EACCES' || err.code === 'EPERM' || err.code === 'UNKNOWN' || /blocked/i.test(err.message);
      sendJson(res, blocked ? 503 : 500, { error: err.message, blockedByOS: blocked });
    }
    return;
  }

  if (req.method === 'POST' && pathname === '/api/run') {
    try {
      const raw = await readBody(req);
      const body = raw ? JSON.parse(raw) : {};
      const explain = body.explain !== false;
      const stdinText = serializeCommands(body.commands || []);
      const args = explain ? ['--batch', '--explain'] : ['--batch'];
      const result = await runCBinary(args, stdinText);
      if (result.code !== 0) {
        sendJson(res, 500, { error: 'C batch runner failed', stderr: result.stderr });
        return;
      }
      const trace = JSON.parse(result.stdout);
      trace.source = 'live-c-binary';
      sendJson(res, 200, trace);
    } catch (err) {
      const blocked = err.code === 'EACCES' || err.code === 'EPERM' || err.code === 'UNKNOWN' || /blocked/i.test(err.message);
      sendJson(res, blocked ? 503 : 400, { error: err.message, blockedByOS: blocked });
    }
    return;
  }

  if (req.method !== 'GET' && req.method !== 'HEAD') {
    sendJson(res, 405, { error: 'Method not allowed' });
    return;
  }

  if (pathname === '/dist/trace.json') {
    sendFile(res, TRACE_PATH);
    return;
  }

  const cleanPath = pathname === '/' ? '/index.html' : pathname;
  const candidate = path.resolve(WEB_DIR, '.' + cleanPath);
  if (candidate !== path.join(WEB_DIR, 'index.html') && !isInside(WEB_DIR, candidate)) {
    sendJson(res, 403, { error: 'Forbidden' });
    return;
  }
  sendFile(res, candidate);
});

server.listen(PORT, HOST, () => {
  console.log(`SANGEET dashboard running at http://${HOST}:${PORT}`);
  console.log(`C binary bridge: ${fs.existsSync(BIN_PATH) ? BIN_PATH : 'MISSING (run make)'}`);
  console.log(`Trace file: ${fs.existsSync(TRACE_PATH) ? TRACE_PATH : 'MISSING (run make explain)'}`);
});
