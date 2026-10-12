// Minimal WebSocket server: accepts connections and echoes every message back.
const { WebSocketServer } = require('ws');

const port = process.env.PORT || 8080;
const wss = new WebSocketServer({ port });

wss.on('connection', (socket) => {
  console.log('[server] client connected');

  socket.on('message', (data) => {
    console.log(`[server] received: ${data}`);
    socket.send(`echo: ${data}`); // the server can push at any time, not only in reply
  });

  socket.on('close', () => console.log('[server] client disconnected'));
});

console.log(`[server] listening on ws://0.0.0.0:${port}`);
