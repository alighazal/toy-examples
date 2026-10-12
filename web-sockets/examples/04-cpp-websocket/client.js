// Uses the standard `ws` library to talk to the hand-written C++ server.
// 1) a plain HTTP request, 2) a WebSocket session with text, a ping and a clean close.
const WebSocket = require('ws');

const host = process.env.SERVER_HOST || 'localhost';
const port = process.env.SERVER_PORT || 8080;

async function main() {
  const res = await fetch(`http://${host}:${port}/hello`);
  console.log(`[client] HTTP ${res.status}: ${(await res.text()).trim()}`);

  const socket = new WebSocket(`ws://${host}:${port}`);

  socket.on('open', () => {
    console.log('[client] websocket open');
    ['hello', 'a message with ünïcode ✓', 'x'.repeat(300)].forEach((msg, i) =>
      setTimeout(() => {
        console.log(`[client] sending: ${msg.length > 40 ? msg.length + ' chars' : msg}`);
        socket.send(msg);
      }, i * 300));
    setTimeout(() => socket.ping('are you there?'), 1000);
    setTimeout(() => socket.close(1000, 'bye'), 1500);
  });

  socket.on('message', (data) => {
    const s = data.toString();
    console.log(`[client] received: ${s.length > 50 ? s.length + ' chars' : s}`);
  });
  socket.on('pong', (data) => console.log(`[client] pong: ${data}`));
  socket.on('close', (code) => { console.log(`[client] closed (${code})`); process.exit(0); });
  socket.on('error', (err) => { console.error('[client] error:', err.message); process.exit(1); });
}

main().catch((err) => { console.error('[client] error:', err.message); process.exit(1); });
