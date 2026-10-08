import http from 'node:http';
import fs from 'node:fs/promises';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const root = dirname(fileURLToPath(import.meta.url));
const files = new Map([
  ['preview.html', 'text/html; charset=utf-8'],
  ['pose-guide.html', 'text/html; charset=utf-8'],
  ['preview.js', 'text/javascript; charset=utf-8'],
  ['atlas-data.js', 'text/javascript; charset=utf-8'],
  ['move_atlas.png', 'image/png'],
  ['idle_atlas.png', 'image/png'],
  ['approved_reference.png', 'image/png']
]);
const port = Number(process.argv[2] ?? 8767);
if (!Number.isInteger(port) || port < 1024 || port > 65535) {
  throw new Error('포트는 1024–65535 사이의 정수여야 합니다.');
}

http.createServer(async (request, response) => {
  const name = new URL(request.url, 'http://localhost').pathname.slice(1) || 'preview.html';
  if (!files.has(name) || request.method !== 'GET') {
    response.writeHead(404);
    response.end();
    return;
  }
  try {
    const bytes = await fs.readFile(join(root, name));
    response.writeHead(200, { 'Content-Type': files.get(name), 'Cache-Control': 'no-store' });
    response.end(bytes);
  } catch {
    response.writeHead(404);
    response.end('미리보기 파일을 찾을 수 없습니다.');
  }
}).listen(port, '127.0.0.1', () => {
  process.stdout.write(`SPRITE_PREVIEW http://127.0.0.1:${port}/preview.html\n`);
});
