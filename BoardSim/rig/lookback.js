// The last moments before a fall: the rider's lean against the lean the snow was asking for.
// Each moment is [seconds before, lean, lean asked for, lean with the coach's advice], positive to the board's right.
export function drawFall(canvas, moments, goofy, advised) {
  const w = canvas.clientWidth, h = canvas.clientHeight, dpr = devicePixelRatio, c = canvas.getContext('2d');
  canvas.width = w * dpr; canvas.height = h * dpr; c.scale(dpr, dpr);
  const top = 22, floor = h - 18, long = moments[0][0], heels = goofy ? 1 : -1, most = 1.2;
  const x = before => w * (1 - before / long), y = lean => (top + floor) / 2 - Math.max(-1, Math.min(1, lean * heels / most)) * (floor - top) / 2;
  const line = (k, color, width, dash = []) => {
    c.beginPath(); moments.forEach(m => c.lineTo(x(m[0]), y(m[k])));
    c.strokeStyle = color; c.lineWidth = width; c.lineJoin = c.lineCap = 'round'; c.setLineDash(dash); c.stroke();
  };
  // The gap between the two is what threw them.
  c.beginPath(); moments.forEach(m => c.lineTo(x(m[0]), y(m[1]))); [...moments].reverse().forEach(m => c.lineTo(x(m[0]), y(m[2]))); c.fillStyle = '#b8452a2e'; c.fill();
  c.fillStyle = '#8b8172'; c.fillRect(0, (top + floor) / 2, w, 1);
  if (advised) line(3, '#1b1918', 1.5, [2, 5]);
  line(2, '#4f6b4c', 3); line(1, '#1b1918', 3);
  c.font = '12px system-ui,sans-serif'; c.fillStyle = '#1b1918';
  let at = 0;
  for (const [name, color, dash] of [['your lean', '#1b1918', []], ['lean the snow asked for', '#4f6b4c', []], ...(advised ? [['with the change', '#1b1918', [2, 5]]] : [])]) {
    c.beginPath(); c.moveTo(at, 8); c.lineTo(at + 18, 8); c.strokeStyle = color; c.lineWidth = dash.length ? 1.5 : 3; c.setLineDash(dash); c.stroke();
    c.fillText(name, at + 24, 12); at += c.measureText(name).width + 42;
  }
  c.fillText('over heels', 0, top + 12); c.fillText('over toes', 0, floor - 4);
  c.fillText(long.toFixed(1) + ' s before', 0, h - 3); c.textAlign = 'right'; c.fillText('down', w, h - 3);
}
