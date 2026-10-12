// Minimal WebSocket client: connects, sends a few messages, prints replies, then closes.
const WebSocket = require('ws');

const url = process.env.SERVER_URL || 'ws://localhost:8080';
const socket = new WebSocket(url);

socket.on('open', () => {
  console.log('[client] connected');
  ['hello', 'websockets', 'are neat'].forEach((msg, i) => {
    setTimeout(() => {
      console.log(`[client] sending: ${msg}`);
      socket.send(msg);
    }, i * 500);
  });
  setTimeout(() => socket.close(), 2000);
});

socket.on('message', (data) => console.log(`[client] received: ${data}`));
socket.on('close', () => { console.log('[client] closed'); process.exit(0); });
socket.on('error', (err) => { console.error('[client] error:', err.message); process.exit(1); });
